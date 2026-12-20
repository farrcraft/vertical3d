/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Importer.h"

#include <api/animation/Curve.h>
#include <api/brep/Assign.h>
#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/HalfEdge.h>
#include <api/brep/Index.h>
#include <api/brep/Layer.h>
#include <api/brep/build/Options.h>
#include <api/brep/build/Builder.h>
#include <api/brep/build/Built.h>
#include <api/brep/build/Polygons.h>
#include <api/curve/Curve.h>
#include <api/curve/Curves.h>
#include <api/interchange/Attribute.h>
#include <api/interchange/Camera.h>
#include <api/interchange/Channel.h>
#include <api/interchange/Crease.h>
#include <api/interchange/Curves.h>
#include <api/interchange/Light.h>
#include <api/interchange/Mesh.h>
#include <api/interchange/Node.h>
#include <api/interchange/PointCrease.h>
#include <api/interchange/Scene.h>
#include <api/type/Failure.h>
#include <api/type/Transform.h>
#include <vertical3d/src/scene/item/Camera.h>
#include <vertical3d/src/scene/item/Curve.h>
#include <vertical3d/src/scene/item/Group.h>
#include <vertical3d/src/scene/Import.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Light.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Properties.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <glm/ext/quaternion_float.hpp>
#include <glm/ext/quaternion_trigonometric.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::scene {

namespace {

/**
 * A file's attribute spread onto every corner, one value for each entry of the mesh's indices,
 * or nothing when it does not hold one value for each part of its domain.
 **/
template <typename T>
std::optional<std::vector<T>> spread(const interchange::Mesh& source, const interchange::Attribute<T>& attribute,
    const std::vector<std::size_t>& faceOf) {
    std::size_t wanted = 1;
    if (attribute.domain == interchange::Domain::Face) {
        wanted = source.counts.size();
    } else if (attribute.domain == interchange::Domain::Point) {
        wanted = source.points.size();
    } else if (attribute.domain == interchange::Domain::Corner) {
        wanted = source.indices.size();
    }
    if (attribute.values.size() != wanted || wanted == 0) {
        return std::nullopt;
    }
    std::vector<T> values;
    values.reserve(source.indices.size());
    for (std::size_t corner = 0; corner < source.indices.size(); corner++) {
        switch (attribute.domain) {
            case interchange::Domain::Mesh:
                values.push_back(attribute.values.front());
                break;
            case interchange::Domain::Face:
                values.push_back(attribute.values[faceOf[corner]]);
                break;
            case interchange::Domain::Point:
                if (source.indices[corner] >= wanted) {
                    return std::nullopt;
                }
                values.push_back(attribute.values[source.indices[corner]]);
                break;
            case interchange::Domain::Corner:
                values.push_back(attribute.values[corner]);
                break;
        }
    }
    return values;
}

/**
 * Move a colour from the corners onto the points when every corner at each point holds the same.
 **/
void ontoPoints(v3d::brep::BRep* mesh, std::string_view name) {
    v3d::brep::Layer* layer = mesh->attributes().find(name);
    const std::vector<glm::vec4>* corners = mesh->attributes().values<glm::vec4>(name);
    if (layer == nullptr || corners == nullptr) {
        return;
    }
    std::vector<std::optional<glm::vec4>> found(mesh->vertexCount());
    for (v3d::brep::Index corner = 0; corner < mesh->edgeCount(); corner++) {
        std::optional<glm::vec4>& at = found[mesh->edge(corner)->vertex()];
        if (at && *at != (*corners)[corner]) {
            return;
        }
        at = (*corners)[corner];
    }
    std::vector<glm::vec4> points;
    points.reserve(found.size());
    for (const std::optional<glm::vec4>& at : found) {
        points.push_back(at.value_or(v3d::brep::UNPAINTED));
    }
    layer->domain = v3d::brep::Domain::Point;
    layer->values = std::move(points);
    mesh->touch();
}

/**
 * Give a built mesh a file's creases, along the edges and at the points the file's points became.
 *
 * @return how many creases name points that no edge joins, or a point no face names
 **/
std::size_t addCreases(const interchange::Mesh& source, const v3d::brep::build::Built& built) {
    v3d::brep::BRep& mesh = *built.mesh;
    const auto vertexOf = [&built](std::uint32_t point) {
        return point < built.vertices.size() ? built.vertices[point] : v3d::brep::INVALID_ID;
    };
    // each half edge's start is the end of the one before it, and a next one starts at its end
    std::unordered_map<std::uint64_t, v3d::brep::Index> edgeOf;
    for (v3d::brep::Index edge = 0; edge < mesh.edgeCount(); edge++) {
        const v3d::brep::HalfEdge* half = mesh.edge(edge);
        if (half->next() == v3d::brep::INVALID_ID) {
            continue;
        }
        const v3d::brep::HalfEdge* next = mesh.edge(half->next());
        const auto [low, high] = std::minmax(half->vertex(), next->vertex());
        edgeOf[(static_cast<std::uint64_t>(low) << 32U) | high] = next->fullEdge();
    }
    std::size_t lost = 0;
    std::map<float, std::vector<v3d::brep::Index>> edges;
    for (const interchange::Crease& crease : source.creases) {
        const auto [low, high] = std::minmax(vertexOf(crease.from), vertexOf(crease.to));
        const auto found = edgeOf.find((static_cast<std::uint64_t>(low) << 32U) | high);
        if (high == v3d::brep::INVALID_ID || found == edgeOf.end()) {
            lost++;
            continue;
        }
        edges[crease.sharpness].push_back(found->second);
    }
    std::map<float, std::vector<v3d::brep::Index>> points;
    for (const interchange::PointCrease& crease : source.pointCreases) {
        const v3d::brep::Index vertex = vertexOf(crease.point);
        if (vertex == v3d::brep::INVALID_ID) {
            lost++;
            continue;
        }
        points[crease.sharpness].push_back(vertex);
    }
    // every edge and vertex is the mesh's, and the attributes are new, so none of these refuses
    for (const auto& [sharpness, parts] : edges) {
        std::ignore = v3d::brep::setCrease(mesh, v3d::brep::Domain::Edge, parts, sharpness);
    }
    for (const auto& [sharpness, parts] : points) {
        std::ignore = v3d::brep::setCrease(mesh, v3d::brep::Domain::Point, parts, sharpness);
    }
    return lost;
}

};  // namespace

/**
 **/
Importer::Importer(const interchange::Scene& scene, float rate) :
    scene_(scene), rate_(rate), meshes_(scene.meshes.size()), built_(scene.meshes.size(), false) {
}

/**
 **/
Import Importer::run() {
    // the item each node became, and the turn its item has against the node's own frame
    std::vector<std::size_t> itemOf(scene_.nodes.size(), 0);
    corrections_.assign(scene_.nodes.size(), glm::identity<glm::quat>());
    for (std::size_t index = 0; index < scene_.nodes.size(); index++) {
        itemOf[index] = addNode(scene_.nodes[index], index, itemOf);
    }
    for (const interchange::Channel& channel : scene_.channels) {
        if (channel.node < scene_.nodes.size()) {
            addChannel(channel, itemOf[channel.node]);
        }
    }
    return std::move(import_);
}

/**
 **/
glm::quat Importer::halfTurn() {
    return glm::angleAxis(glm::pi<float>(), glm::vec3(0.0F, 1.0F, 0.0F));
}

/**
 **/
item::Camera::Lens Importer::lensOf(const interchange::Camera& camera) {
    item::Camera::Lens lens;
    if (camera.projection == interchange::Camera::Projection::Orthographic) {
        lens.projection = item::Camera::Projection::Orthographic;
        lens.extent = camera.magnification.y;
    } else {
        float fov = camera.yfov;
        if (camera.aspect > 0.0F && camera.aspect < 1.0F) {
            fov = 2.0F * std::atan(std::tan(fov / 2.0F) * camera.aspect);
        }
        lens.fov = glm::degrees(fov);
    }
    lens.clipping.x = camera.clipping.x;
    // a camera with no far plane is given the far plane of a new one
    if (camera.clipping.y > 0.0F) {
        lens.clipping.y = camera.clipping.y;
    }
    return lens;
}

/**
 **/
item::Light::Emission Importer::emissionOf(const interchange::Light& light) {
    item::Light::Emission emission;
    if (light.type == interchange::Light::Type::Distant) {
        emission.type = item::Light::Type::Distant;
    } else if (light.type == interchange::Light::Type::Spot) {
        emission.type = item::Light::Type::Spot;
        emission.cone = light.outerCone;
        emission.delta = light.outerCone - light.innerCone;
    }
    emission.colour = light.colour;
    emission.intensity = light.intensity;
    return emission;
}

/**
 **/
glm::quat Importer::parentCorrection(const interchange::Node& node) const {
    return node.parent && *node.parent < corrections_.size() ? corrections_[*node.parent] : glm::identity<glm::quat>();
}

/**
 **/
std::size_t Importer::addNode(const interchange::Node& node, std::size_t index, const std::vector<std::size_t>& itemOf) {
    std::vector<boost::shared_ptr<item::Item>> made;
    if (node.mesh) {
        const boost::shared_ptr<v3d::brep::BRep> geometry = mesh(*node.mesh);
        if (geometry) {
            made.push_back(boost::make_shared<item::Mesh>(geometry));
        }
    }
    if (node.camera && *node.camera < scene_.cameras.size()) {
        const boost::shared_ptr<item::Camera> camera = boost::make_shared<item::Camera>();
        const item::Camera::Lens lens = lensOf(scene_.cameras[*node.camera]);
        if (lens.valid()) {
            camera->lens(lens);
        } else {
            import_.notes.push_back("camera " + scene_.cameras[*node.camera].name + " has a lens the editor cannot use, so it has a new camera's");
        }
        made.push_back(camera);
    }
    if (node.light && *node.light < scene_.lights.size()) {
        const boost::shared_ptr<item::Light> light = boost::make_shared<item::Light>();
        item::Light::Emission emission = emissionOf(scene_.lights[*node.light]);
        if (!emission.valid()) {
            import_.notes.push_back("light " + scene_.lights[*node.light].name + " has a value the editor cannot use, so it has a new light's");
            const item::Light::Type type = emission.type;
            emission = item::Light::Emission();
            emission.type = type;
        }
        light->emission(emission);
        made.push_back(light);
    }
    if (node.curves && *node.curves < scene_.curves.size()) {
        made.push_back(curves(scene_.curves[*node.curves]));
    }
    if (made.empty()) {
        made.push_back(boost::make_shared<item::Group>());
    }
    for (const boost::shared_ptr<item::Item>& item : made) {
        item->name(node.name);
    }
    // the others go beneath the first, so its flags hide them too
    made.front()->shown({ .views = node.visible, .renders = node.visible && node.renders });

    corrections_[index] = turned(*made.front()) ? halfTurn() : glm::identity<glm::quat>();
    const glm::quat back = glm::inverse(parentCorrection(node));
    v3d::type::Transform placement = node.placement;
    placement.position = back * placement.position;
    placement.rotation = back * placement.rotation * corrections_[index];
    made.front()->placement(placement);
    std::optional<std::size_t> parent;
    if (node.parent && *node.parent < itemOf.size()) {
        parent = itemOf[*node.parent];
    }
    const std::size_t first = add(made.front(), parent);

    // the others sit in the first one's frame, turned as their own kind needs
    for (std::size_t other = 1; other < made.size(); other++) {
        v3d::type::Transform beside;
        beside.rotation = glm::inverse(corrections_[index]) * (turned(*made[other]) ? halfTurn() : glm::identity<glm::quat>());
        made[other]->placement(beside);
        add(made[other], first);
    }
    return first;
}

/**
 **/
boost::shared_ptr<v3d::editor::scene::item::Curve> Importer::curves(const interchange::Curves& read) {
    const boost::shared_ptr<v3d::curve::Curves> geometry = boost::make_shared<v3d::curve::Curves>();
    for (const v3d::curve::Curve& each : read.curves) {
        const auto added = geometry->add(each);
        if (!added) {
            import_.notes.push_back("a curve of " + read.name + " is left out, because " + added.error().reason);
        }
    }
    const boost::shared_ptr<v3d::editor::scene::item::Curve> item = boost::make_shared<v3d::editor::scene::item::Curve>(geometry);
    v3d::editor::scene::item::Curve::Style style{ .renders = true };
    if (std::isfinite(read.width) && read.width > 0.0F) {
        style.width = read.width;
    }
    item->style(style);
    return item;
}

/**
 **/
bool Importer::turned(const item::Item& item) {
    return item.kind() == item::Item::Kind::Camera || item.kind() == item::Item::Kind::Light;
}

/**
 **/
std::size_t Importer::add(const boost::shared_ptr<item::Item>& item, std::optional<std::size_t> parent) {
    import_.items.push_back(item);
    import_.parents.push_back(parent);
    import_.curves.emplace_back();
    return import_.items.size() - 1;
}

/**
 **/
boost::shared_ptr<v3d::brep::BRep> Importer::mesh(std::size_t index) {
    if (index >= meshes_.size()) {
        return {};
    }
    if (!built_[index]) {
        built_[index] = true;
        const interchange::Mesh& source = scene_.meshes[index];
        v3d::brep::build::Options options;
        options.winding = v3d::brep::build::Winding::CounterClockwise;
        options.joinTriangles = source.triangulated;
        std::vector<std::string> onPoints;
        const auto built = v3d::brep::build::mesh(polygonsOf(source, &onPoints), options);
        if (!built) {
            import_.notes.push_back("mesh " + source.name + " could not be built, because " + built.error().reason +
                ", so its node is a group");
        } else {
            if (built->skipped > 0) {
                import_.notes.push_back("mesh " + source.name + " has " + std::to_string(built->skipped) +
                    " faces with no area, which are left out");
            }
            for (const std::string& name : onPoints) {
                ontoPoints(built->mesh.get(), name);
            }
            if (const std::size_t lost = addCreases(source, *built); lost > 0) {
                import_.notes.push_back("mesh " + source.name + " has " + std::to_string(lost) +
                    " creases at points no edge of it joins, which are left out");
            }
            meshes_[index] = built->mesh;
        }
    }
    return meshes_[index];
}

/**
 **/
v3d::brep::build::Polygons Importer::polygonsOf(const interchange::Mesh& source, std::vector<std::string>* onPoints) {
    v3d::brep::build::Polygons polygons{ .points = source.points, .counts = source.counts, .indices = source.indices, .corners = {}, .normals = {} };
    std::vector<std::size_t> faceOf;
    faceOf.reserve(source.indices.size());
    for (std::size_t face = 0; face < source.counts.size(); face++) {
        faceOf.insert(faceOf.end(), source.counts[face], face);
    }
    if (faceOf.size() != source.indices.size()) {
        // the build refuses counts that do not cover the indices, and says why
        return polygons;
    }
    const auto unfit = [this, &source](const std::string& name) {
        import_.notes.push_back("attribute " + name + " of mesh " + source.name + " does not hold one value for each part, so it is left out");
    };
    if (source.normals) {
        if (std::optional<std::vector<glm::vec3>> normals = spread(source, *source.normals, faceOf)) {
            polygons.normals = std::move(*normals);
        } else {
            unfit(source.normals->name);
        }
    }

    // the first set of each kind takes the name the mesh gives it, and the others keep the file's
    std::set<std::string, std::less<>> taken{ std::string(v3d::brep::Attributes::SHARP), std::string(v3d::brep::Attributes::FLAT),
        std::string(v3d::brep::Attributes::EDGE_CREASE), std::string(v3d::brep::Attributes::POINT_CREASE),
        std::string(v3d::brep::Attributes::CUSTOM_NORMAL) };
    const auto nameOf = [this, &source, &taken](std::size_t position, std::string_view first, const std::string& name) -> std::optional<std::string> {
        std::string chosen = position == 0 ? std::string(first) : name;
        if (chosen.empty() || !taken.insert(chosen).second) {
            import_.notes.push_back("attribute " + name + " of mesh " + source.name + " has a name another of its attributes has, so it is left out");
            return std::nullopt;
        }
        return chosen;
    };
    for (std::size_t set = 0; set < source.uvs.size(); set++) {
        const interchange::Attribute<glm::vec2>& uv = source.uvs[set];
        std::optional<std::vector<glm::vec2>> values = spread(source, uv, faceOf);
        if (!values) {
            unfit(uv.name);
            continue;
        }
        if (std::optional<std::string> name = nameOf(set, v3d::brep::Attributes::UV, uv.name)) {
            polygons.corners.push_back({ .name = *name, .domain = v3d::brep::Domain::Corner, .type = v3d::brep::Type::Uv, .values = std::move(*values) });
        }
    }
    for (std::size_t set = 0; set < source.colors.size(); set++) {
        const interchange::Attribute<glm::vec4>& colour = source.colors[set];
        std::optional<std::vector<glm::vec4>> values = spread(source, colour, faceOf);
        if (!values) {
            unfit(colour.name);
            continue;
        }
        if (std::optional<std::string> name = nameOf(set, v3d::brep::Attributes::COLOR, colour.name)) {
            // a colour the file holds on its points, or one for the whole mesh, stays on the points
            if (colour.domain == interchange::Domain::Point || colour.domain == interchange::Domain::Mesh) {
                onPoints->push_back(*name);
            }
            polygons.corners.push_back({ .name = *name, .domain = v3d::brep::Domain::Corner, .type = v3d::brep::Type::Color, .values = std::move(*values) });
        }
    }
    return polygons;
}

/**
 **/
void Importer::addChannel(const interchange::Channel& channel, std::size_t item) {
    const glm::quat back = glm::inverse(parentCorrection(scene_.nodes[channel.node]));
    const glm::quat correction = corrections_[channel.node];
    const scene::item::Item::Order order = import_.items[item]->order();
    const std::size_t count = std::min(channel.times.size(), channel.values.size());
    const bool cubic = channel.interpolation == interchange::Channel::Interpolation::CubicSpline &&
        channel.inTangents.size() >= count && channel.outTangents.size() >= count;

    // three curves, one an axis, keyed in step
    std::array<std::vector<v3d::animation::Curve::Key>, 3> keys;
    glm::vec3 near(0.0F);
    for (std::size_t index = 0; index < count; index++) {
        const float frame = channel.times[index] * rate_;
        if (!std::isfinite(frame) || (!keys[0].empty() && frame - keys[0].back().frame < v3d::animation::Curve::SAME_FRAME)) {
            continue;
        }
        const glm::vec4& raw = channel.values[index];
        glm::vec3 value(raw);
        glm::vec3 in(0.0F);
        glm::vec3 out(0.0F);
        if (channel.path == interchange::Channel::Path::Rotation) {
            const glm::quat rotation = back * glm::quat(raw.w, raw.x, raw.y, raw.z) * correction;
            value = eulerNear(glm::normalize(rotation), near, order);
            near = value;
        } else if (channel.path == interchange::Channel::Path::Translation) {
            value = back * value;
            if (cubic) {
                in = back * glm::vec3(channel.inTangents[index]);
                out = back * glm::vec3(channel.outTangents[index]);
            }
        } else if (cubic) {
            in = glm::vec3(channel.inTangents[index]);
            out = glm::vec3(channel.outTangents[index]);
        }
        for (std::size_t axis = 0; axis < 3; axis++) {
            const auto at = static_cast<glm::length_t>(axis);
            v3d::animation::Curve::Key read;
            read.frame = frame;
            read.value = value[at];
            read.in = in[at];
            read.out = out[at];
            keys[axis].push_back(key(channel, read, cubic));
        }
    }

    const char* part = "translation.";
    if (channel.path == interchange::Channel::Path::Rotation) {
        part = "rotation.";
    } else if (channel.path == interchange::Channel::Path::Scale) {
        part = "scale.";
    }
    for (std::size_t axis = 0; axis < 3; axis++) {
        if (keys[axis].empty()) {
            continue;
        }
        if (const std::expected<void, v3d::type::Failure> valid = v3d::animation::Curve::validate(keys[axis]); !valid) {
            import_.notes.push_back("the keys of node " + scene_.nodes[channel.node].name + " are left out, because " + valid.error().reason);
            return;
        }
        import_.curves[item][std::string(part) + AXES[axis]] = v3d::animation::Curve(keys[axis]);
    }
}

/**
 **/
v3d::animation::Curve::Key Importer::key(const interchange::Channel& channel, v3d::animation::Curve::Key made, bool cubic) const {
    made.automatic = false;
    if (channel.interpolation == interchange::Channel::Interpolation::CubicSpline) {
        made.interpolation = v3d::animation::Curve::Interpolation::Bezier;
        made.automatic = !cubic || channel.path == interchange::Channel::Path::Rotation;
        made.in /= rate_;
        made.out /= rate_;
        return made;
    }
    made.interpolation = channel.interpolation == interchange::Channel::Interpolation::Step ?
        v3d::animation::Curve::Interpolation::Step : v3d::animation::Curve::Interpolation::Linear;
    made.in = 0.0F;
    made.out = 0.0F;
    return made;
}

};  // namespace v3d::editor::scene
