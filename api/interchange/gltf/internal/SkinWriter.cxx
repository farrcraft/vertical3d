/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "SkinWriter.h"

#include <api/interchange/Channel.h>
#include <api/interchange/clip/Clip.h>
#include <api/interchange/constraint/Skeleton.h>
#include <api/interchange/Mesh.h>
#include <api/interchange/mesh/Influence.h>
#include <api/interchange/Node.h>
#include <api/interchange/rig/write/Buffer.h>
#include <api/interchange/rig/write/SkeletonConstraints.h>
#include <api/interchange/rig/write/Skin.h>
#include <api/interchange/rig/write/Weighed.h>
#include <api/interchange/Scene.h>
#include <api/interchange/skin/Skin.h>
#include <api/interchange/skin/Wearers.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <iterator>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "Marks.h"

#include <boost/json.hpp>
#include <glm/geometric.hpp>
#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>

namespace v3d::interchange::gltf::internal {

namespace {

/**
 * The nodes whose placement the scene's timeline or one of its clips keys.
 **/
std::set<std::size_t> movedIn(const Scene& scene) {
    std::set<std::size_t> moved;
    const auto add = [&moved](const std::vector<Channel>& channels) {
        for (const Channel& channel : channels) {
            if (channel.path == Channel::Path::Translation || channel.path == Channel::Path::Rotation || channel.path == Channel::Path::Scale) {
                moved.insert(channel.node);
            }
        }
    };
    add(scene.channels);
    for (const clip::Clip& clip : scene.clips) {
        add(clip.channels);
    }
    return moved;
}

/**
 * The matrix that takes a point from the scene's space into a node's, or the identity for a node
 * that is scaled to nothing.
 **/
glm::mat4 unplaced(const Scene& scene, std::size_t node) {
    glm::mat4 world(1.0F);
    for (std::optional<std::size_t> at = node; at; at = constraint::above(scene.nodes, *at)) {
        world = scene.nodes[*at].placement.matrix() * world;
    }
    glm::mat4 inverse = glm::inverse(world);
    // the last row of an inverse is not exact, and a skin's has to be
    for (glm::length_t column = 0; column < 4; column++) {
        inverse[column][3] = column == 3 ? 1.0F : 0.0F;
        if (!std::isfinite(glm::length(inverse[column]))) {
            return glm::mat4(1.0F);
        }
    }
    return inverse;
}

};  // namespace

SkinWriter::SkinWriter(const Scene& scene, rig::write::Buffer* buffer) : scene_(scene), buffer_(buffer) {
}

void SkinWriter::plan(std::vector<std::string>* notes) {
    worn_ = skin::wearers(scene_, MOST_JOINTS, notes);
    for (std::size_t index = 0; index < scene_.nodes.size(); index++) {
        if (!worn_[index]) {
            continue;
        }
        const Node& node = scene_.nodes[index];
        const Mesh& mesh = scene_.meshes[*node.mesh];
        const std::size_t joints = scene_.skins[*node.skin].joints.size();
        const auto [dressed, made] = dressed_.try_emplace(*node.mesh, Dressed{ .count = joints });
        dressed->second.count = std::min(dressed->second.count, joints);
        dressed->second.still = dressed->second.still || (made && std::ranges::any_of(mesh.indices, [&mesh](std::uint32_t point) {
            return point < mesh.points.size() && mesh.influences[point].empty();
        }));
    }
    std::set<std::size_t> dual;
    for (std::size_t index = 0; index < scene_.nodes.size(); index++) {
        if (worn_[index] && scene_.skins[*scene_.nodes[index].skin].method == skin::Skin::Method::DualQuaternion) {
            dual.insert(*scene_.nodes[index].skin);
        }
    }
    for (const std::size_t skin : dual) {
        notes->push_back("skin " + scene_.skins[skin].name + " blends its joints by dual quaternions, and is written as a linear one");
    }
    for (std::size_t index = 0; index < scene_.meshes.size(); index++) {
        const Mesh& mesh = scene_.meshes[index];
        const auto lost = std::ranges::count_if(mesh.influences, [](const mesh::Influences& influences) { return influences.size() > rig::write::Weighed::MOST; });
        if (dressed_.contains(index) && lost > 0) {
            notes->push_back("mesh " + mesh.name + " has " + std::to_string(lost) + " points of more than " + std::to_string(rig::write::Weighed::MOST) +
                " influences, and only the largest " + std::to_string(rig::write::Weighed::MOST) + " of each are written");
        }
    }
}

std::optional<rig::write::Weighed> SkinWriter::weigh(std::size_t mesh) const {
    const auto dressed = dressed_.find(mesh);
    if (dressed == dressed_.end()) {
        return std::nullopt;
    }
    const Mesh& source = scene_.meshes[mesh];
    std::vector<mesh::Influences> kept;
    kept.reserve(source.points.size());
    for (const mesh::Influences& influences : source.influences) {
        kept.push_back(mesh::largest(influences, rig::write::Weighed::MOST));
        if (kept.back().empty()) {
            kept.back().push_back({ .joint = static_cast<std::uint32_t>(dressed->second.count), .weight = 1.0F });
        }
    }
    rig::write::Weighed weighed;
    weighed.joints.reserve(source.indices.size() * rig::write::Weighed::MOST);
    weighed.weights.reserve(source.indices.size() * rig::write::Weighed::MOST);
    for (const std::uint32_t point : source.indices) {
        weighed.add(kept[point]);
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

void SkinWriter::join(const std::vector<std::size_t>& joints) {
    std::set<std::size_t> tops;
    for (const std::size_t joint : joints) {
        tops.insert(topOf(joint));
    }
    if (tops.size() > 1) {
        gathered_.insert(tops.begin(), tops.end());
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

std::vector<std::size_t> SkinWriter::keyOf(std::size_t node) const {
    const Dressed& dressed = dressed_.at(*scene_.nodes[node].mesh);
    std::vector<std::size_t> key{ *scene_.nodes[node].skin };
    if (dressed.still) {
        key.insert(key.end(), { dressed.count, node });
    }
    return key;
}

std::vector<std::size_t> SkinWriter::skeleton() const {
    std::vector<std::size_t> joints = first_ ? jointsOf(*first_) : std::vector<std::size_t>();
    joints.insert(joints.end(), added_.begin(), added_.end());
    return joints;
}

void SkinWriter::choose(const std::vector<std::size_t>& wearers, const std::function<bool(std::size_t)>& stays, const std::set<std::size_t>& moved,
    rig::write::SkeletonConstraints* constraints) {
    const auto found = [&wearers, &stays] {
        const auto own = std::ranges::find_if(wearers, stays);
        return own != wearers.end() ? *own : wearers.front();
    };
    // a joint that is added can put a wearer beneath a node, which leaves another skin first. A
    // wearer that is beneath one stays there, so the loop ends
    while (first_ != found()) {
        first_ = found();
        added_.clear();
        std::vector<std::size_t> joints = jointsOf(*first_);
        const std::set<std::size_t> own(joints.begin(), joints.end());
        if (!constraints->empty()) {
            std::ranges::set_difference(constraints->needed(joints, moved), own, std::back_inserter(added_));
        }
        if (joints.size() + added_.size() > MOST_JOINTS) {
            constraints->refuse("the skin that would hold their joints has more than can be numbered");
            added_.clear();
        }
        if (!added_.empty()) {
            joints.insert(joints.end(), added_.begin(), added_.end());
            join(joints);
        }
    }
}

std::size_t SkinWriter::skinFor(std::size_t node, boost::json::array* skins) {
    const skin::Skin& skin = scene_.skins[*scene_.nodes[node].skin];
    const Dressed& dressed = dressed_.at(*scene_.nodes[node].mesh);
    const std::vector<std::size_t> key = keyOf(node);
    const auto [found, made] = written_.try_emplace(key, skins->size());
    if (!made) {
        return found->second;
    }
    std::vector<glm::mat4> matrices;
    matrices.reserve(skin.joints.size() + 1);
    for (const skin::Skin::Joint& joint : skin.joints) {
        matrices.push_back(joint.inverseBind);
    }
    if (dressed.still) {
        // the mesh is in the node's own space, so the node moves a point as it would with no skin
        matrices.insert(matrices.begin() + static_cast<std::ptrdiff_t>(dressed.count), glm::mat4(1.0F));
    }
    std::vector<std::size_t> joints = jointsOf(node);
    boost::json::object extras;
    if (dressed.still) {
        extras[STILL] = dressed.count;
    }
    if (!added_.empty() && key == keyOf(*first_)) {
        extras[ADDED] = joints.size();
        for (const std::size_t joint : added_) {
            joints.push_back(joint);
            matrices.push_back(unplaced(scene_, joint));
        }
    }
    boost::json::object written = rig::write::skinOf(skin.name, joints, matrices, buffer_);
    if (!extras.empty()) {
        written["extras"] = std::move(extras);
    }
    skins->push_back(std::move(written));
    return found->second;
}

void SkinWriter::place(rig::write::SkeletonConstraints* constraints, boost::json::array* nodes, boost::json::array* roots, boost::json::object* document) {
    std::vector<std::size_t> wearers;
    for (std::size_t node = 0; node < worn_.size(); node++) {
        // a mesh with no face is not written, and then neither is its skin
        if (worn_[node] && (*nodes)[node].as_object().contains("mesh")) {
            wearers.push_back(node);
        }
    }
    for (const std::size_t node : wearers) {
        join(jointsOf(node));
    }
    const std::set<std::size_t> keyed = movedIn(scene_);
    const auto stays = [this, nodes, &keyed](std::size_t node) {
        const boost::json::object& own = (*nodes)[node].as_object();
        const bool placed = own.contains("translation") || own.contains("rotation") || own.contains("scale") || keyed.contains(node);
        return topOf(node) == node && !gathered_.contains(node) && !placed;
    };
    if (wearers.empty()) {
        constraints->refuse("no node of the scene wears a skin that is written, and a file holds them with one");
    } else {
        choose(wearers, stays, keyed, constraints);
    }
    if (!gathered_.empty()) {
        nodes->push_back(boost::json::object{ { "name", "skeletons" }, { "children", replaceGathered(nodes->size(), roots) },
            { "extras", { { GENERATED, true } } } });
    }
    if (wearers.empty()) {
        return;
    }
    boost::json::array skins;
    for (const std::size_t node : wearers) {
        const std::size_t skin = skinFor(node, &skins);
        boost::json::object& own = (*nodes)[node].as_object();
        if (stays(node)) {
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
