/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "SkinReader.h"

#include <api/interchange/Mesh.h>
#include <api/interchange/mesh/Influence.h>
#include <api/interchange/Node.h>
#include <api/interchange/Scene.h>
#include <api/interchange/skin/Skin.h>

#include <algorithm>
#include <cstddef>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "Marks.h"

#include <cgltf.h>  // NOLINT(build/include_order)
#include <glm/gtc/type_ptr.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec4.hpp>

namespace v3d::interchange::gltf::internal {

SkinReader::SkinReader(const cgltf_data& data) : data_(data) {
}

void SkinReader::addInfluences(const cgltf_primitive& primitive, cgltf_size count, Mesh* mesh) {
    const std::size_t first = mesh->points.size() - count;
    if (!mesh->influences.empty()) {
        mesh->influences.resize(mesh->points.size());
    }
    for (cgltf_size index = 0; index < primitive.attributes_count; index++) {
        const cgltf_attribute& joints = primitive.attributes[index];
        if (joints.type != cgltf_attribute_type_joints || joints.data == nullptr) {
            continue;
        }
        const cgltf_accessor* weights = cgltf_find_accessor(&primitive, cgltf_attribute_type_weights, joints.index);
        if (weights == nullptr || joints.data->count != count || weights->count != count) {
            continue;
        }
        mesh->influences.resize(mesh->points.size());
        for (cgltf_size point = 0; point < count; point++) {
            glm::uvec4 named(0U);
            glm::vec4 held(0.0F);
            cgltf_accessor_read_uint(joints.data, point, glm::value_ptr(named), 4);
            cgltf_accessor_read_float(weights, point, glm::value_ptr(held), 4);
            for (glm::length_t each = 0; each < 4; each++) {
                mesh::addInfluence(&mesh->influences[first + point], { .joint = named[each], .weight = held[each] });
            }
        }
    }
}

void SkinReader::wear(std::size_t node, const cgltf_skin& skin) {
    worn_.push_back({ .node = node, .skin = &skin });
}

std::optional<skin::Skin> SkinReader::skinOf(const cgltf_skin& source, const std::unordered_map<const cgltf_node*, std::size_t>& nodes) {
    const cgltf_accessor* const matrices = source.inverse_bind_matrices;
    if (matrices != nullptr && (matrices->type != cgltf_type_mat4 || matrices->count < source.joints_count)) {
        return std::nullopt;
    }
    skin::Skin skin;
    skin.name = source.name != nullptr ? source.name : "";
    for (cgltf_size index = 0; index < source.joints_count; index++) {
        const auto node = nodes.find(source.joints[index]);
        if (node == nodes.end()) {
            return std::nullopt;
        }
        // a skin that gives no matrices binds each joint by the identity
        skin::Skin::Joint joint{ .node = node->second };
        if (matrices != nullptr) {
            cgltf_accessor_read_float(matrices, index, glm::value_ptr(joint.inverseBind), 16);
        }
        skin.joints.push_back(joint);
    }
    return skin;
}

std::optional<std::size_t> SkinReader::placeOf(const cgltf_skin& source, std::string_view mark) const {
    const std::optional<std::size_t> place = madeByWriter(data_) ? markedIndex(source.extras, mark) : std::nullopt;
    return place && *place < source.joints_count ? place : std::nullopt;
}

void SkinReader::finish(const std::unordered_map<const cgltf_node*, std::size_t>& nodes, Scene* scene, std::vector<std::string>* notes) const {
    std::set<std::size_t> freed;
    for (const auto& [node, source] : worn_) {
        Node& wearer = scene->nodes[node];
        std::optional<skin::Skin> skin = skinOf(*source, nodes);
        Mesh* const mesh = wearer.mesh ? &scene->meshes[*wearer.mesh] : nullptr;
        if (const std::optional<std::size_t> added = placeOf(*source, ADDED); added && skin) {
            skin->joints.resize(*added);
        }
        if (const std::optional<std::size_t> still = placeOf(*source, STILL); still && skin && *still < skin->joints.size() && mesh != nullptr) {
            skin->joints.erase(skin->joints.begin() + static_cast<std::ptrdiff_t>(*still));
            // every skin a mesh is worn with has the joint in one place
            if (freed.insert(*wearer.mesh).second) {
                for (mesh::Influences& influences : mesh->influences) {
                    std::erase_if(influences, [&still](const mesh::Influence& influence) { return influence.joint == *still; });
                }
            }
        }
        if (!skin || mesh == nullptr || !skin::fits(*skin, *mesh, scene->nodes.size())) {
            notes->push_back("node " + wearer.name + " wears a skin that does not fit its mesh or the scene, so the skin is left out");
            continue;
        }
        const auto found = std::ranges::find(scene->skins, *skin);
        wearer.skin = static_cast<std::size_t>(found - scene->skins.begin());
        if (found == scene->skins.end()) {
            scene->skins.push_back(std::move(*skin));
        }
    }
}

};  // namespace v3d::interchange::gltf::internal
