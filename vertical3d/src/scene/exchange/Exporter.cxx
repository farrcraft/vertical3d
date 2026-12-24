/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Exporter.h"

#include <api/animation/Curve.h>
#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/HalfEdge.h>
#include <api/brep/Index.h>
#include <api/brep/Layer.h>
#include <api/brep/Slots.h>
#include <api/brep/Topology.h>
#include <api/brep/Triangulation.h>
#include <api/curve/Curves.h>
#include <api/interchange/Camera.h>
#include <api/interchange/Channel.h>
#include <api/interchange/Curves.h>
#include <api/interchange/Light.h>
#include <api/interchange/Mesh.h>
#include <api/interchange/mesh/Attribute.h>
#include <api/interchange/mesh/Slot.h>
#include <api/interchange/Node.h>
#include <api/interchange/Rescale.h>
#include <api/interchange/Scene.h>
#include <api/material/Input.h>
#include <api/material/Material.h>
#include <api/material/Texture.h>
#include <api/type/Checked.h>
#include <api/type/Transform.h>
#include <vertical3d/src/scene/item/Camera.h>
#include <vertical3d/src/scene/item/Curve.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Light.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/look/EachInput.h>
#include <vertical3d/src/scene/Properties.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/scene/Units.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

#include "Export.h"

#include <boost/filesystem/operations.hpp>
#include <boost/shared_ptr.hpp>
#include <glm/ext/quaternion_float.hpp>
#include <glm/ext/quaternion_geometric.hpp>
#include <glm/ext/quaternion_trigonometric.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::scene::exchange {

namespace {

/**
 * The two points each numbered edge runs between, from the end of the half edge before one of
 * its half edges to that half edge's end.
 **/
using Ends = std::unordered_map<v3d::brep::Index, std::pair<v3d::brep::Index, v3d::brep::Index>>;

/**
 * A layer's values in the order an interchange mesh gives the parts of its domain: as they are
 * on points and faces, and on corners in the order of corners, each a half edge.
 **/
template <typename T>
std::vector<T> ordered(const std::vector<T>& values, v3d::brep::Domain domain, const std::vector<v3d::brep::Index>& corners) {
    if (domain != v3d::brep::Domain::Corner) {
        return values;
    }
    std::vector<T> made;
    made.reserve(corners.size());
    for (const v3d::brep::Index corner : corners) {
        made.push_back(values[corner]);
    }
    return made;
}

/**
 * The interchange domain of a layer's domain, or none for an edge, which an interchange mesh
 * gives no values for.
 **/
std::optional<interchange::mesh::Domain> domainOf(v3d::brep::Domain domain) {
    switch (domain) {
        case v3d::brep::Domain::Point:
            return interchange::mesh::Domain::Point;
        case v3d::brep::Domain::Face:
            return interchange::mesh::Domain::Face;
        case v3d::brep::Domain::Corner:
            return interchange::mesh::Domain::Corner;
        case v3d::brep::Domain::Edge:
            break;
    }
    return std::nullopt;
}

/**
 * Give a mesh a geometry's faces, each wound counter-clockwise, and find where each edge runs.
 *
 * @return the half edge of each corner, in the order of the mesh's indices
 **/
std::vector<v3d::brep::Index> addFaces(const v3d::brep::BRep& geometry, interchange::Mesh* made, Ends* ends) {
    // a face's loop runs clockwise seen from outside, so its corners are taken from its last
    std::vector<v3d::brep::Index> corners;
    for (v3d::brep::Index face = 0; face < geometry.faceCount(); face++) {
        const std::vector<v3d::brep::Index> loop = v3d::brep::faceLoop(geometry, face);
        made->counts.push_back(static_cast<std::uint32_t>(loop.size()));
        for (auto corner = loop.rbegin(); corner != loop.rend(); ++corner) {
            made->indices.push_back(static_cast<std::uint32_t>(geometry.edge(*corner)->vertex()));
            corners.push_back(*corner);
        }
        for (std::size_t at = 0; at < loop.size(); at++) {
            const v3d::brep::HalfEdge* half = geometry.edge(loop[at]);
            const v3d::brep::Index before = geometry.edge(loop[(at + loop.size() - 1) % loop.size()])->vertex();
            ends->try_emplace(half->fullEdge(), before, half->vertex());
        }
    }
    return corners;
}

/**
 * Put a layer onto an interchange mesh: a UV set, a colour or any other layer on the part it is
 * held on, or the creases on their edges and points. The layers that say how the mesh is lit are
 * carried by its normals.
 *
 * @return whether the layer is one the mesh carries, which is every layer but one on edges that
 *         is not a crease
 **/
bool carry(const v3d::brep::Layer& layer, const std::vector<v3d::brep::Index>& corners, const Ends& ends, interchange::Mesh* made) {
    if (layer.name == v3d::brep::Attributes::SHARP || layer.name == v3d::brep::Attributes::FLAT ||
        layer.name == v3d::brep::Attributes::CUSTOM_NORMAL) {
        return true;
    }
    const auto* sharpness = std::get_if<std::vector<float>>(&layer.values);
    if (layer.name == v3d::brep::Attributes::EDGE_CREASE && layer.domain == v3d::brep::Domain::Edge && sharpness != nullptr) {
        for (v3d::brep::Index edge = 0; edge < sharpness->size(); edge++) {
            const auto found = ends.find(edge);
            if ((*sharpness)[edge] > 0.0F && found != ends.end()) {
                made->creases.push_back({ .from = static_cast<std::uint32_t>(found->second.first),
                    .to = static_cast<std::uint32_t>(found->second.second), .sharpness = (*sharpness)[edge] });
            }
        }
        return true;
    }
    if (layer.name == v3d::brep::Attributes::POINT_CREASE && layer.domain == v3d::brep::Domain::Point && sharpness != nullptr) {
        for (v3d::brep::Index point = 0; point < sharpness->size(); point++) {
            if ((*sharpness)[point] > 0.0F) {
                made->pointCreases.push_back({ .point = static_cast<std::uint32_t>(point), .sharpness = (*sharpness)[point] });
            }
        }
        return true;
    }
    const std::optional<interchange::mesh::Domain> domain = domainOf(layer.domain);
    if (layer.type == v3d::brep::Type::Uv && domain) {
        made->uvs.push_back({ .name = layer.name, .domain = *domain,
            .values = ordered(std::get<std::vector<glm::vec2>>(layer.values), layer.domain, corners) });
        return true;
    }
    if (layer.type == v3d::brep::Type::Color && domain) {
        made->colors.push_back({ .name = layer.name, .domain = *domain,
            .values = ordered(std::get<std::vector<glm::vec4>>(layer.values), layer.domain, corners) });
        return true;
    }
    if (!domain) {
        return false;
    }
    std::visit(
        [&](const auto& values) {
            using Value = std::decay_t<decltype(values)>::value_type;
            made->others.emplace_back(interchange::mesh::Attribute<Value>{ .name = layer.name, .domain = *domain,
                .values = ordered(values, layer.domain, corners) });
        },
        layer.values);
    return true;
}

bool turned(const item::Item& item) {
    return item.kind() == item::Item::Kind::Camera || item.kind() == item::Item::Kind::Light;
}

/**
 * The value every curve of an item gives at a frame, by path.
 **/
std::map<std::string, float> sampleAll(const Curves& curves, float frame) {
    std::map<std::string, float> found;
    for (const auto& [path, curve] : curves) {
        if (!curve.empty()) {
            found[path] = curve.sample(frame);
        }
    }
    return found;
}

/**
 * Whether curves are keyed on the same frames.
 **/
bool sameFrames(const Moving& moving) {
    const std::vector<v3d::animation::Curve::Key>& reference = moving.front().second->keys();
    return std::ranges::all_of(moving, [&reference](const auto& each) {
        const std::vector<v3d::animation::Curve::Key>& keys = each.second->keys();
        return keys.size() == reference.size() && std::ranges::equal(keys, reference, [](const auto& one, const auto& other) {
            return std::fabs(one.frame - other.frame) < v3d::animation::Curve::SAME_FRAME;
        });
    });
}

/**
 * The interpolation of a channel that holds curves' keys exactly, or none when no channel does.
 *
 * The curves are keyed on the same frames. A step is held only by a step channel, and holds no
 * line or cubic. A line is held by a linear channel, or by a cubic spline whose tangents run
 * along it, so a mix of lines and cubics is a cubic spline.
 **/
std::optional<interchange::Channel::Interpolation> interpolationOf(const Moving& moving) {
    using Interpolation = v3d::animation::Curve::Interpolation;
    if (!sameFrames(moving)) {
        return std::nullopt;
    }
    std::size_t steps = 0;
    std::size_t cubics = 0;
    std::size_t segments = 0;
    for (const auto& [path, curve] : moving) {
        const std::vector<v3d::animation::Curve::Key>& keys = curve->keys();
        for (std::size_t key = 0; key + 1 < keys.size(); key++) {
            segments++;
            steps += keys[key].interpolation == Interpolation::Step ? 1U : 0U;
            cubics += keys[key].interpolation == Interpolation::Bezier ? 1U : 0U;
        }
    }
    if (steps == segments) {
        return interchange::Channel::Interpolation::Step;
    }
    if (steps > 0) {
        return std::nullopt;
    }
    if (cubics > 0) {
        return interchange::Channel::Interpolation::CubicSpline;
    }
    return interchange::Channel::Interpolation::Linear;
}

/**
 * The slope a curve arrives at or leaves a key with, in value per frame. A Bezier key has its
 * own, and a line's runs along it. There is none before the first key, after the last or along
 * a step.
 **/
float slopeOf(const std::vector<v3d::animation::Curve::Key>& keys, std::size_t key, bool arriving) {
    if ((arriving && key == 0) || (!arriving && key + 1 >= keys.size())) {
        return 0.0F;
    }
    // the segment the slope belongs to
    const std::size_t from = arriving ? key - 1 : key;
    switch (keys[from].interpolation) {
        case v3d::animation::Curve::Interpolation::Bezier:
            return arriving ? keys[key].in : keys[key].out;
        case v3d::animation::Curve::Interpolation::Linear:
            return (keys[from + 1].value - keys[from].value) / (keys[from + 1].frame - keys[from].frame);
        case v3d::animation::Curve::Interpolation::Step:
            break;
    }
    return 0.0F;
}

glm::vec4 asVector(const glm::quat& rotation) {
    return { rotation.x, rotation.y, rotation.z, rotation.w };
}

};  // namespace

/**
 **/
Exporter::Exporter(const Scene& scene) :
    scene_(scene),
    rate_(scene.timeline().rate),
    aspect_(static_cast<float>(scene.renderSettings().size.x) / static_cast<float>(scene.renderSettings().size.y)) {
}

/**
 **/
Export Exporter::run() {
    const Timeline& timeline = scene_.timeline();
    export_.scene.timeline = { .rate = rate_, .start = static_cast<float>(timeline.start) / rate_, .end = static_cast<float>(timeline.end) / rate_ };

    // each item is met after its parent, and the children of one in the scene's order
    struct Pending {
        boost::shared_ptr<item::Item> item;
        std::optional<std::size_t> parent;
        glm::quat above;
    };
    std::vector<Pending> pending;
    const auto push = [&pending](const Items& items, std::optional<std::size_t> parent, const glm::quat& above) {
        for (auto each = items.rbegin(); each != items.rend(); ++each) {
            pending.push_back({ .item = *each, .parent = parent, .above = above });
        }
    };
    addMaterials();
    push(scene_.children(0), std::nullopt, glm::identity<glm::quat>());
    while (!pending.empty()) {
        const Pending next = pending.back();
        pending.pop_back();
        const std::size_t node = addNode(*next.item, next.parent, next.above);
        push(scene_.children(next.item->id()), node, turned(*next.item) ? halfTurn() : glm::identity<glm::quat>());
    }

    const double metres = scene::metres(scene_.length());
    if (metres != 1.0) {
        v3d::interchange::rescale(&export_.scene, static_cast<float>(metres));
    }
    return std::move(export_);
}

/**
 **/
glm::quat Exporter::halfTurn() {
    return glm::angleAxis(glm::pi<float>(), glm::vec3(0.0F, 1.0F, 0.0F));
}

/**
 **/
interchange::Node::Order Exporter::orderOf(item::Item::Order order) {
    switch (order) {
        case item::Item::Order::XYZ:
            return interchange::Node::Order::XYZ;
        case item::Item::Order::XZY:
            return interchange::Node::Order::XZY;
        case item::Item::Order::YXZ:
            return interchange::Node::Order::YXZ;
        case item::Item::Order::YZX:
            return interchange::Node::Order::YZX;
        case item::Item::Order::ZXY:
            return interchange::Node::Order::ZXY;
        case item::Item::Order::ZYX:
            return interchange::Node::Order::ZYX;
    }
    return interchange::Node::Order::XYZ;
}

/**
 **/
interchange::Light Exporter::lightOf(const item::Light::Emission& emission) {
    interchange::Light light;
    light.colour = emission.colour;
    light.intensity = emission.intensity;
    if (emission.type == item::Light::Type::Distant) {
        light.type = interchange::Light::Type::Distant;
    } else if (emission.type == item::Light::Type::Spot) {
        light.type = interchange::Light::Type::Spot;
        light.outerCone = emission.cone;
        light.innerCone = emission.cone - emission.delta;
    }
    return light;
}

/**
 **/
interchange::Camera Exporter::cameraOf(const item::Camera::Lens& lens) const {
    interchange::Camera camera;
    if (lens.projection == item::Camera::Projection::Orthographic) {
        camera.projection = interchange::Camera::Projection::Orthographic;
    }
    camera.yfov = item::vertical(glm::radians(lens.fov), aspect_);
    camera.aspect = aspect_;
    camera.magnification = glm::vec2(lens.extent * aspect_, lens.extent);
    camera.clipping = lens.clipping;
    return camera;
}

/**
 **/
std::size_t Exporter::addNode(const item::Item& item, std::optional<std::size_t> parent, const glm::quat& above) {
    interchange::Scene& made = export_.scene;
    interchange::Node node;
    node.name = item.name();
    node.visible = item.shown().views;
    node.renders = item.shown().renders;
    node.parent = parent;
    node.order = orderOf(item.order());

    // the reverse of the importer's turn: the parent's node is turned by above against its item,
    // and this node by own against this item
    const glm::quat own = turned(item) ? halfTurn() : glm::identity<glm::quat>();
    const v3d::type::Transform& placement = item.placement();
    node.placement.position = above * placement.position;
    node.placement.rotation = glm::normalize(above * placement.rotation * glm::inverse(own));
    node.placement.scale = placement.scale;

    switch (item.kind()) {
        case item::Item::Kind::Mesh:
            node.mesh = mesh(static_cast<const item::Mesh&>(item));
            break;
        case item::Item::Kind::Camera:
            node.camera = made.cameras.size();
            made.cameras.push_back(cameraOf(static_cast<const item::Camera&>(item).lens()));
            made.cameras.back().name = item.name();
            break;
        case item::Item::Kind::Light:
            node.light = made.lights.size();
            made.lights.push_back(lightOf(static_cast<const item::Light&>(item).emission()));
            made.lights.back().name = item.name();
            break;
        case item::Item::Kind::Curve: {
            const auto& curve = static_cast<const item::Curve&>(item);
            interchange::Curves curves{ .name = item.name(), .curves = {}, .width = curve.style().width };
            for (std::size_t each = 0; each < curve.geometry()->size(); each++) {
                curves.curves.push_back(curve.geometry()->curve(each));
            }
            node.curves = made.curves.size();
            made.curves.push_back(std::move(curves));
            break;
        }
        case item::Item::Kind::Group:
            break;
    }
    const std::size_t index = made.nodes.size();
    made.nodes.push_back(std::move(node));

    const Curves curves = scene_.curves(item.id());
    if (!curves.empty()) {
        for (const Part& part : parts(item, above, own)) {
            if (std::optional<interchange::Channel> channel = this->channel(item, curves, part)) {
                channel->node = index;
                made.channels.push_back(std::move(*channel));
            }
        }
    }
    return index;
}

/**
 **/
std::size_t Exporter::mesh(const item::Mesh& item) {
    const v3d::brep::BRep& geometry = *item.geometry();
    std::vector<interchange::mesh::Slot> slots;
    for (const std::string& slot : geometry.slots()) {
        const auto found = materials_.find(item.material(slot));
        slots.push_back({ .name = slot, .material = found == materials_.end() ? std::nullopt : std::optional<std::size_t>(found->second) });
    }
    std::vector<Made>& made = meshes_[&geometry];
    const auto found = std::ranges::find(made, slots, &Made::slots);
    if (found != made.end()) {
        return found->mesh;
    }
    const std::size_t index = export_.scene.meshes.size();
    interchange::Mesh mesh = meshOf(geometry, item.name(), made.empty());
    if (!slots.empty()) {
        mesh.slots = slots;
        for (v3d::brep::Index face = 0; face < geometry.faceCount(); face++) {
            const std::optional<v3d::brep::Index> slot = v3d::brep::slotOf(geometry, face);
            mesh.faceSlots.push_back(slot ? static_cast<std::int32_t>(*slot) : interchange::Mesh::NO_SLOT);
        }
    }
    export_.scene.meshes.push_back(std::move(mesh));
    made.push_back({ .slots = std::move(slots), .mesh = index });
    return index;
}

/**
 **/
void Exporter::addMaterials() {
    for (const boost::shared_ptr<const v3d::material::Material>& each : scene_.materials()) {
        materials_.emplace(each->id, export_.scene.materials.size());
        v3d::material::Material material = *each;
        look::eachInput(&material, [](const std::string& /*definition*/, const std::string& /*name*/, v3d::material::Input* input) {
            // a file written elsewhere cannot name an image from the editor's working directory
            if (auto* const texture = std::get_if<v3d::material::Texture>(input); texture != nullptr && !texture->file.empty()) {
                texture->file = boost::filesystem::absolute(texture->file).generic_string();
            }
            return true;
        });
        export_.scene.materials.push_back(std::move(material));
    }
}

/**
 **/
interchange::Mesh Exporter::meshOf(const v3d::brep::BRep& geometry, const std::string& name, bool first) {
    interchange::Mesh made;
    made.name = name;
    made.points.reserve(geometry.vertexCount());
    for (v3d::brep::Index vertex = 0; vertex < geometry.vertexCount(); vertex++) {
        made.points.push_back(geometry.vertex(vertex)->point());
    }
    Ends ends;
    const std::vector<v3d::brep::Index> corners = addFaces(geometry, &made, &ends);
    made.normals = interchange::mesh::Attribute<glm::vec3>{ .name = "normals", .domain = interchange::mesh::Domain::Corner,
        .values = ordered(v3d::brep::cornerNormals(geometry), v3d::brep::Domain::Corner, corners) };
    for (const v3d::brep::Layer& layer : geometry.attributes().layers()) {
        // the faces' slot numbers are the mesh's own
        if (layer.name == v3d::brep::Attributes::MATERIAL && !geometry.slots().empty()) {
            continue;
        }
        if (!carry(layer, corners, ends, &made) && first) {
            export_.notes.push_back("attribute " + layer.name + " of mesh " + name + " is on its edges and is not a crease, so it is left out");
        }
    }
    return made;
}

/**
 **/
std::vector<Exporter::Part> Exporter::parts(const item::Item& item, const glm::quat& above, const glm::quat& own) const {
    using Path = interchange::Channel::Path;
    std::vector<Part> made{
        { .path = Path::Translation, .paths = { "translation.x", "translation.y", "translation.z" },
            .of = [above](const Pose& pose) { return glm::vec4(above * pose.placement.position, 0.0F); }, .exact = true },
        { .path = Path::Rotation, .paths = { "rotation.x", "rotation.y", "rotation.z" },
            .of = [above, own](const Pose& pose) { return asVector(glm::normalize(above * pose.placement.rotation * glm::inverse(own))); },
            .exact = false },
        { .path = Path::Scale, .paths = { "scale.x", "scale.y", "scale.z" },
            .of = [](const Pose& pose) { return glm::vec4(pose.placement.scale, 0.0F); }, .exact = true },
    };
    const float aspect = aspect_;
    const bool tall = aspect > 0.0F && aspect < 1.0F;
    if (item.kind() == item::Item::Kind::Camera) {
        // the angle runs across the shorter side, which is the height but in a picture taller
        // than it is wide, where the angle from bottom to top is no sum of it
        made.push_back({ .path = Path::Yfov, .paths = { "lens.fov" },
            .of = [aspect](const Pose& pose) { return glm::vec4(item::vertical(glm::radians(pose.lens.fov), aspect), 0.0F, 0.0F, 0.0F); },
            .exact = !tall });
        made.push_back({ .path = Path::Magnification, .paths = { "lens.extent" },
            .of = [aspect](const Pose& pose) { return glm::vec4(pose.lens.extent * aspect, pose.lens.extent, 0.0F, 0.0F); }, .exact = true });
        made.push_back({ .path = Path::Clipping, .paths = { "lens.near", "lens.far" },
            .of = [](const Pose& pose) { return glm::vec4(pose.lens.clipping, 0.0F, 0.0F); }, .exact = true });
    } else if (item.kind() == item::Item::Kind::Light) {
        made.push_back({ .path = Path::Colour, .paths = { "emission.red", "emission.green", "emission.blue" },
            .of = [](const Pose& pose) { return glm::vec4(pose.emission.colour, 0.0F); }, .exact = true });
        made.push_back({ .path = Path::Intensity, .paths = { "emission.intensity" },
            .of = [](const Pose& pose) { return glm::vec4(pose.emission.intensity, 0.0F, 0.0F, 0.0F); }, .exact = true });
        made.push_back({ .path = Path::Cone, .paths = { "emission.cone", "emission.delta" },
            .of = [](const Pose& pose) { return glm::vec4(pose.emission.cone, pose.emission.cone - pose.emission.delta, 0.0F, 0.0F); },
            .exact = true });
    }
    return made;
}

/**
 **/
std::optional<interchange::Channel> Exporter::channel(const item::Item& item, const Curves& curves, const Part& part) const {
    Moving moving;
    float first = std::numeric_limits<float>::infinity();
    float last = -std::numeric_limits<float>::infinity();
    for (const std::string& path : part.paths) {
        const auto found = curves.find(path);
        if (found == curves.end() || found->second.empty()) {
            continue;
        }
        const std::vector<v3d::animation::Curve::Key>& keys = found->second.keys();
        first = std::min(first, keys.front().frame);
        last = std::max(last, keys.back().frame);
        if (keys.size() > 1) {
            moving.emplace_back(path, &found->second);
        }
    }
    if (!std::isfinite(first)) {
        return std::nullopt;
    }
    if (moving.empty()) {
        // every curve holds one value, which one key holds
        interchange::Channel made;
        made.path = part.path;
        made.times.push_back(first / rate_);
        made.values.push_back(part.of(poseAt(item, curves, first)));
        return made;
    }
    if (part.exact) {
        if (std::optional<interchange::Channel> made = keyed(item, curves, part, moving)) {
            return made;
        }
    }
    return sampled(item, curves, part, first, last);
}

/**
 **/
std::optional<interchange::Channel> Exporter::keyed(const item::Item& item, const Curves& curves, const Part& part,
    const Moving& moving) const {
    const std::optional<interchange::Channel::Interpolation> interpolation = interpolationOf(moving);
    if (!interpolation) {
        return std::nullopt;
    }
    interchange::Channel made;
    made.path = part.path;
    made.interpolation = *interpolation;
    const std::vector<v3d::animation::Curve::Key>& reference = moving.front().second->keys();
    for (std::size_t key = 0; key < reference.size(); key++) {
        const float frame = reference[key].frame;
        made.times.push_back(frame / rate_);
        made.values.push_back(part.of(poseAt(item, curves, frame)));
        if (made.interpolation == interchange::Channel::Interpolation::CubicSpline) {
            made.inTangents.push_back(tangent(item, curves, part, moving, key, true));
            made.outTangents.push_back(tangent(item, curves, part, moving, key, false));
        }
    }
    return made;
}

/**
 **/
glm::vec4 Exporter::tangent(const item::Item& item, const Curves& curves, const Part& part, const Moving& moving, std::size_t key,
    bool arriving) const {
    // a part is a sum of its properties, so its change for a change of theirs is the same at any
    // value. A tangent is in value per second, and a slope in value per frame
    const float frame = moving.front().second->keys()[key].frame;
    const std::map<std::string, float> at = sampleAll(curves, frame);
    std::map<std::string, float> moved = at;
    for (const auto& [path, curve] : moving) {
        moved[path] += slopeOf(curve->keys(), key, arriving) * rate_;
    }
    return part.of(posed(item.kind(), pose(item), moved)) - part.of(posed(item.kind(), pose(item), at));
}

/**
 **/
interchange::Channel Exporter::sampled(const item::Item& item, const Curves& curves, const Part& part, float first, float last) const {
    std::vector<float> frames{ first };
    // the whole frames strictly between the first key and the last
    constexpr v3d::type::Range<std::int32_t> FRAMES{ .minimum = std::numeric_limits<std::int32_t>::min(),
        .maximum = std::numeric_limits<std::int32_t>::max() };
    const std::optional<std::int32_t> from = v3d::type::toInteger(std::floor(first) + 1.0F, FRAMES);
    const std::optional<std::int32_t> to = v3d::type::toInteger(std::ceil(last) - 1.0F, FRAMES);
    if (from && to) {
        for (std::int32_t frame = *from; frame <= *to; frame++) {
            frames.push_back(static_cast<float>(frame));
        }
    }
    if (last - first >= v3d::animation::Curve::SAME_FRAME) {
        frames.push_back(last);
    }
    interchange::Channel made;
    made.path = part.path;
    for (const float frame : frames) {
        glm::vec4 value = part.of(poseAt(item, curves, frame));
        // a quaternion and its negative are one rotation, and the one nearer the last turns the
        // short way to it
        if (part.path == interchange::Channel::Path::Rotation && !made.values.empty() && glm::dot(made.values.back(), value) < 0.0F) {
            value = -value;
        }
        made.times.push_back(frame / rate_);
        made.values.push_back(value);
    }
    return made;
}

/**
 **/
Pose Exporter::poseAt(const item::Item& item, const Curves& curves, float frame) {
    // as the scene evaluates a frame, whose curves keyed at different frames can cross between them
    Pose made = posed(item.kind(), pose(item), sampleAll(curves, frame));
    made.lens = made.lens.clamped();
    made.emission = made.emission.clamped();
    return made;
}

};  // namespace v3d::editor::scene::exchange
