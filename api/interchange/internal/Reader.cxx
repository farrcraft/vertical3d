/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Reader.h"

#include <api/interchange/Attribute.h>
#include <api/interchange/Placement.h>
#include <api/interchange/Camera.h>
#include <api/interchange/Channel.h>
#include <api/interchange/Imported.h>
#include <api/interchange/Light.h>
#include <api/interchange/Mesh.h>
#include <api/interchange/Node.h>
#include <api/interchange/Scene.h>
#include <api/type/Transform.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <numeric>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// cgltf.h is a C header, and cpplint sorts it with the C system headers rather than with
// the third party ones.
#include <boost/json.hpp>
#include <cgltf.h>  // NOLINT(build/include_order)
#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::interchange::internal {

Reader::Reader(const cgltf_data& data) : data_(data) {
}

Imported Reader::read() {
    for (const cgltf_node* root : roots()) {
        addTree(*root);
    }
    for (cgltf_size index = 0; index < data_.animations_count; index++) {
        addAnimation(data_.animations[index]);
    }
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
        if (nodes_.contains(node)) {
            continue;
        }
        const std::size_t index = addNode(*node, parent);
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

std::size_t Reader::addNode(const cgltf_node& source, std::optional<std::size_t> parent) {
    Node node;
    node.name = nameOf(source.name);
    node.parent = parent;
    node.placement = placementOf(source);
    if (source.mesh != nullptr) {
        node.mesh = mesh(*source.mesh);
    }
    if (source.camera != nullptr) {
        node.camera = camera(*source.camera);
    }
    if (source.light != nullptr) {
        node.light = light(*source.light);
    }
    if (source.skin != nullptr) {
        notes_.push_back("node " + node.name + " is skinned, and its mesh is read at rest");
    }
    if (!visibleOf(source)) {
        node.visible = false;
        node.renders = false;
    }
    const std::size_t index = scene_.nodes.size();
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
    Dropped dropped;
    for (cgltf_size index = 0; index < source.primitives_count; index++) {
        addPrimitive(source.primitives[index], &mesh, &dropped);
    }
    const auto uneven = [&dropped](const auto& attribute) { return dropped.uneven.contains(attribute.name); };
    if (mesh.normals && uneven(*mesh.normals)) {
        mesh.normals.reset();
    }
    std::erase_if(mesh.uvs, uneven);
    std::erase_if(mesh.colors, uneven);
    for (const std::string& name : dropped.uneven) {
        notes_.push_back("mesh " + mesh.name + " gives " + name + " to some of its points and not others, and it is left out");
    }
    for (const std::string& what : dropped.unread) {
        notes_.push_back("mesh " + mesh.name + " has " + what + ", which is left out");
    }
    const std::size_t index = scene_.meshes.size();
    meshes_.emplace(&source, index);
    scene_.meshes.push_back(std::move(mesh));
    return index;
}

void Reader::addPrimitive(const cgltf_primitive& primitive, Mesh* mesh, Dropped* dropped) {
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
    if (primitive.targets_count > 0) {
        notes_.push_back("mesh " + mesh->name + " has morph targets, which are left out");
    }
    if (primitive.material != nullptr) {
        dropped->unread.insert("a material");
    }
    const auto base = static_cast<std::uint32_t>(mesh->points.size());
    for (cgltf_size index = 0; index < primitive.attributes_count; index++) {
        addAttribute(primitive.attributes[index], positions->count, base, mesh, dropped);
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
    // an attribute this primitive did not have is now short of the mesh's points
    const auto checkSize = [mesh, dropped](const auto& attribute) {
        if (attribute.values.size() != mesh->points.size()) {
            dropped->uneven.insert(attribute.name);
        }
    };
    if (mesh->normals) {
        checkSize(*mesh->normals);
    }
    std::ranges::for_each(mesh->uvs, checkSize);
    std::ranges::for_each(mesh->colors, checkSize);
}

void Reader::addAttribute(const cgltf_attribute& source, cgltf_size count, std::size_t base, Mesh* mesh, Dropped* dropped) {
    const std::string name = nameOf(source.name);
    if (source.data == nullptr) {
        dropped->uneven.insert(name);
        return;
    }
    switch (source.type) {
    case cgltf_attribute_type_normal: {
        if (!mesh->normals) {
            if (base > 0) {
                dropped->uneven.insert(name);
                return;
            }
            mesh->normals = Attribute<glm::vec3>{ .name = name, .domain = Domain::Point, .values = {} };
        }
        const bool added = append(*source.data, count, base, &*mesh->normals, [](const cgltf_accessor& accessor, cgltf_size index) {
            glm::vec3 normal(0.0F);
            cgltf_accessor_read_float(&accessor, index, glm::value_ptr(normal), 3);
            return normal;
        });
        if (!added) {
            dropped->uneven.insert(name);
        }
        return;
    }
    case cgltf_attribute_type_texcoord:
        addToSet(source, count, base, &mesh->uvs, dropped, [](const cgltf_accessor& accessor, cgltf_size index) {
            glm::vec2 uv(0.0F);
            cgltf_accessor_read_float(&accessor, index, glm::value_ptr(uv), 2);
            // glTF's v runs down from the top left
            return glm::vec2(uv.x, 1.0F - uv.y);
        });
        return;
    case cgltf_attribute_type_color:
        addToSet(source, count, base, &mesh->colors, dropped, [](const cgltf_accessor& accessor, cgltf_size index) {
            glm::vec4 colour(0.0F, 0.0F, 0.0F, 1.0F);
            cgltf_accessor_read_float(&accessor, index, glm::value_ptr(colour), std::min<cgltf_size>(cgltf_num_components(accessor.type), 4));
            return colour;
        });
        return;
    case cgltf_attribute_type_tangent:
    case cgltf_attribute_type_custom:
        dropped->unread.insert(name);
        return;
    default:
        // a position is the primitive's points, and joints and weights are its skin, which is
        // noted on its node
        return;
    }
}

template <typename T, typename Convert>
void Reader::addToSet(const cgltf_attribute& source, cgltf_size count, std::size_t base, std::vector<Attribute<T>>* sets,
    Dropped* dropped, Convert convert) {
    const std::string name = nameOf(source.name);
    auto set = std::ranges::find(*sets, name, &Attribute<T>::name);
    if (set == sets->end()) {
        if (base > 0) {
            dropped->uneven.insert(name);
            return;
        }
        set = sets->insert(sets->end(), Attribute<T>{ .name = name, .domain = Domain::Point, .values = {} });
    }
    if (!append(*source.data, count, base, &*set, convert)) {
        dropped->uneven.insert(name);
    }
}

template <typename T, typename Convert>
bool Reader::append(const cgltf_accessor& accessor, cgltf_size count, std::size_t base, Attribute<T>* attribute, Convert convert) {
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
        const auto node = nodes_.find(channel.target_node);
        if (node == nodes_.end() || channel.sampler == nullptr) {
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
            notes_.push_back("node " + scene_.nodes[read.node].name + " has keyed morph weights, which are left out");
            continue;
        }
        if (!keyed_.insert({ read.node, read.path }).second) {
            notes_.push_back("node " + scene_.nodes[read.node].name +
                " has a part keyed by more than one channel, and only the first is read");
            continue;
        }
        readKeys(*channel.sampler, &read);
        scene_.channels.push_back(std::move(read));
    }
}

void Reader::readKeys(const cgltf_animation_sampler& sampler, Channel* channel) {
    if (sampler.interpolation == cgltf_interpolation_type_step) {
        channel->interpolation = Channel::Interpolation::Step;
    } else if (sampler.interpolation == cgltf_interpolation_type_cubic_spline) {
        channel->interpolation = Channel::Interpolation::CubicSpline;
    }
    channel->times.resize(sampler.input->count);
    for (cgltf_size key = 0; key < sampler.input->count; key++) {
        cgltf_accessor_read_float(sampler.input, key, &channel->times[key], 1);
    }
    const cgltf_size width = channel->path == Channel::Path::Rotation ? 4 : 3;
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

};  // namespace v3d::interchange::internal
