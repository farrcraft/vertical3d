/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Reader.h"

#include <api/interchange/Camera.h>
#include <api/interchange/Channel.h>
#include <api/interchange/Imported.h>
#include <api/interchange/Light.h>
#include <api/interchange/Mesh.h>
#include <api/interchange/mesh/Attribute.h>
#include <api/interchange/mesh/Slot.h>
#include <api/interchange/mesh/Target.h>
#include <api/interchange/Node.h>
#include <api/interchange/Placement.h>
#include <api/interchange/Scene.h>
#include <api/interchange/WeightKeys.h>
#include <api/type/Failure.h>
#include <api/type/Transform.h>

#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <iterator>
#include <numeric>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

// cgltf.h is a C header, and cpplint sorts it with the C system headers rather than with
// the third party ones.
#include <boost/filesystem/path.hpp>
#include <boost/json.hpp>
#include <cgltf.h>  // NOLINT(build/include_order)
#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include "Figures.h"
#include "Marks.h"
#include "Materials.h"
#include "SkinReader.h"

namespace v3d::interchange::gltf::internal {

Reader::Reader(const cgltf_data& data, const std::string& path) :
    data_(data),
    path_(path),
    figures_(data),
    materials_(data, boost::filesystem::path(path).parent_path()),
    skins_(data) {
}

interchange::Read Reader::read(const boost::filesystem::path& materialx) {
    if (const std::expected<void, v3d::type::Failure> figures = figures_.read(path_, roots()); !figures) {
        return std::unexpected(figures.error());
    }
    // a slot is named after its material, so the materials are read before the meshes
    materials_.read(materialx, figures_.materials());
    figures_.name(&materials_);
    scene_.materials = std::move(materials_.materials());
    scene_.images = std::move(materials_.images());
    notes_ = materials_.notes();
    for (const cgltf_node* root : roots()) {
        addTree(*root);
    }
    for (cgltf_size index = 0; index < data_.animations_count; index++) {
        addAnimation(data_.animations[index]);
    }
    joinPointers();
    skins_.finish(nodes_, &scene_, &notes_);
    figures_.finish(nodes_, &scene_, &notes_);
    Imported imported;
    imported.scene = std::move(scene_);
    imported.notes = std::move(notes_);
    return imported;
}

std::vector<const cgltf_node*> Reader::roots() const {
    std::vector<const cgltf_node*> found;
    const cgltf_scene* scene = data_.scene;
    if (scene == nullptr && data_.scenes_count > 0) {
        scene = &data_.scenes[0];
    }
    if (scene != nullptr) {
        found.assign(scene->nodes, scene->nodes + scene->nodes_count);
        return found;
    }
    for (cgltf_size index = 0; index < data_.nodes_count; index++) {
        if (data_.nodes[index].parent == nullptr) {
            found.push_back(&data_.nodes[index]);
        }
    }
    return found;
}

void Reader::addTree(const cgltf_node& root) {
    std::vector<std::pair<const cgltf_node*, std::optional<std::size_t>>> pending{ { &root, std::nullopt } };
    while (!pending.empty()) {
        const auto [node, parent] = pending.back();
        pending.pop_back();
        if (nodes_.contains(node) || figures_.absent(*node)) {
            continue;
        }
        const std::optional<std::size_t> index = fold(*node) ? parent : addNode(*node, parent);
        // pushed last to first, so that children are added in the file's order
        for (cgltf_size child = node->children_count; child > 0; child--) {
            pending.emplace_back(node->children[child - 1], index);
        }
    }
}

bool Reader::visibleOf(const cgltf_node& source) {
    // cgltf keeps an extension it has no struct for as JSON text
    for (cgltf_size index = 0; index < source.extensions_count; index++) {
        const cgltf_extension& extension = source.extensions[index];
        if (extension.name == nullptr || extension.data == nullptr || std::string_view(extension.name) != "KHR_node_visibility") {
            continue;
        }
        boost::system::error_code error;
        const boost::json::value parsed = boost::json::parse(extension.data, error);
        if (error || !parsed.is_object()) {
            return true;
        }
        const boost::json::value* visible = parsed.as_object().if_contains("visible");
        return visible == nullptr || !visible->is_bool() || visible->as_bool();
    }
    return true;
}

bool Reader::fold(const cgltf_node& source) {
    if (!madeByWriter(data_)) {
        return false;
    }
    if (marked(source.extras, GENERATED)) {
        return true;
    }
    const std::optional<std::size_t> owner = markedIndex(source.extras, HOLDS);
    if (!owner || *owner >= data_.nodes_count || !nodes_.contains(&data_.nodes[*owner])) {
        return false;
    }
    const std::size_t index = nodes_.at(&data_.nodes[*owner]);
    nodes_.emplace(&source, index);
    hold(source, index, &scene_.nodes[index]);
    return true;
}

void Reader::hold(const cgltf_node& source, std::size_t index, Node* node) {
    if (source.mesh == nullptr || figures_.attached(source)) {
        return;
    }
    node->mesh = mesh(*source.mesh);
    node->weights = weightsOf(source);
    if (source.skin != nullptr) {
        skins_.wear(index, *source.skin);
    }
}

std::size_t Reader::addNode(const cgltf_node& source, std::optional<std::size_t> parent) {
    Node node;
    node.name = nameOf(source.name);
    node.parent = parent;
    node.placement = placementOf(source);
    const std::size_t index = scene_.nodes.size();
    hold(source, index, &node);
    if (source.camera != nullptr) {
        node.camera = camera(*source.camera);
    }
    if (source.light != nullptr) {
        node.light = light(*source.light);
    }
    if (!visibleOf(source)) {
        node.visible = false;
        node.renders = false;
    }
    nodes_.emplace(&source, index);
    scene_.nodes.push_back(std::move(node));
    return index;
}

std::size_t Reader::mesh(const cgltf_mesh& source) {
    const auto found = meshes_.find(&source);
    if (found != meshes_.end()) {
        return found->second;
    }
    Mesh mesh;
    mesh.name = nameOf(source.name);
    mesh.triangulated = true;
    Tally tally;
    tally.derived = madeByWriter(data_);
    // a file that cgltf validated gives every primitive the same targets, and all or none a name
    for (cgltf_size index = 0; source.primitives_count > 0 && index < source.primitives[0].targets_count; index++) {
        mesh::addTarget(&mesh.targets, { .name = index < source.target_names_count ? nameOf(source.target_names[index]) : std::string() });
    }
    for (cgltf_size index = 0; index < source.primitives_count; index++) {
        addPrimitive(source.primitives[index], &mesh, &tally);
    }
    const auto uneven = [&tally](const auto& attribute) { return tally.uneven.contains(attribute.name); };
    if (mesh.normals && uneven(*mesh.normals)) {
        mesh.normals.reset();
    }
    for (std::size_t index = 0; index < mesh.targets.size(); index++) {
        if (!mesh.normals || !tally.bent.contains(index)) {
            mesh.targets[index].normals.clear();
        }
    }
    std::erase_if(mesh.uvs, uneven);
    std::erase_if(mesh.colors, uneven);
    std::erase_if(mesh.others, [&uneven](const mesh::AnyAttribute& other) { return std::visit(uneven, other); });
    // the file's name for an attribute of its own starts with an underscore, which the scene's
    // does not
    for (mesh::AnyAttribute& other : mesh.others) {
        std::visit([](auto& attribute) { attribute.name.erase(0, 1); }, other);
    }
    for (const std::string& name : tally.uneven) {
        notes_.push_back("mesh " + mesh.name + " gives " + name + " to some of its points and not others, and it is left out");
    }
    for (const std::string& what : tally.unread) {
        notes_.push_back("mesh " + mesh.name + " has " + what + ", which is left out");
    }
    if (tally.tinted) {
        notes_.push_back("mesh " + mesh.name + "'s COLOR_0 multiplies its material's base colour in glTF, and is read as an attribute alone");
    }
    if (!mesh.targets.empty()) {
        notes_.push_back("mesh " + mesh.name + " has morph targets, and its points are read at rest");
    }
    const std::size_t index = scene_.meshes.size();
    meshes_.emplace(&source, index);
    scene_.meshes.push_back(std::move(mesh));
    return index;
}

void Reader::addSlots(const cgltf_primitive& primitive, Tally* tally, Mesh* mesh) const {
    std::int32_t slot = Mesh::NO_SLOT;
    const std::optional<std::size_t> material = primitive.material != nullptr ? materials_.placeOf(*primitive.material) : std::nullopt;
    if (material) {
        const auto [found, made] = tally->slots.try_emplace(*material, Mesh::NO_SLOT);
        if (made) {
            found->second = static_cast<std::int32_t>(mesh::addSlot(&mesh->slots, scene_.materials[*material].name, material));
        }
        slot = found->second;
    }
    if (!mesh->slots.empty()) {
        // the faces of the primitives before the first that names a material are in none
        mesh->faceSlots.resize(tally->faces, Mesh::NO_SLOT);
        mesh->faceSlots.resize(mesh->counts.size(), slot);
    }
    tally->faces = mesh->counts.size();
}

void Reader::addPrimitive(const cgltf_primitive& primitive, Mesh* mesh, Tally* tally) {
    if (primitive.type != cgltf_primitive_type_triangles && primitive.type != cgltf_primitive_type_triangle_strip &&
        primitive.type != cgltf_primitive_type_triangle_fan) {
        notes_.push_back("mesh " + mesh->name + " has a primitive of points or lines, which is left out");
        return;
    }
    const cgltf_accessor* positions = positionsOf(primitive);
    if (positions == nullptr) {
        notes_.push_back("mesh " + mesh->name + " has a primitive with no positions, which is left out");
        return;
    }
    if (primitive.mappings_count > 0) {
        tally->unread.insert("material variants");
    }
    if (primitive.material != nullptr && materials_.placeOf(*primitive.material) && !materials_.tinted(*primitive.material) &&
        cgltf_find_accessor(&primitive, cgltf_attribute_type_color, 0) != nullptr) {
        tally->tinted = true;
    }
    const auto base = static_cast<std::uint32_t>(mesh->points.size());
    for (cgltf_size index = 0; index < primitive.attributes_count; index++) {
        addAttribute(primitive.attributes[index], positions->count, base, mesh, tally);
    }
    for (cgltf_size index = 0; index < positions->count; index++) {
        glm::vec3 point(0.0F);
        cgltf_accessor_read_float(positions, index, glm::value_ptr(point), 3);
        mesh->points.push_back(point);
    }
    for (const std::uint32_t corner : triangleIndices(primitive, positions->count)) {
        mesh->indices.push_back(base + corner);
    }
    mesh->counts.resize(mesh->indices.size() / 3, 3);
    SkinReader::addInfluences(primitive, positions->count, mesh);
    addTargets(primitive, positions->count, mesh, tally);
    addSlots(primitive, tally, mesh);
    // an attribute this primitive did not have is now short of the mesh's points
    const auto checkSize = [mesh, tally](const auto& attribute) {
        if (attribute.values.size() != mesh->points.size()) {
            tally->uneven.insert(attribute.name);
        }
    };
    if (mesh->normals) {
        checkSize(*mesh->normals);
    }
    std::ranges::for_each(mesh->uvs, checkSize);
    std::ranges::for_each(mesh->colors, checkSize);
    for (const mesh::AnyAttribute& other : mesh->others) {
        std::visit(checkSize, other);
    }
}

void Reader::addTargets(const cgltf_primitive& primitive, cgltf_size count, Mesh* mesh, Tally* tally) {
    for (std::size_t index = 0; index < mesh->targets.size(); index++) {
        const cgltf_morph_target& source = primitive.targets[index];
        const cgltf_accessor* points = nullptr;
        const cgltf_accessor* normals = nullptr;
        for (cgltf_size each = 0; each < source.attributes_count; each++) {
            const cgltf_attribute& attribute = source.attributes[each];
            if (attribute.type == cgltf_attribute_type_position) {
                points = attribute.data;
            } else if (attribute.type == cgltf_attribute_type_normal) {
                normals = attribute.data;
                tally->bent.insert(index);
            } else if (attribute.type != cgltf_attribute_type_tangent) {
                // the mesh's own tangents have a note, and a target's go with them
                tally->unread.insert("morph targets of its " + nameOf(attribute.name));
            }
        }
        appendOffsets(points, count, &mesh->targets[index].points);
        appendOffsets(normals, count, &mesh->targets[index].normals);
    }
}

void Reader::appendOffsets(const cgltf_accessor* accessor, cgltf_size count, std::vector<glm::vec3>* offsets) {
    const std::size_t base = offsets->size();
    offsets->resize(base + count, glm::vec3(0.0F));
    if (accessor != nullptr && accessor->type == cgltf_type_vec3 && accessor->count == count && count > 0) {
        // reads a sparse accessor in one pass, where reading each element searches it every time
        cgltf_accessor_unpack_floats(accessor, glm::value_ptr((*offsets)[base]), count * 3);
    }
}

std::vector<float> Reader::weightsOf(const cgltf_node& source) {
    if (source.weights_count > 0) {
        return { source.weights, source.weights + source.weights_count };
    }
    return { source.mesh->weights, source.mesh->weights + source.mesh->weights_count };
}

void Reader::addAttribute(const cgltf_attribute& source, cgltf_size count, std::size_t base, Mesh* mesh, Tally* tally) {
    const std::string name = nameOf(source.name);
    if (source.data == nullptr) {
        tally->uneven.insert(name);
        return;
    }
    switch (source.type) {
    case cgltf_attribute_type_normal: {
        if (!mesh->normals) {
            if (base > 0) {
                tally->uneven.insert(name);
                return;
            }
            mesh->normals = mesh::Attribute<glm::vec3>{ .name = name, .domain = mesh::Domain::Point, .values = {} };
        }
        const bool added = append(*source.data, count, base, &*mesh->normals, [](const cgltf_accessor& accessor, cgltf_size index) {
            glm::vec3 normal(0.0F);
            cgltf_accessor_read_float(&accessor, index, glm::value_ptr(normal), 3);
            return normal;
        });
        if (!added) {
            tally->uneven.insert(name);
        }
        return;
    }
    case cgltf_attribute_type_texcoord:
        addToSet(source, count, base, &mesh->uvs, tally, [](const cgltf_accessor& accessor, cgltf_size index) {
            glm::vec2 uv(0.0F);
            cgltf_accessor_read_float(&accessor, index, glm::value_ptr(uv), 2);
            // glTF's v runs down from the top left
            return glm::vec2(uv.x, 1.0F - uv.y);
        });
        return;
    case cgltf_attribute_type_color:
        addToSet(source, count, base, &mesh->colors, tally, [](const cgltf_accessor& accessor, cgltf_size index) {
            glm::vec4 colour(0.0F, 0.0F, 0.0F, 1.0F);
            cgltf_accessor_read_float(&accessor, index, glm::value_ptr(colour), std::min<cgltf_size>(cgltf_num_components(accessor.type), 4));
            return colour;
        });
        return;
    case cgltf_attribute_type_custom:
        if (name.starts_with('_') && name.size() > 1) {
            addOther(source, count, base, mesh, tally);
        } else {
            tally->unread.insert(name);
        }
        return;
    case cgltf_attribute_type_tangent:
        // the writer's own tangents follow from the UVs, so nothing is lost with them
        if (!tally->derived) {
            tally->unread.insert(name);
        }
        return;
    default:
        // a position is the primitive's points, and joints and weights are read with
        // them
        return;
    }
}

template <typename T, typename Convert>
void Reader::addToSet(const cgltf_attribute& source, cgltf_size count, std::size_t base, std::vector<mesh::Attribute<T>>* sets,
    Tally* tally, Convert convert) {
    const std::string name = nameOf(source.name);
    auto set = std::ranges::find(*sets, name, &mesh::Attribute<T>::name);
    if (set == sets->end()) {
        if (base > 0) {
            tally->uneven.insert(name);
            return;
        }
        set = sets->insert(sets->end(), mesh::Attribute<T>{ .name = name, .domain = mesh::Domain::Point, .values = {} });
    }
    if (!append(*source.data, count, base, &*set, convert)) {
        tally->uneven.insert(name);
    }
}

void Reader::addOther(const cgltf_attribute& source, cgltf_size count, std::size_t base, Mesh* mesh, Tally* tally) {
    const std::string name = nameOf(source.name);
    const cgltf_type type = source.data->type;
    if (type != cgltf_type_scalar && type != cgltf_type_vec2 && type != cgltf_type_vec3 && type != cgltf_type_vec4) {
        tally->unread.insert(name);
        return;
    }
    auto found = std::ranges::find_if(mesh->others,
        [&name](const mesh::AnyAttribute& other) { return std::visit([](const auto& attribute) { return attribute.name; }, other) == name; });
    if (found == mesh->others.end()) {
        if (base > 0) {
            tally->uneven.insert(name);
            return;
        }
        if (type == cgltf_type_scalar) {
            mesh->others.emplace_back(mesh::Attribute<float>{ .name = name, .domain = mesh::Domain::Point, .values = {} });
        } else if (type == cgltf_type_vec2) {
            mesh->others.emplace_back(mesh::Attribute<glm::vec2>{ .name = name, .domain = mesh::Domain::Point, .values = {} });
        } else if (type == cgltf_type_vec3) {
            mesh->others.emplace_back(mesh::Attribute<glm::vec3>{ .name = name, .domain = mesh::Domain::Point, .values = {} });
        } else {
            mesh->others.emplace_back(mesh::Attribute<glm::vec4>{ .name = name, .domain = mesh::Domain::Point, .values = {} });
        }
        found = std::prev(mesh->others.end());
    }
    mesh::AnyAttribute& other = *found;
    const bool added = std::visit(
        [&source, count, base](auto& attribute) {
            using Value = std::decay_t<decltype(attribute.values)>::value_type;
            if constexpr (std::is_same_v<Value, float> || std::is_same_v<Value, glm::vec2> || std::is_same_v<Value, glm::vec3> ||
                std::is_same_v<Value, glm::vec4>) {
                if (cgltf_num_components(source.data->type) != widthOf<Value>()) {
                    return false;
                }
                return append(*source.data, count, base, &attribute, [](const cgltf_accessor& accessor, cgltf_size index) {
                    Value value{};
                    cgltf_accessor_read_float(&accessor, index, reinterpret_cast<float*>(&value), widthOf<Value>());
                    return value;
                });
            } else {
                return false;
            }
        },
        other);
    if (!added) {
        tally->uneven.insert(name);
    }
}

template <typename T, typename Convert>
bool Reader::append(const cgltf_accessor& accessor, cgltf_size count, std::size_t base, mesh::Attribute<T>* attribute, Convert convert) {
    if (attribute->values.size() != base || accessor.count != count) {
        return false;
    }
    for (cgltf_size index = 0; index < count; index++) {
        attribute->values.push_back(convert(accessor, index));
    }
    return true;
}

std::size_t Reader::camera(const cgltf_camera& source) {
    const auto found = cameras_.find(&source);
    if (found != cameras_.end()) {
        return found->second;
    }
    Camera camera;
    camera.name = nameOf(source.name);
    if (source.type == cgltf_camera_type_orthographic) {
        const cgltf_camera_orthographic& lens = source.data.orthographic;
        camera.projection = Camera::Projection::Orthographic;
        camera.magnification = glm::vec2(lens.xmag, lens.ymag);
        camera.clipping = glm::vec2(lens.znear, lens.zfar);
    } else {
        const cgltf_camera_perspective& lens = source.data.perspective;
        camera.yfov = lens.yfov;
        camera.aspect = lens.has_aspect_ratio != 0 ? lens.aspect_ratio : 0.0F;
        camera.clipping = glm::vec2(lens.znear, lens.has_zfar != 0 ? lens.zfar : 0.0F);
    }
    const std::size_t index = scene_.cameras.size();
    cameras_.emplace(&source, index);
    scene_.cameras.push_back(std::move(camera));
    return index;
}

std::size_t Reader::light(const cgltf_light& source) {
    const auto found = lights_.find(&source);
    if (found != lights_.end()) {
        return found->second;
    }
    Light light;
    light.name = nameOf(source.name);
    light.colour = glm::make_vec3(source.color);
    light.intensity = source.intensity / LUMENS_PER_WATT;
    if (source.type == cgltf_light_type_directional) {
        light.type = Light::Type::Distant;
    } else if (source.type == cgltf_light_type_spot) {
        light.type = Light::Type::Spot;
        light.outerCone = source.spot_outer_cone_angle;
        light.innerCone = source.spot_inner_cone_angle;
    }
    const std::size_t index = scene_.lights.size();
    lights_.emplace(&source, index);
    scene_.lights.push_back(std::move(light));
    return index;
}

void Reader::addAnimation(const cgltf_animation& animation) {
    for (cgltf_size index = 0; index < animation.channels_count; index++) {
        const cgltf_animation_channel& channel = animation.channels[index];
        if (channel.sampler == nullptr || figures_.keys(channel)) {
            continue;
        }
        if (channel.target_node == nullptr) {
            const std::optional<std::string> pointer = pointerOf(channel);
            if (pointer) {
                addPointer(channel, pointer.value());
            }
            continue;
        }
        const auto node = nodes_.find(channel.target_node);
        if (node == nodes_.end()) {
            continue;
        }
        Channel read;
        read.node = node->second;
        if (channel.target_path == cgltf_animation_path_type_translation) {
            read.path = Channel::Path::Translation;
        } else if (channel.target_path == cgltf_animation_path_type_rotation) {
            read.path = Channel::Path::Rotation;
        } else if (channel.target_path == cgltf_animation_path_type_scale) {
            read.path = Channel::Path::Scale;
        } else {
            addWeightKeys(*channel.sampler, read.node);
            continue;
        }
        if (!keyed_.insert({ read.node, read.path }).second) {
            notes_.push_back("node " + scene_.nodes[read.node].name +
                " has a part keyed by more than one channel, and only the first is read");
            continue;
        }
        readKeys(*channel.sampler, read.path == Channel::Path::Rotation ? 4 : 3, &read);
        scene_.channels.push_back(std::move(read));
    }
}

void Reader::addWeightKeys(const cgltf_animation_sampler& sampler, std::size_t node) {
    const std::string what = "node " + scene_.nodes[node].name;
    if (std::ranges::contains(scene_.weightKeys, node, &WeightKeys::node)) {
        notes_.push_back(what + " has morph weights keyed by more than one channel, and only the first is read");
        return;
    }
    WeightKeys keys;
    keys.node = node;
    keys.interpolation = interpolationOf(sampler);
    std::vector<float> outputs;
    if (sampler.input != nullptr && sampler.output != nullptr) {
        keys.times.resize(sampler.input->count);
        cgltf_accessor_unpack_floats(sampler.input, keys.times.data(), keys.times.size());
        outputs.resize(sampler.output->count);
        cgltf_accessor_unpack_floats(sampler.output, outputs.data(), outputs.size());
    }
    const std::size_t targets = scene_.nodes[node].mesh ? scene_.meshes[*scene_.nodes[node].mesh].targets.size() : 0;
    if (keys.interpolation == Channel::Interpolation::CubicSpline) {
        // each key is every weight's tangent in, then every weight, then every tangent out
        const std::array<std::vector<float>*, 3> parts{ &keys.inTangents, &keys.values, &keys.outTangents };
        for (std::size_t index = 0; targets > 0 && index < outputs.size(); index++) {
            parts[(index / targets) % parts.size()]->push_back(outputs[index]);
        }
    } else {
        keys.values = std::move(outputs);
    }
    if (!fits(keys, targets)) {
        notes_.push_back(what + " has keyed morph weights that do not match its mesh's targets, so they are left out");
        return;
    }
    notes_.push_back(what + " has keyed morph weights, and its mesh is read at rest");
    scene_.weightKeys.push_back(std::move(keys));
}

std::optional<std::size_t> Reader::weighedBy(std::string_view pointer) const {
    constexpr std::string_view NODES = "/nodes/";
    constexpr std::string_view WEIGHTS = "/weights";
    if (!pointer.starts_with(NODES) || !pointer.ends_with(WEIGHTS) || pointer.size() < NODES.size() + WEIGHTS.size()) {
        return std::nullopt;
    }
    const std::optional<std::size_t> index = indexOf(pointer.substr(NODES.size(), pointer.size() - NODES.size() - WEIGHTS.size()));
    if (!index || index.value() >= data_.nodes_count || !nodes_.contains(&data_.nodes[index.value()])) {
        return std::nullopt;
    }
    return nodes_.at(&data_.nodes[index.value()]);
}

std::optional<std::string> Reader::pointerOf(const cgltf_animation_channel& channel) {
    // cgltf keeps an extension it has no struct for as JSON text
    for (cgltf_size extension = 0; extension < channel.extensions_count; extension++) {
        const cgltf_extension& found = channel.extensions[extension];
        if (found.name == nullptr || found.data == nullptr || std::string_view(found.name) != "KHR_animation_pointer") {
            continue;
        }
        boost::system::error_code error;
        const boost::json::value parsed = boost::json::parse(found.data, error);
        const boost::json::value* pointer = !error && parsed.is_object() ? parsed.as_object().if_contains("pointer") : nullptr;
        if (pointer != nullptr && pointer->is_string()) {
            return std::string(pointer->as_string());
        }
    }
    return std::nullopt;
}

std::optional<std::size_t> Reader::indexOf(std::string_view text) {
    std::size_t index = 0;
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), index);
    if (error != std::errc() || end != text.data() + text.size()) {
        return std::nullopt;
    }
    return index;
}

std::optional<Reader::Target> Reader::targetOf(std::string_view pointer) const {
    if (!pointer.starts_with('/')) {
        return std::nullopt;
    }
    std::vector<std::string_view> parts;
    for (std::size_t start = 1; start <= pointer.size();) {
        const std::size_t end = std::min(pointer.find('/', start), pointer.size());
        parts.push_back(pointer.substr(start, end - start));
        start = end + 1;
    }
    const std::span<const std::string_view> all(parts);
    if (parts.size() >= 2 && parts[0] == "nodes") {
        return nodeTarget(all.subspan(1));
    }
    if (parts.size() >= 2 && parts[0] == "cameras") {
        return cameraTarget(all.subspan(1));
    }
    if (parts.size() >= 3 && parts[0] == "extensions" && parts[1] == "KHR_lights_punctual" && parts[2] == "lights") {
        return lightTarget(all.subspan(3));
    }
    return std::nullopt;
}

std::optional<Reader::Target> Reader::nodeTarget(std::span<const std::string_view> parts) const {
    const std::optional<std::size_t> index = parts.size() == 2 ? indexOf(parts[0]) : std::nullopt;
    if (!index || index.value() >= data_.nodes_count || !nodes_.contains(&data_.nodes[index.value()])) {
        return std::nullopt;
    }
    Target target{ .nodes = { nodes_.at(&data_.nodes[index.value()]) }, .path = Channel::Path::Translation, .first = 0, .width = 3, .factor = 1.0F };
    if (parts[1] == "scale") {
        target.path = Channel::Path::Scale;
    } else if (parts[1] == "rotation") {
        target.path = Channel::Path::Rotation;
        target.width = 4;
    } else if (parts[1] != "translation") {
        return std::nullopt;
    }
    return target;
}

std::optional<Reader::Target> Reader::cameraTarget(std::span<const std::string_view> parts) const {
    const std::optional<std::size_t> index = parts.size() == 3 ? indexOf(parts[0]) : std::nullopt;
    if (!index || index.value() >= data_.cameras_count || !cameras_.contains(&data_.cameras[index.value()])) {
        return std::nullopt;
    }
    const cgltf_camera& source = data_.cameras[index.value()];
    const bool perspective = source.type != cgltf_camera_type_orthographic;
    if (parts[1] != (perspective ? "perspective" : "orthographic")) {
        return std::nullopt;
    }
    const std::string_view property = parts[2];
    Target target{ .nodes = {}, .path = Channel::Path::Clipping, .first = 0, .width = 1, .factor = 1.0F };
    if (perspective && property == "yfov") {
        target.path = Channel::Path::Yfov;
    } else if (!perspective && (property == "xmag" || property == "ymag")) {
        target.path = Channel::Path::Magnification;
        target.first = property == "xmag" ? 0 : 1;
    } else if (property == "znear" || property == "zfar") {
        target.first = property == "znear" ? 0 : 1;
    } else {
        return std::nullopt;
    }
    const std::size_t camera = cameras_.at(&source);
    for (std::size_t node = 0; node < scene_.nodes.size(); node++) {
        if (scene_.nodes[node].camera == camera) {
            target.nodes.push_back(node);
        }
    }
    return target;
}

std::optional<Reader::Target> Reader::lightTarget(std::span<const std::string_view> parts) const {
    const std::optional<std::size_t> index = parts.size() >= 2 ? indexOf(parts[0]) : std::nullopt;
    if (!index || index.value() >= data_.lights_count || !lights_.contains(&data_.lights[index.value()])) {
        return std::nullopt;
    }
    const cgltf_light& source = data_.lights[index.value()];
    const std::span<const std::string_view> property = parts.subspan(1);
    Target target{ .nodes = {}, .path = Channel::Path::Cone, .first = 0, .width = 1, .factor = 1.0F };
    if (property.size() == 1 && property[0] == "color") {
        target.path = Channel::Path::Colour;
        target.width = 3;
    } else if (property.size() == 1 && property[0] == "intensity") {
        target.path = Channel::Path::Intensity;
        target.factor = 1.0F / LUMENS_PER_WATT;
    } else if (source.type == cgltf_light_type_spot && property.size() == 2 && property[0] == "spot" &&
        (property[1] == "outerConeAngle" || property[1] == "innerConeAngle")) {
        target.first = property[1] == "outerConeAngle" ? 0 : 1;
    } else {
        return std::nullopt;
    }
    const std::size_t light = lights_.at(&source);
    for (std::size_t node = 0; node < scene_.nodes.size(); node++) {
        if (scene_.nodes[node].light == light) {
            target.nodes.push_back(node);
        }
    }
    return target;
}

void Reader::addPointer(const cgltf_animation_channel& channel, std::string_view pointer) {
    if (const std::optional<std::size_t> node = weighedBy(pointer)) {
        addWeightKeys(*channel.sampler, *node);
        return;
    }
    const std::optional<Target> target = targetOf(pointer);
    if (!target) {
        notes_.push_back("the keys of " + std::string(pointer) + " are left out, since the reader does not take them");
        return;
    }
    // cgltf checks the counts of a channel that names a node, and of no other
    const cgltf_animation_sampler& sampler = *channel.sampler;
    const cgltf_size each = sampler.interpolation == cgltf_interpolation_type_cubic_spline ? 3 : 1;
    if (sampler.input == nullptr || sampler.output == nullptr || cgltf_num_components(sampler.output->type) != target->width ||
        sampler.output->count != sampler.input->count * each) {
        notes_.push_back("the keys of " + std::string(pointer) + " do not each have a value, so they are left out");
        return;
    }
    Channel keys;
    keys.path = target->path;
    readKeys(sampler, target->width, &keys);
    for (auto* values : { &keys.values, &keys.inTangents, &keys.outTangents }) {
        for (glm::vec4& value : *values) {
            value *= target->factor;
        }
    }
    for (const std::size_t node : target->nodes) {
        const bool whole = target->path == Channel::Path::Translation || target->path == Channel::Path::Rotation ||
            target->path == Channel::Path::Scale;
        const bool again = whole ? !keyed_.insert({ node, target->path }).second :
            std::ranges::any_of(pointed_, [&](const Pointed& other) {
                return other.node == node && other.path == target->path && other.first == target->first;
            });
        if (again) {
            notes_.push_back("node " + scene_.nodes[node].name + " has a part keyed by more than one channel, and only the first is read");
            continue;
        }
        if (whole) {
            Channel read = keys;
            read.node = node;
            scene_.channels.push_back(std::move(read));
        } else {
            pointed_.push_back({ .node = node, .path = target->path, .first = target->first, .width = target->width, .keys = keys });
        }
    }
}

void Reader::joinPointers() {
    std::set<std::pair<std::size_t, Channel::Path>> joined;
    for (const Pointed& first : pointed_) {
        if (!joined.insert({ first.node, first.path }).second) {
            continue;
        }
        const std::size_t count = first.keys.times.size();
        const bool cubic = first.keys.interpolation == Channel::Interpolation::CubicSpline;
        Channel channel;
        channel.node = first.node;
        channel.path = first.path;
        channel.interpolation = first.keys.interpolation;
        channel.times = first.keys.times;
        // a number no pointer keys holds its value at rest
        channel.values.assign(count, restOf(first.node, first.path));
        if (cubic) {
            channel.inTangents.assign(count, glm::vec4(0.0F));
            channel.outTangents.assign(count, glm::vec4(0.0F));
        }
        for (const Pointed& part : pointed_) {
            if (part.node != first.node || part.path != first.path) {
                continue;
            }
            if (part.keys.times != first.keys.times || part.keys.interpolation != first.keys.interpolation) {
                notes_.push_back("node " + scene_.nodes[first.node].name +
                    " has a part whose numbers are keyed at different times, and only the first is read");
                continue;
            }
            place(part, &channel);
        }
        scene_.channels.push_back(std::move(channel));
    }
}

void Reader::place(const Pointed& part, Channel* channel) {
    const bool cubic = channel->interpolation == Channel::Interpolation::CubicSpline;
    for (std::size_t key = 0; key < channel->times.size(); key++) {
        for (std::size_t index = 0; index < part.width; index++) {
            const auto to = static_cast<glm::length_t>(part.first + index);
            const auto from = static_cast<glm::length_t>(index);
            channel->values[key][to] = part.keys.values[key][from];
            if (cubic) {
                channel->inTangents[key][to] = part.keys.inTangents[key][from];
                channel->outTangents[key][to] = part.keys.outTangents[key][from];
            }
        }
    }
}

glm::vec4 Reader::restOf(std::size_t node, Channel::Path path) const {
    const Node& at = scene_.nodes[node];
    if (at.camera) {
        const Camera& camera = scene_.cameras[*at.camera];
        if (path == Channel::Path::Magnification) {
            return glm::vec4(camera.magnification, 0.0F, 0.0F);
        }
        if (path == Channel::Path::Clipping) {
            return glm::vec4(camera.clipping, 0.0F, 0.0F);
        }
    }
    if (at.light && path == Channel::Path::Cone) {
        const Light& light = scene_.lights[*at.light];
        return glm::vec4(light.outerCone, light.innerCone, 0.0F, 0.0F);
    }
    return glm::vec4(0.0F);
}

Channel::Interpolation Reader::interpolationOf(const cgltf_animation_sampler& sampler) {
    if (sampler.interpolation == cgltf_interpolation_type_step) {
        return Channel::Interpolation::Step;
    }
    return sampler.interpolation == cgltf_interpolation_type_cubic_spline ? Channel::Interpolation::CubicSpline : Channel::Interpolation::Linear;
}

void Reader::readKeys(const cgltf_animation_sampler& sampler, cgltf_size width, Channel* channel) {
    channel->interpolation = interpolationOf(sampler);
    channel->times.resize(sampler.input->count);
    for (cgltf_size key = 0; key < sampler.input->count; key++) {
        cgltf_accessor_read_float(sampler.input, key, &channel->times[key], 1);
    }
    std::vector<glm::vec4> outputs(sampler.output->count, glm::vec4(0.0F));
    for (cgltf_size value = 0; value < outputs.size(); value++) {
        cgltf_accessor_read_float(sampler.output, value, glm::value_ptr(outputs[value]), width);
    }
    if (channel->interpolation != Channel::Interpolation::CubicSpline) {
        channel->values = std::move(outputs);
        return;
    }
    for (std::size_t key = 0; (key * 3) + 2 < outputs.size(); key++) {
        channel->inTangents.push_back(outputs[key * 3]);
        channel->values.push_back(outputs[(key * 3) + 1]);
        channel->outTangents.push_back(outputs[(key * 3) + 2]);
    }
}

std::string Reader::nameOf(const char* name) {
    return name != nullptr ? std::string(name) : std::string();
}

v3d::type::Transform Reader::placementOf(const cgltf_node& node) {
    if (node.has_matrix != 0) {
        return v3d::interchange::placementOf(glm::make_mat4(node.matrix));
    }
    v3d::type::Transform placement;
    if (node.has_translation != 0) {
        placement.position = glm::make_vec3(node.translation);
    }
    if (node.has_rotation != 0) {
        // glTF writes a quaternion x, y, z, w, and glm's constructor takes w first
        placement.rotation = glm::normalize(glm::quat(node.rotation[3], node.rotation[0], node.rotation[1], node.rotation[2]));
    }
    if (node.has_scale != 0) {
        placement.scale = glm::make_vec3(node.scale);
    }
    return placement;
}

std::vector<std::uint32_t> Reader::triangleIndices(const cgltf_primitive& primitive, cgltf_size count) {
    std::vector<std::uint32_t> order;
    if (primitive.indices != nullptr) {
        order.resize(primitive.indices->count);
        for (cgltf_size index = 0; index < order.size(); index++) {
            order[index] = static_cast<std::uint32_t>(cgltf_accessor_read_index(primitive.indices, index));
        }
    } else {
        order.resize(count);
        std::iota(order.begin(), order.end(), 0U);
    }
    if (primitive.type == cgltf_primitive_type_triangles) {
        order.resize(order.size() - (order.size() % 3));
        return order;
    }
    std::vector<std::uint32_t> triangles;
    const bool strip = primitive.type == cgltf_primitive_type_triangle_strip;
    for (std::size_t first = 0; first + 2 < order.size(); first++) {
        if (strip) {
            const bool swapped = (first % 2) == 1;
            triangles.insert(triangles.end(), { order[swapped ? first + 1 : first], order[swapped ? first : first + 1],
                order[first + 2] });
        } else {
            triangles.insert(triangles.end(), { order[first + 1], order[first + 2], order[0] });
        }
    }
    return triangles;
}

const cgltf_accessor* Reader::positionsOf(const cgltf_primitive& primitive) {
    for (cgltf_size index = 0; index < primitive.attributes_count; index++) {
        if (primitive.attributes[index].type == cgltf_attribute_type_position) {
            return primitive.attributes[index].data;
        }
    }
    return nullptr;
}

};  // namespace v3d::interchange::gltf::internal
