/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "SkinWriter.h"

#include <api/brep/Index.h>
#include <api/brep/weight/Influence.h>
#include <api/brep/weight/Lists.h>
#include <api/interchange/Channel.h>
#include <api/interchange/Mesh.h>
#include <api/interchange/mesh/Influence.h>
#include <api/interchange/Node.h>
#include <api/interchange/Scene.h>
#include <api/interchange/skin/Skin.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "Buffer.h"
#include "Marks.h"

#include <boost/json.hpp>
#include <glm/mat4x4.hpp>

namespace v3d::interchange::gltf::internal {

SkinWriter::SkinWriter(const Scene& scene, Buffer* buffer) : scene_(scene), buffer_(buffer) {
}

void SkinWriter::plan(std::vector<std::string>* notes) {
    worn_.assign(scene_.nodes.size(), false);
    std::set<std::size_t> named;
    std::set<std::size_t> held;
    for (std::size_t index = 0; index < scene_.nodes.size(); index++) {
        const Node& node = scene_.nodes[index];
        if (!node.skin) {
            continue;
        }
        const Mesh* const mesh = node.mesh && *node.mesh < scene_.meshes.size() ? &scene_.meshes[*node.mesh] : nullptr;
        const skin::Skin* const skin = *node.skin < scene_.skins.size() ? &scene_.skins[*node.skin] : nullptr;
        named.insert(*node.skin);
        if (node.mesh) {
            held.insert(*node.mesh);
        }
        if (mesh == nullptr || skin == nullptr || skin->joints.size() > MOST_JOINTS || !skin::fits(*skin, *mesh, scene_.nodes.size())) {
            notes->push_back("node " + node.name + " wears a skin that does not fit its mesh or the scene, so the mesh is written at rest");
            continue;
        }
        worn_[index] = true;
        const auto [dressed, made] = dressed_.try_emplace(*node.mesh, Dressed{ .count = skin->joints.size() });
        dressed->second.count = std::min(dressed->second.count, skin->joints.size());
        dressed->second.still = dressed->second.still || (made && std::ranges::any_of(mesh->indices, [mesh](std::uint32_t point) {
            return point < mesh->points.size() && mesh->influences[point].empty();
        }));
    }
    for (std::size_t skin = 0; skin < scene_.skins.size(); skin++) {
        if (!named.contains(skin)) {
            notes->push_back("skin " + scene_.skins[skin].name + " is worn by no node, so it is left out");
        }
    }
    for (std::size_t index = 0; index < scene_.meshes.size(); index++) {
        const Mesh& mesh = scene_.meshes[index];
        if (!mesh.influences.empty() && !held.contains(index)) {
            notes->push_back("mesh " + mesh.name + " has influences, and no node that holds it wears a skin, so they are left out");
        }
        const auto lost = std::ranges::count_if(mesh.influences, [](const mesh::Influences& influences) { return influences.size() > MOST; });
        if (dressed_.contains(index) && lost > 0) {
            notes->push_back("mesh " + mesh.name + " has " + std::to_string(lost) + " points of more than " + std::to_string(MOST) +
                " influences, and only the largest " + std::to_string(MOST) + " of each are written");
        }
    }
}

std::optional<SkinWriter::Weighed> SkinWriter::weigh(std::size_t mesh) const {
    const auto dressed = dressed_.find(mesh);
    if (dressed == dressed_.end()) {
        return std::nullopt;
    }
    const Mesh& source = scene_.meshes[mesh];
    std::vector<v3d::brep::weight::Influences> kept;
    kept.reserve(source.points.size());
    for (const mesh::Influences& influences : source.influences) {
        v3d::brep::weight::Influences all;
        for (const mesh::Influence& influence : influences) {
            all.push_back({ .group = influence.joint, .weight = influence.weight });
        }
        kept.push_back(v3d::brep::weight::normalized(v3d::brep::weight::largest(all, MOST)));
        if (kept.back().empty()) {
            kept.back().push_back({ .group = static_cast<v3d::brep::Index>(dressed->second.count), .weight = 1.0F });
        }
    }
    Weighed weighed;
    weighed.joints.reserve(source.indices.size() * MOST);
    weighed.weights.reserve(source.indices.size() * MOST);
    for (const std::uint32_t point : source.indices) {
        for (std::size_t each = 0; each < MOST; each++) {
            // glTF asks that a place with no weight name joint zero
            const bool given = each < kept[point].size();
            weighed.joints.push_back(given ? static_cast<float>(kept[point][each].group) : 0.0F);
            weighed.weights.push_back(given ? kept[point][each].weight : 0.0F);
        }
    }
    return weighed;
}

std::size_t SkinWriter::topOf(std::size_t node) const {
    // a parent comes before its children, and a node that says otherwise is written at the top
    while (scene_.nodes[node].parent && *scene_.nodes[node].parent < node) {
        node = *scene_.nodes[node].parent;
    }
    return node;
}

bool SkinWriter::hidden(std::size_t node) const {
    while (scene_.nodes[node].visible && scene_.nodes[node].parent && *scene_.nodes[node].parent < node) {
        node = *scene_.nodes[node].parent;
    }
    return !scene_.nodes[node].visible;
}

std::vector<std::size_t> SkinWriter::jointsOf(std::size_t node) const {
    std::vector<std::size_t> joints;
    for (const skin::Skin::Joint& joint : scene_.skins[*scene_.nodes[node].skin].joints) {
        joints.push_back(joint.node);
    }
    const Dressed& dressed = dressed_.at(*scene_.nodes[node].mesh);
    if (dressed.still) {
        joints.insert(joints.begin() + static_cast<std::ptrdiff_t>(dressed.count), node);
    }
    return joints;
}

void SkinWriter::gather(const std::vector<std::size_t>& wearers) {
    for (const std::size_t node : wearers) {
        std::set<std::size_t> tops;
        for (const std::size_t joint : jointsOf(node)) {
            tops.insert(topOf(joint));
        }
        if (tops.size() > 1) {
            gathered_.insert(tops.begin(), tops.end());
        }
    }
}

boost::json::array SkinWriter::replaceGathered(std::size_t above, boost::json::array* roots) const {
    boost::json::array beneath;
    boost::json::array left;
    for (const boost::json::value& root : *roots) {
        const bool under = gathered_.contains(root.to_number<std::size_t>());
        if (under && beneath.empty()) {
            left.emplace_back(above);
        }
        (under ? beneath : left).push_back(root);
    }
    *roots = std::move(left);
    return beneath;
}

std::size_t SkinWriter::skinFor(std::size_t node, boost::json::array* skins) {
    const skin::Skin& skin = scene_.skins[*scene_.nodes[node].skin];
    const Dressed& dressed = dressed_.at(*scene_.nodes[node].mesh);
    std::vector<std::size_t> key{ *scene_.nodes[node].skin };
    if (dressed.still) {
        key.insert(key.end(), { dressed.count, node });
    }
    const auto [found, made] = written_.try_emplace(std::move(key), skins->size());
    if (!made) {
        return found->second;
    }
    std::vector<glm::mat4> matrices;
    matrices.reserve(skin.joints.size() + 1);
    for (const skin::Skin::Joint& joint : skin.joints) {
        matrices.push_back(joint.inverseBind);
    }
    boost::json::object written;
    if (!skin.name.empty()) {
        written["name"] = skin.name;
    }
    if (dressed.still) {
        // the mesh is in the node's own space, so the node moves a point as it would with no skin
        matrices.insert(matrices.begin() + static_cast<std::ptrdiff_t>(dressed.count), glm::mat4(1.0F));
        written["extras"] = boost::json::object{ { STILL, dressed.count } };
    }
    boost::json::array joints;
    for (const std::size_t joint : jointsOf(node)) {
        joints.emplace_back(joint);
    }
    written["joints"] = std::move(joints);
    written["inverseBindMatrices"] = buffer_->addMatrices(matrices);
    skins->push_back(std::move(written));
    return found->second;
}

void SkinWriter::place(boost::json::array* nodes, boost::json::array* roots, boost::json::object* document) {
    std::vector<std::size_t> wearers;
    for (std::size_t node = 0; node < worn_.size(); node++) {
        // a mesh with no face is not written, and then neither is its skin
        if (worn_[node] && (*nodes)[node].as_object().contains("mesh")) {
            wearers.push_back(node);
        }
    }
    if (wearers.empty()) {
        return;
    }
    gather(wearers);
    if (!gathered_.empty()) {
        nodes->push_back(boost::json::object{ { "name", "skeletons" }, { "children", replaceGathered(nodes->size(), roots) },
            { "extras", { { GENERATED, true } } } });
    }
    std::set<std::size_t> keyed;
    for (const Channel& channel : scene_.channels) {
        if (channel.path == Channel::Path::Translation || channel.path == Channel::Path::Rotation || channel.path == Channel::Path::Scale) {
            keyed.insert(channel.node);
        }
    }
    boost::json::array skins;
    for (const std::size_t node : wearers) {
        const std::size_t skin = skinFor(node, &skins);
        boost::json::object& own = (*nodes)[node].as_object();
        const bool placed = own.contains("translation") || own.contains("rotation") || own.contains("scale") || keyed.contains(node);
        if (topOf(node) == node && !gathered_.contains(node) && !placed) {
            own["skin"] = skin;
            continue;
        }
        boost::json::object holder;
        for (const char* const moved : { "name", "mesh", "weights" }) {
            if (const boost::json::value* const value = own.if_contains(moved)) {
                holder[moved] = *value;
            }
        }
        own.erase("mesh");
        own.erase("weights");
        holder["skin"] = skin;
        holder["extras"] = boost::json::object{ { HOLDS, node } };
        if (hidden(node)) {
            holder["extensions"] = boost::json::object{ { "KHR_node_visibility", { { "visible", false } } } };
        }
        holders_[node] = nodes->size();
        roots->emplace_back(nodes->size());
        nodes->push_back(std::move(holder));
    }
    (*document)["skins"] = std::move(skins);
}

std::size_t SkinWriter::holderOf(std::size_t node) const {
    const auto found = holders_.find(node);
    return found != holders_.end() ? found->second : node;
}

};  // namespace v3d::interchange::gltf::internal
