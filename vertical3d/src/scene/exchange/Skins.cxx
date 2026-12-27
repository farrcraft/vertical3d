/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Skins.h"

#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/build/Built.h>
#include <api/brep/build/Polygons.h>
#include <api/brep/Index.h>
#include <api/brep/Layer.h>
#include <api/brep/weight/Influence.h>
#include <api/interchange/Mesh.h>
#include <api/interchange/mesh/Influence.h>
#include <api/interchange/Node.h>
#include <api/interchange/Scene.h>
#include <api/interchange/skin/Skin.h>
#include <vertical3d/src/scene/deform/Skinning.h>
#include <vertical3d/src/scene/deform/Split.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <tuple>
#include <unordered_set>
#include <utility>
#include <vector>

#include "Import.h"

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::scene::exchange {

/**
 **/
Skins::Skins(const interchange::Scene& scene, std::vector<std::string>* notes) :
    scene_(scene), joints_(scene.nodes.size(), false), wearers_(scene.nodes.size(), false), skins_(scene.meshes.size()) {
    for (const interchange::skin::Skin& skin : scene.skins) {
        for (const interchange::skin::Skin::Joint& joint : skin.joints) {
            if (joint.node < joints_.size()) {
                joints_[joint.node] = true;
            }
        }
    }
    for (std::size_t index = 0; index < scene.nodes.size(); index++) {
        const interchange::Node& node = scene.nodes[index];
        if (!node.skin || !node.mesh || *node.mesh >= scene.meshes.size()) {
            continue;
        }
        if (*node.skin >= scene.skins.size() || !interchange::skin::fits(scene.skins[*node.skin], scene.meshes[*node.mesh], scene.nodes.size())) {
            notes->push_back("node " + node.name + " wears a skin that does not fit its mesh or the scene, so the skin is left out");
            continue;
        }
        wearers_[index] = true;
        std::vector<std::size_t>& worn = skins_[*node.mesh];
        if (!std::ranges::contains(worn, *node.skin)) {
            worn.push_back(*node.skin);
        }
    }
}

/**
 **/
bool Skins::joint(std::size_t node) const {
    return joints_[node];
}

/**
 **/
bool Skins::worn(std::size_t mesh) const {
    return !skins_[mesh].empty();
}

/**
 **/
std::vector<v3d::brep::Index> Skins::weld(std::size_t mesh, v3d::brep::build::Polygons* polygons) const {
    const interchange::Mesh& source = scene_.meshes[mesh];
    std::vector<v3d::brep::Index> became(source.points.size(), v3d::brep::INVALID_ID);
    const bool astray = std::ranges::any_of(polygons->indices, [&source](std::uint32_t point) { return point >= source.points.size(); });
    if (astray) {
        // the build refuses the mesh, and says why
        return became;
    }
    const auto before = [](const glm::vec3& one, const glm::vec3& other) {
        return std::tie(one.x, one.y, one.z) < std::tie(other.x, other.y, other.z);
    };
    // the first of the mesh's points for each that is kept, by where they are
    std::map<glm::vec3, std::vector<std::uint32_t>, decltype(before)> kept(before);
    std::vector<glm::vec3> points;
    for (std::uint32_t& index : polygons->indices) {
        const std::uint32_t point = index;
        if (became[point] == v3d::brep::INVALID_ID) {
            std::vector<std::uint32_t>& here = kept[source.points[point]];
            const auto same = std::ranges::find_if(here, [&source, point](std::uint32_t each) { return source.influences[each] == source.influences[point]; });
            if (same == here.end()) {
                here.push_back(point);
                became[point] = static_cast<v3d::brep::Index>(points.size());
                points.push_back(source.points[point]);
            } else {
                became[point] = became[*same];
            }
        }
        index = became[point];
    }
    polygons->points = std::move(points);
    return became;
}

/**
 **/
std::vector<std::string> Skins::groupsOf(std::size_t mesh) const {
    std::vector<std::string> groups;
    std::unordered_set<std::string> taken;
    for (const std::size_t skin : skins_[mesh]) {
        const std::vector<interchange::skin::Skin::Joint>& joints = scene_.skins[skin].joints;
        for (std::size_t place = groups.size(); place < joints.size(); place++) {
            const std::string& name = scene_.nodes[joints[place].node].name;
            groups.push_back(Scene::unused(name.empty() ? std::string(item::name(item::Item::Kind::Joint)) : name, taken));
            taken.insert(groups.back());
        }
    }
    return groups;
}

/**
 **/
void Skins::weigh(std::size_t mesh, const v3d::brep::build::Built& built) const {
    const std::vector<interchange::mesh::Influences>& influences = scene_.meshes[mesh].influences;
    std::vector<v3d::brep::weight::Influences> weights(built.mesh->vertexCount());
    for (std::size_t point = 0; point < influences.size(); point++) {
        const v3d::brep::Index vertex = built.vertices[point];
        if (vertex == v3d::brep::INVALID_ID || !weights[vertex].empty()) {
            continue;
        }
        for (const interchange::mesh::Influence& share : interchange::mesh::largest(influences[point], influences[point].size())) {
            weights[vertex].push_back({ .group = share.joint, .weight = share.weight });
        }
    }
    built.mesh->groups() = groupsOf(mesh);
    // the name is kept from the file's own attributes, so this does not refuse
    if (const auto layer = built.mesh->attributes().add(v3d::brep::Attributes::WEIGHTS, v3d::brep::Domain::Point, v3d::brep::Type::Weights, weights.size())) {
        (*layer)->values = std::move(weights);
    }
    built.mesh->touch();
}

/**
 **/
void Skins::follow(const std::vector<std::size_t>& itemOf, const std::vector<std::optional<std::size_t>>& meshOf, Import* import) const {
    for (std::size_t node = 0; node < wearers_.size(); node++) {
        if (!wearers_[node] || !meshOf[node]) {
            continue;
        }
        const interchange::skin::Skin& worn = scene_.skins[*scene_.nodes[node].skin];
        const std::vector<std::string> groups = groupsOf(*scene_.nodes[node].mesh);
        Import::Skin made{ .item = *meshOf[node], .joints = {}, .skinning = {} };
        made.skinning.method = worn.method == interchange::skin::Skin::Method::DualQuaternion ? deform::Skinning::Method::DualQuaternion :
            deform::Skinning::Method::Linear;
        for (std::size_t place = 0; place < worn.joints.size(); place++) {
            const interchange::skin::Skin::Joint& joint = worn.joints[place];
            glm::mat4 matrix = joint.inverseBind;
            for (glm::length_t column = 0; column < 4; column++) {
                matrix[column][3] = column == 3 ? 1.0F : 0.0F;
            }
            if (!deform::finite(glm::dmat4(matrix))) {
                import->notes.push_back("joint " + scene_.nodes[joint.node].name + " of skin " + worn.name + " has a matrix that is not finite, so it moves nothing of node " +
                    scene_.nodes[node].name);
                continue;
            }
            made.joints.push_back(itemOf[joint.node]);
            made.skinning.binds.push_back({ .group = groups[place], .matrix = matrix });
        }
        import->skins.push_back(std::move(made));
    }
}

};  // namespace v3d::editor::scene::exchange
