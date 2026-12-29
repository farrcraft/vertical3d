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
#include <api/brep/Slots.h>
#include <api/brep/build/Options.h>
#include <api/brep/build/Builder.h>
#include <api/brep/build/Built.h>
#include <api/brep/build/Polygons.h>
#include <api/curve/Curve.h>
#include <api/curve/Curves.h>
#include <api/interchange/Camera.h>
#include <api/interchange/Channel.h>
#include <api/interchange/Curves.h>
#include <api/interchange/Light.h>
#include <api/interchange/Mesh.h>
#include <api/interchange/mesh/Attribute.h>
#include <api/interchange/mesh/Crease.h>
#include <api/interchange/mesh/PointCrease.h>
#include <api/interchange/mesh/Slot.h>
#include <api/interchange/Node.h>
#include <api/interchange/Scene.h>
#include <api/type/Failure.h>
#include <api/type/Transform.h>
#include <vertical3d/src/scene/deform/Targets.h>
#include <vertical3d/src/scene/exchange/Import.h>
#include <vertical3d/src/scene/item/Camera.h>
#include <vertical3d/src/scene/item/Curve.h>
#include <vertical3d/src/scene/item/Group.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Joint.h>
#include <vertical3d/src/scene/item/Light.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/look/Imported.h>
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
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>

#include "Into.h"
#include "Joints.h"
#include "Keys.h"
#include "shape/Weld.h"

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <glm/ext/quaternion_float.hpp>
#include <glm/ext/quaternion_trigonometric.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::scene::exchange {

namespace {

/**
 * A file's attribute spread onto every corner, one value for each entry of the mesh's indices,
 * or nothing when it does not hold one value for each part of its domain.
 **/
template <typename T>
std::optional<std::vector<T>> spread(const interchange::Mesh& source, const interchange::mesh::Attribute<T>& attribute,
    const std::vector<std::size_t>& faceOf) {
    std::size_t wanted = 1;
    if (attribute.domain == interchange::mesh::Domain::Face) {
        wanted = source.counts.size();
    } else if (attribute.domain == interchange::mesh::Domain::Point) {
        wanted = source.points.size();
    } else if (attribute.domain == interchange::mesh::Domain::Corner) {
        wanted = source.indices.size();
    }
    if (attribute.values.size() != wanted || wanted == 0) {
        return std::nullopt;
    }
    std::vector<T> values;
    values.reserve(source.indices.size());
    for (std::size_t corner = 0; corner < source.indices.size(); corner++) {
        switch (attribute.domain) {
            case interchange::mesh::Domain::Mesh:
                values.push_back(attribute.values.front());
                break;
            case interchange::mesh::Domain::Face:
                values.push_back(attribute.values[faceOf[corner]]);
                break;
            case interchange::mesh::Domain::Point:
                if (source.indices[corner] >= wanted) {
                    return std::nullopt;
                }
                values.push_back(attribute.values[source.indices[corner]]);
                break;
            case interchange::mesh::Domain::Corner:
                values.push_back(attribute.values[corner]);
                break;
        }
    }
    return values;
}

/**
 * Move a layer from the corners onto the points when every corner at each point holds the same.
 * A point no corner names takes UNPAINTED in a colour, and the type's zero in any other layer.
 **/
void ontoPoints(v3d::brep::BRep* mesh, std::string_view name) {
    v3d::brep::Layer* layer = mesh->attributes().find(name);
    if (layer == nullptr || layer->domain != v3d::brep::Domain::Corner) {
        return;
    }
    const bool colour = layer->type == v3d::brep::Type::Color;
    std::optional<v3d::brep::Values> moved = std::visit(
        [mesh, colour](const auto& corners) -> std::optional<v3d::brep::Values> {
            using Value = std::decay_t<decltype(corners)>::value_type;
            std::vector<std::optional<Value>> found(mesh->vertexCount());
            for (v3d::brep::Index corner = 0; corner < mesh->edgeCount(); corner++) {
                std::optional<Value>& at = found[mesh->edge(corner)->vertex()];
                if (at && *at != corners[corner]) {
                    return std::nullopt;
                }
                at = corners[corner];
            }
            // colour is captured implicitly. Only the glm::vec4 instantiation reads it, and Clang
            // reports an explicit capture that the other instantiations leave unused.
            const Value unset = [&] {
                if constexpr (std::is_same_v<Value, glm::vec4>) {
                    return colour ? v3d::brep::UNPAINTED : glm::vec4(0.0F);
                } else {
                    return Value{};
                }
            }();
            std::vector<Value> points;
            points.reserve(found.size());
            for (const std::optional<Value>& at : found) {
                points.push_back(at.value_or(unset));
            }
            return v3d::brep::Values(std::move(points));
        },
        layer->values);
    if (!moved) {
        return;
    }
    layer->domain = v3d::brep::Domain::Point;
    layer->values = std::move(*moved);
    mesh->touch();
}

/**
 * The layer type that holds an interchange attribute's values.
 **/
template <typename T>
v3d::brep::Type typeOf() {
    if constexpr (std::is_same_v<T, bool>) {
        return v3d::brep::Type::Bool;
    } else if constexpr (std::is_same_v<T, std::int32_t>) {
        return v3d::brep::Type::Int;
    } else if constexpr (std::is_same_v<T, float>) {
        return v3d::brep::Type::Float;
    } else if constexpr (std::is_same_v<T, glm::vec2>) {
        return v3d::brep::Type::Float2;
    } else if constexpr (std::is_same_v<T, glm::vec3>) {
        return v3d::brep::Type::Float3;
    } else {
        return v3d::brep::Type::Float4;
    }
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
        const auto [low, high] = std::minmax({ half->vertex(), next->vertex() });
        edgeOf[(static_cast<std::uint64_t>(low) << 32U) | high] = next->fullEdge();
    }
    std::size_t lost = 0;
    std::map<float, std::vector<v3d::brep::Index>> edges;
    for (const interchange::mesh::Crease& crease : source.creases) {
        const auto [low, high] = std::minmax({ vertexOf(crease.from), vertexOf(crease.to) });
        const auto found = edgeOf.find((static_cast<std::uint64_t>(low) << 32U) | high);
        if (high == v3d::brep::INVALID_ID || found == edgeOf.end()) {
            lost++;
            continue;
        }
        edges[crease.sharpness].push_back(found->second);
    }
    std::map<float, std::vector<v3d::brep::Index>> points;
    for (const interchange::mesh::PointCrease& crease : source.pointCreases) {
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
Importer::Importer(const interchange::Scene& scene, const Into& into) :
    scene_(scene), rate_(into.rate), meshes_(scene.meshes.size()), built_(scene.meshes.size(), false), skins_(scene, &import_.notes),
    shapes_(scene, &import_.notes), figures_(scene, into, &import_.notes) {
}

/**
 **/
Import Importer::run() {
    import_.materials = look::importMaterials(scene_, &import_.notes);
    // the item each node became, and the turn its item has against the node's own frame
    std::vector<std::size_t> itemOf(scene_.nodes.size(), 0);
    corrections_.assign(scene_.nodes.size(), glm::identity<glm::quat>());
    meshOf_.assign(scene_.nodes.size(), std::nullopt);
    cameraOf_.assign(scene_.nodes.size(), std::nullopt);
    lightOf_.assign(scene_.nodes.size(), std::nullopt);
    for (std::size_t index = 0; index < scene_.nodes.size(); index++) {
        itemOf[index] = addNode(scene_.nodes[index], index, itemOf);
    }
    lengthen(import_.items, import_.parents);
    skins_.follow(itemOf, meshOf_, &import_);
    shapes_.blend(meshOf_, rate_, &import_);
    figures_.finish(&import_);
    for (const interchange::Channel& channel : scene_.channels) {
        // the clips of a rig alone key its joints
        const bool placed = channel.path == interchange::Channel::Path::Translation || channel.path == interchange::Channel::Path::Rotation ||
            channel.path == interchange::Channel::Path::Scale;
        if (channel.node >= scene_.nodes.size() || (placed && figures_.joint(channel.node))) {
            continue;
        }
        if (placed) {
            addChannel(channel, itemOf[channel.node]);
        } else {
            addPropertyChannel(channel);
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
        lens.fov = glm::degrees(item::acrossShorter(camera.yfov, camera.aspect));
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
item::Item::Order Importer::orderOf(interchange::Node::Order order) {
    switch (order) {
        case interchange::Node::Order::XYZ:
            return item::Item::Order::XYZ;
        case interchange::Node::Order::XZY:
            return item::Item::Order::XZY;
        case interchange::Node::Order::YXZ:
            return item::Item::Order::YXZ;
        case interchange::Node::Order::YZX:
            return item::Item::Order::YZX;
        case interchange::Node::Order::ZXY:
            return item::Item::Order::ZXY;
        case interchange::Node::Order::ZYX:
            return item::Item::Order::ZYX;
    }
    return item::Item::Order::XYZ;
}

/**
 **/
glm::quat Importer::parentCorrection(const interchange::Node& node) const {
    return node.parent && *node.parent < corrections_.size() ? corrections_[*node.parent] : glm::identity<glm::quat>();
}

/**
 **/
boost::shared_ptr<item::Item> Importer::camera(const interchange::Camera& source) {
    const boost::shared_ptr<item::Camera> made = boost::make_shared<item::Camera>();
    const item::Camera::Lens lens = lensOf(source);
    if (lens.valid()) {
        made->lens(lens);
    } else {
        import_.notes.push_back("camera " + source.name + " has a lens the editor cannot use, so it has a new camera's");
    }
    return made;
}

/**
 **/
boost::shared_ptr<item::Item> Importer::light(const interchange::Light& source) {
    const boost::shared_ptr<item::Light> made = boost::make_shared<item::Light>();
    item::Light::Emission emission = emissionOf(source);
    if (!emission.valid()) {
        import_.notes.push_back("light " + source.name + " has a value the editor cannot use, so it has a new light's");
        const item::Light::Type type = emission.type;
        emission = item::Light::Emission();
        emission.type = type;
    }
    made->emission(emission);
    return made;
}

/**
 **/
std::size_t Importer::addNode(const interchange::Node& node, std::size_t index, const std::vector<std::size_t>& itemOf) {
    std::vector<boost::shared_ptr<item::Item>> made;
    const boost::shared_ptr<item::Item> flat = figures_.item(index);
    if (flat) {
        made.push_back(flat);
    } else if (skins_.joint(index)) {
        made.push_back(boost::make_shared<item::Joint>());
    }
    if (node.mesh) {
        const boost::shared_ptr<v3d::brep::BRep> geometry = mesh(*node.mesh);
        if (geometry) {
            const boost::shared_ptr<item::Mesh> placed = boost::make_shared<item::Mesh>(geometry);
            placed->materials(wornOn(*node.mesh));
            made.push_back(placed);
        }
    }
    if (node.camera && *node.camera < scene_.cameras.size()) {
        made.push_back(camera(scene_.cameras[*node.camera]));
    }
    if (node.light && *node.light < scene_.lights.size()) {
        made.push_back(light(scene_.lights[*node.light]));
    }
    if (node.curves && *node.curves < scene_.curves.size()) {
        made.push_back(curves(scene_.curves[*node.curves]));
    }
    if (made.empty()) {
        made.push_back(boost::make_shared<item::Group>());
    }
    for (const boost::shared_ptr<item::Item>& item : made) {
        if (item != flat) {
            item->name(node.name);
        }
    }
    // the others go beneath the first, so its flags hide them too
    made.front()->shown({ .views = node.visible, .renders = node.visible && node.renders });

    corrections_[index] = turned(*made.front()) ? halfTurn() : glm::identity<glm::quat>();
    const glm::quat back = glm::inverse(parentCorrection(node));
    v3d::type::Transform placement = node.placement;
    placement.position = back * placement.position;
    placement.rotation = back * placement.rotation * corrections_[index];
    if (!figures_.joint(index)) {
        placeAt(made.front().get(), placement);
        made.front()->order(orderOf(node.order));
    }
    std::optional<std::size_t> parent;
    if (node.parent && *node.parent < itemOf.size()) {
        parent = itemOf[*node.parent];
    }
    if (figures_.joint(index)) {
        parent = aboveJoint(index, parent);
    }
    const std::size_t first = add(made.front(), parent);
    remember(*made.front(), index, first);
    figures_.became(*made.front(), index, first);

    // the others sit in the first one's frame, turned as their own kind needs
    for (std::size_t other = 1; other < made.size(); other++) {
        v3d::type::Transform beside;
        beside.rotation = glm::inverse(corrections_[index]) * (turned(*made[other]) ? halfTurn() : glm::identity<glm::quat>());
        made[other]->placement(beside);
        remember(*made[other], index, add(made[other], first));
    }
    return first;
}

/**
 **/
std::size_t Importer::aboveJoint(std::size_t node, const std::optional<std::size_t>& parent) {
    if (const std::optional<std::size_t> above = figures_.above(node)) {
        return *above;
    }
    const boost::shared_ptr<item::Item> figure = figures_.figure(node);
    v3d::type::Transform placement;
    placement.rotation = glm::inverse(parentCorrection(scene_.nodes[node]));
    figure->placement(placement);
    const std::size_t place = add(figure, parent);
    figures_.became(*figure, node, place);
    return place;
}

/**
 **/
void Importer::remember(const item::Item& item, std::size_t node, std::size_t made) {
    if (item.kind() == item::Item::Kind::Mesh) {
        meshOf_[node] = made;
    } else if (item.kind() == item::Item::Kind::Camera) {
        cameraOf_[node] = made;
    } else if (item.kind() == item::Item::Kind::Light) {
        lightOf_[node] = made;
    }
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
        v3d::brep::build::Polygons polygons = polygonsOf(source, &onPoints);
        std::vector<v3d::brep::Index> became;
        const bool parted = skins_.worn(index) || !source.targets.empty();
        if (parted) {
            became = shape::weld(source, skins_.worn(index), &polygons);
            options.weld = false;
        }
        auto built = v3d::brep::build::mesh(polygons, options);
        if (!built) {
            import_.notes.push_back("mesh " + source.name + " could not be built, because " + built.error().reason +
                ", so its node is a group");
        } else {
            if (built->skipped > 0) {
                import_.notes.push_back("mesh " + source.name + " has " + std::to_string(built->skipped) +
                    " faces with no area, which are left out");
            }
            if (parted) {
                built->vertices = became;
            }
            if (skins_.worn(index)) {
                skins_.weigh(index, *built);
            }
            shapes_.add(index, *built);
            for (const std::string& name : onPoints) {
                ontoPoints(built->mesh.get(), name);
            }
            if (const std::size_t lost = addCreases(source, *built); lost > 0) {
                import_.notes.push_back("mesh " + source.name + " has " + std::to_string(lost) +
                    " creases at points no edge of it joins, which are left out");
            }
            addSlots(source, built->mesh.get());
            meshes_[index] = built->mesh;
        }
    }
    return meshes_[index];
}

/**
 **/
item::Mesh::Mapping Importer::wornOn(std::size_t index) const {
    item::Mesh::Mapping worn;
    for (const interchange::mesh::Slot& slot : scene_.meshes[index].slots) {
        if (slot.material && *slot.material < import_.materials.size() && std::ranges::contains(meshes_[index]->slots(), slot.name)) {
            worn.try_emplace(slot.name, import_.materials[*slot.material].id);
        }
    }
    return worn;
}

/**
 **/
void Importer::addSlots(const interchange::Mesh& source, v3d::brep::BRep* mesh) {
    const std::vector<std::int32_t>* corners = mesh->attributes().values<std::int32_t>(v3d::brep::Attributes::MATERIAL);
    if (corners == nullptr) {
        return;
    }
    std::vector<std::vector<v3d::brep::Index>> faces(source.slots.size());
    for (v3d::brep::Index face = 0; face < mesh->faceCount(); face++) {
        const std::int32_t slot = (*corners)[mesh->face(face)->edge()];
        if (slot >= 0 && static_cast<std::size_t>(slot) < faces.size()) {
            faces[static_cast<std::size_t>(slot)].push_back(face);
        }
    }
    mesh->attributes().remove(v3d::brep::Attributes::MATERIAL);
    for (std::size_t slot = 0; slot < faces.size(); slot++) {
        const std::expected<v3d::brep::Index, v3d::type::Failure> added = v3d::brep::addSlot(*mesh, source.slots[slot].name);
        if (!added) {
            import_.notes.push_back("a slot of mesh " + source.name + " is left out, because " + added.error().reason);
            continue;
        }
        // the slot and the faces are the mesh's, so this does not refuse
        std::ignore = v3d::brep::setSlot(*mesh, faces[slot], *added);
    }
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
        std::string(v3d::brep::Attributes::CUSTOM_NORMAL), std::string(v3d::brep::Attributes::MATERIAL),
        std::string(v3d::brep::Attributes::WEIGHTS) };
    const Corners corners{ .source = source, .faceOf = faceOf, .taken = &taken, .polygons = &polygons, .onPoints = onPoints };
    for (std::size_t set = 0; set < source.uvs.size(); set++) {
        addCorners(corners, source.uvs[set], set == 0 ? v3d::brep::Attributes::UV : source.uvs[set].name, v3d::brep::Type::Uv);
    }
    for (std::size_t set = 0; set < source.colors.size(); set++) {
        addCorners(corners, source.colors[set], set == 0 ? v3d::brep::Attributes::COLOR : source.colors[set].name, v3d::brep::Type::Color);
    }
    for (const interchange::mesh::AnyAttribute& other : source.others) {
        std::visit(
            [&](const auto& attribute) {
                using Value = std::decay_t<decltype(attribute.values)>::value_type;
                addCorners(corners, attribute, attribute.name, typeOf<Value>());
            },
            other);
    }
    if (!source.slots.empty()) {
        if (source.faceSlots.size() != source.counts.size()) {
            import_.notes.push_back("mesh " + source.name + " does not say which slot each of its faces is in, so it wears no material");
            return polygons;
        }
        std::vector<std::int32_t> slots;
        slots.reserve(faceOf.size());
        for (const std::size_t face : faceOf) {
            slots.push_back(source.faceSlots[face]);
        }
        polygons.corners.push_back({ .name = std::string(v3d::brep::Attributes::MATERIAL), .domain = v3d::brep::Domain::Corner,
            .type = v3d::brep::Type::Int, .values = std::move(slots) });
    }
    return polygons;
}

template <typename T>
void Importer::addCorners(const Corners& corners, const interchange::mesh::Attribute<T>& attribute, std::string_view name, v3d::brep::Type type) {
    const interchange::Mesh& source = corners.source;
    std::optional<std::vector<T>> values = spread(source, attribute, corners.faceOf);
    if (!values) {
        import_.notes.push_back("attribute " + attribute.name + " of mesh " + source.name + " does not hold one value for each part, so it is left out");
        return;
    }
    if (name.empty() || deform::reserved(name, type) || !corners.taken->emplace(name).second) {
        import_.notes.push_back("attribute " + attribute.name + " of mesh " + source.name + " has a name another of its attributes has, so it is left out");
        return;
    }
    // an attribute other than a UV set that the file holds on its points, or for the whole mesh,
    // stays on the points
    if (type != v3d::brep::Type::Uv && (attribute.domain == interchange::mesh::Domain::Point || attribute.domain == interchange::mesh::Domain::Mesh)) {
        corners.onPoints->emplace_back(name);
    }
    corners.polygons->corners.push_back({ .name = std::string(name), .domain = v3d::brep::Domain::Corner, .type = type, .values = std::move(*values) });
}

/**
 **/
void Importer::addChannel(const interchange::Channel& channel, std::size_t item) {
    const glm::quat back = glm::inverse(parentCorrection(scene_.nodes[channel.node]));
    const glm::quat correction = corrections_[channel.node];
    const scene::item::Item::Order order = import_.items[item]->order();
    const v3d::type::Transform rest = restOf(*import_.items[item]);
    const std::size_t count = std::min(channel.times.size(), channel.values.size());
    // the tangents of a rotation are a quaternion's, and not an angle's
    const bool cubic = channel.interpolation == interchange::Channel::Interpolation::CubicSpline && channel.path != interchange::Channel::Path::Rotation &&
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
            const glm::quat rotation = glm::inverse(rest.rotation) * back * glm::quat(raw.w, raw.x, raw.y, raw.z) * correction;
            value = eulerNear(glm::normalize(rotation), near, order);
            near = value;
        } else if (channel.path == interchange::Channel::Path::Translation) {
            value = (back * value) - rest.position;
            if (cubic) {
                in = back * glm::vec3(channel.inTangents[index]);
                out = back * glm::vec3(channel.outTangents[index]);
            }
        } else {
            value /= rest.scale;
            if (cubic) {
                in = glm::vec3(channel.inTangents[index]) / rest.scale;
                out = glm::vec3(channel.outTangents[index]) / rest.scale;
            }
        }
        for (std::size_t axis = 0; axis < 3; axis++) {
            const auto at = static_cast<glm::length_t>(axis);
            v3d::animation::Curve::Key read;
            read.frame = frame;
            read.value = value[at];
            read.in = in[at];
            read.out = out[at];
            keys[axis].push_back(keyOf(channel.interpolation, read, cubic, rate_));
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
std::vector<Importer::Driven> Importer::drivenBy(interchange::Channel::Path path) {
    using Path = interchange::Channel::Path;
    switch (path) {
        case Path::Yfov:
            return { { .path = "lens.fov", .weights = glm::vec4(0.0F), .angle = true } };
        case Path::Magnification:
            return { { .path = "lens.extent", .weights = glm::vec4(0, 1, 0, 0), .angle = false } };
        case Path::Clipping:
            return { { .path = "lens.near", .weights = glm::vec4(1, 0, 0, 0), .angle = false },
                { .path = "lens.far", .weights = glm::vec4(0, 1, 0, 0), .angle = false } };
        case Path::Colour:
            return { { .path = "emission.red", .weights = glm::vec4(1, 0, 0, 0), .angle = false },
                { .path = "emission.green", .weights = glm::vec4(0, 1, 0, 0), .angle = false },
                { .path = "emission.blue", .weights = glm::vec4(0, 0, 1, 0), .angle = false } };
        case Path::Intensity:
            return { { .path = "emission.intensity", .weights = glm::vec4(1, 0, 0, 0), .angle = false } };
        case Path::Cone:
            // the editor's soft edge is the width between the outer cone and the inner one
            return { { .path = "emission.cone", .weights = glm::vec4(1, 0, 0, 0), .angle = false },
                { .path = "emission.delta", .weights = glm::vec4(1, -1, 0, 0), .angle = false } };
        case Path::Translation:
        case Path::Rotation:
        case Path::Scale:
            break;
    }
    return {};
}

/**
 **/
glm::vec4 Importer::gradient(const Driven& driven, const glm::vec4& read, float aspect) {
    if (!driven.angle) {
        return driven.weights;
    }
    float change = 1.0F;
    if (aspect > 0.0F && aspect < 1.0F) {
        // the derivative of 2 atan(a tan(y / 2)) in y
        const float half = std::tan(read.x / 2.0F);
        change = aspect * (1.0F + (half * half)) / (1.0F + (aspect * aspect * half * half));
    }
    return { glm::degrees(change), 0.0F, 0.0F, 0.0F };
}

/**
 **/
std::vector<std::vector<v3d::animation::Curve::Key>> Importer::propertyKeys(const interchange::Channel& channel,
    const std::vector<Driven>& driven, float aspect) const {
    const std::size_t count = std::min(channel.times.size(), channel.values.size());
    const bool cubic = channel.interpolation == interchange::Channel::Interpolation::CubicSpline &&
        channel.inTangents.size() >= count && channel.outTangents.size() >= count;
    std::vector<std::vector<v3d::animation::Curve::Key>> keys(driven.size());
    for (std::size_t index = 0; index < count && !driven.empty(); index++) {
        const float frame = channel.times[index] * rate_;
        if (!std::isfinite(frame) || (!keys[0].empty() && frame - keys[0].back().frame < v3d::animation::Curve::SAME_FRAME)) {
            continue;
        }
        const glm::vec4& raw = channel.values[index];
        for (std::size_t each = 0; each < driven.size(); each++) {
            v3d::animation::Curve::Key read;
            read.frame = frame;
            read.value = driven[each].angle ? glm::degrees(item::acrossShorter(raw.x, aspect)) : glm::dot(driven[each].weights, raw);
            if (cubic) {
                const glm::vec4 slope = gradient(driven[each], raw, aspect);
                read.in = glm::dot(slope, channel.inTangents[index]);
                read.out = glm::dot(slope, channel.outTangents[index]);
            }
            keys[each].push_back(keyOf(channel.interpolation, read, cubic, rate_));
        }
    }
    return keys;
}

/**
 **/
void Importer::addPropertyChannel(const interchange::Channel& channel) {
    using Path = interchange::Channel::Path;
    const interchange::Node& node = scene_.nodes[channel.node];
    const bool lens = channel.path == Path::Yfov || channel.path == Path::Magnification || channel.path == Path::Clipping;
    const std::optional<std::size_t> item = lens ? cameraOf_[channel.node] : lightOf_[channel.node];
    if (!item) {
        import_.notes.push_back("the keys of node " + node.name + " on a " + (lens ? "camera" : "light") + " it does not have are left out");
        return;
    }
    const float aspect = node.camera && *node.camera < scene_.cameras.size() ? scene_.cameras[*node.camera].aspect : 0.0F;
    const std::vector<Driven> driven = drivenBy(channel.path);
    const std::vector<std::vector<v3d::animation::Curve::Key>> keys = propertyKeys(channel, driven, aspect);
    for (std::size_t each = 0; each < driven.size(); each++) {
        if (keys[each].empty()) {
            continue;
        }
        if (const std::expected<void, v3d::type::Failure> valid = v3d::animation::Curve::validate(keys[each]); !valid) {
            import_.notes.push_back("the keys of node " + node.name + " are left out, because " + valid.error().reason);
            return;
        }
        import_.curves[*item][driven[each].path] = v3d::animation::Curve(keys[each]);
    }
}

};  // namespace v3d::editor::scene::exchange
