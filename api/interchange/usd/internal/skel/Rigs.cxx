/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Rigs.h"

#include <api/interchange/Mesh.h>
#include <api/interchange/mesh/Influence.h>
#include <api/interchange/mesh/Target.h>
#include <api/interchange/Node.h>
#include <api/interchange/Scene.h>
#include <api/interchange/skin/Skin.h>
#include <api/interchange/skin/Wearers.h>
#include <api/interchange/usd/internal/Names.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "Matrices.h"
#include "Rig.h"

#include <glm/ext/matrix_double4x4.hpp>
#include <glm/matrix.hpp>

namespace v3d::interchange::usd::internal::skel {

namespace {

/**
 * Whether two places are one, but for what floats round away.
 **/
bool same(const glm::dmat4& one, const glm::dmat4& other) {
    constexpr double CLOSE = 1.0e-5;
    for (glm::length_t column = 0; column < 4; column++) {
        for (glm::length_t row = 0; row < 4; row++) {
            if (std::abs(one[column][row] - other[column][row]) > CLOSE * std::max(1.0, std::abs(one[column][row]))) {
                return false;
            }
        }
    }
    return true;
}

};  // namespace

Rigs::Rigs(const Scene& scene, std::vector<std::string>* notes) : scene_(scene) {
    std::vector<bool> worn = skin::wearers(scene, std::numeric_limits<int>::max(), notes);
    refuse(&worn, notes);
    group(worn);
    for (std::size_t rig = 0; rig < rigs_.size(); rig++) {
        std::set<std::string> targets;
        for (const std::size_t wearer : rigs_[rig].wearers) {
            Rig::Dress& dress = dresses_[wearer];
            dress.rig = rig;
            for (const skin::Skin::Joint& joint : scene_.skins[*scene_.nodes[wearer].skin].joints) {
                dress.bones.push_back(bones_.at(joint.node));
            }
            if (stands(wearer)) {
                dress.stand = addStand(rig, wearer);
            }
            for (const mesh::Target& target : scene_.meshes[*scene_.nodes[wearer].mesh].targets) {
                dress.targets.push_back(untaken(target.name, &targets));
            }
        }
        for (const std::size_t wearer : rigs_[rig].wearers) {
            bind(wearer);
        }
    }
    for (std::size_t index = 0; index < scene_.nodes.size(); index++) {
        const Node& node = scene_.nodes[index];
        if (node.mesh || node.camera || node.light || node.curves || !node.visible || !node.renders) {
            hanging_.insert(index);
        }
        const std::optional<std::size_t> parent = parentOf(index);
        if (parent && rigOf(*parent) != rigOf(index)) {
            hanging_.insert(*parent);
        }
    }
}

const std::vector<Rig>& Rigs::all() const noexcept {
    return rigs_;
}

std::optional<std::size_t> Rigs::rigOf(std::size_t node) const {
    const auto found = members_.find(node);
    return found == members_.end() ? std::nullopt : std::optional(found->second);
}

const Rig::Dress* Rigs::dressOf(std::size_t node) const {
    const auto found = dresses_.find(node);
    return found == dresses_.end() ? nullptr : &found->second;
}

bool Rigs::hangs(std::size_t node) const {
    return hanging_.contains(node);
}

std::optional<std::size_t> Rigs::above(std::size_t node) const {
    std::optional<std::size_t> above = parentOf(node);
    while (above && rigOf(*above) == rigOf(node) && !hangs(*above)) {
        above = parentOf(*above);
    }
    return above;
}

std::optional<std::size_t> Rigs::parentOf(std::size_t node) const {
    const std::optional<std::size_t>& parent = scene_.nodes[node].parent;
    return parent && *parent < node ? parent : std::nullopt;
}

std::optional<std::size_t> Rigs::meet(std::optional<std::size_t> one, std::optional<std::size_t> other) const {
    // a parent comes before its children, so the later of the two is not above the other
    while (one != other) {
        if (!one || !other) {
            return std::nullopt;
        }
        std::optional<std::size_t>& later = *one > *other ? one : other;
        later = parentOf(*later);
    }
    return one;
}

void Rigs::refuse(std::vector<bool>* worn, std::vector<std::string>* notes) const {
    for (std::size_t index = 0; index < worn->size(); index++) {
        const Node& node = scene_.nodes[index];
        if ((*worn)[index] && !std::ranges::all_of(scene_.skins[*node.skin].joints, [](const skin::Skin::Joint& joint) {
            return invertible(glm::dmat4(joint.inverseBind));
        })) {
            (*worn)[index] = false;
            notes->push_back("node " + node.name + " wears a skin with a matrix that has no inverse, so the mesh is written at rest");
        }
    }
}

bool Rigs::stands(std::size_t wearer) const {
    return std::ranges::any_of(scene_.meshes[*scene_.nodes[wearer].mesh].influences, [](const mesh::Influences& influences) { return influences.empty(); });
}

std::set<std::size_t> Rigs::spread(const std::vector<std::size_t>& wearers, std::optional<std::size_t>* parent) const {
    std::set<std::size_t> joints;
    std::optional<std::optional<std::size_t>> top;
    const auto beneath = [this, &top](std::optional<std::size_t> node) { top = top ? meet(*top, node) : node; };
    for (const std::size_t wearer : wearers) {
        for (const skin::Skin::Joint& joint : scene_.skins[*scene_.nodes[wearer].skin].joints) {
            joints.insert(joint.node);
            beneath(parentOf(joint.node));
        }
        // a joint that stands where the mesh does is placed by the nodes from the rig to the mesh
        if (stands(wearer)) {
            beneath(wearer);
        }
    }
    *parent = top.value_or(std::nullopt);
    std::set<std::size_t> nodes;
    for (const std::size_t joint : joints) {
        for (std::optional<std::size_t> node = joint; node != *parent && node; node = parentOf(*node)) {
            nodes.insert(*node);
        }
    }
    return nodes;
}

void Rigs::group(const std::vector<bool>& worn) {
    std::vector<std::vector<std::size_t>> groups;
    for (std::size_t node = 0; node < worn.size(); node++) {
        if (worn[node]) {
            groups.push_back({ node });
        }
    }
    // two rigs that share a node become one, whose nodes can then be shared with a third
    for (bool settled = false; !settled;) {
        settled = true;
        members_.clear();
        rigs_.clear();
        for (std::size_t index = 0; index < groups.size() && settled; index++) {
            Rig rig;
            rig.wearers = groups[index];
            for (const std::size_t node : spread(groups[index], &rig.parent)) {
                const auto [member, added] = members_.try_emplace(node, index);
                if (!added && member->second != index) {
                    std::vector<std::size_t>& into = groups[member->second];
                    into.insert(into.end(), groups[index].begin(), groups[index].end());
                    std::ranges::sort(into);
                    groups.erase(groups.begin() + static_cast<std::ptrdiff_t>(index));
                    settled = false;
                    break;
                }
            }
            rigs_.push_back(std::move(rig));
        }
    }
    taken_.resize(rigs_.size());
    std::vector<std::set<std::size_t>> nodes(rigs_.size());
    for (const auto& [node, rig] : members_) {
        nodes[rig].insert(node);
    }
    for (std::size_t rig = 0; rig < rigs_.size(); rig++) {
        addBones(rig, nodes[rig]);
    }
}

std::size_t Rigs::addBone(std::size_t rig, const std::string& name, const Rig::Bone& bone) {
    Rig::Bone made = bone;
    const std::string before = bone.above ? rigs_[rig].bones[*bone.above].path + "/" : "";
    made.path = untaken(before + identifierOf(name, "joint"), &taken_[rig]);
    rigs_[rig].bones.push_back(std::move(made));
    return rigs_[rig].bones.size() - 1;
}

void Rigs::addBones(std::size_t rig, const std::set<std::size_t>& nodes) {
    for (const std::size_t node : nodes) {
        const std::optional<std::size_t> parent = parentOf(node);
        Rig::Bone bone{ .path = "", .node = node };
        if (parent && nodes.contains(*parent)) {
            bone.above = bones_.at(*parent);
        }
        bones_[node] = addBone(rig, scene_.nodes[node].name, bone);
    }
}

std::size_t Rigs::addStand(std::size_t rig, std::size_t wearer) {
    std::vector<std::size_t> between;
    std::optional<std::size_t> host = wearer;
    for (; host != rigs_[rig].parent && rigOf(*host) != rig; host = parentOf(*host)) {
        between.push_back(*host);
    }
    std::optional<std::size_t> last = host != rigs_[rig].parent ? std::optional(bones_.at(*host)) : std::nullopt;
    if (between.empty()) {
        return addBone(rig, scene_.nodes[wearer].name, { .path = "", .above = last, .stand = true });
    }
    for (auto node = between.rbegin(); node != between.rend(); ++node) {
        last = addBone(rig, scene_.nodes[*node].name, { .path = "", .above = last, .node = *node, .stand = true });
    }
    return *last;
}

glm::dmat4 Rigs::standing(std::size_t node) const {
    glm::dmat4 place = matrixOf(scene_.nodes[node].placement);
    for (std::optional<std::size_t> above = parentOf(node); above; above = parentOf(*above)) {
        place = matrixOf(scene_.nodes[*above].placement) * place;
    }
    return place;
}

void Rigs::bind(std::size_t wearer) {
    Rig::Dress& dress = dresses_.at(wearer);
    Rig& rig = rigs_[dress.rig];
    const skin::Skin& skin = scene_.skins[*scene_.nodes[wearer].skin];
    const auto into = [&skin](std::size_t joint) { return glm::dmat4(skin.joints[joint].inverseBind); };
    // a joint stood where the mesh did, past the inverse of what takes the mesh to the joint. Any
    // place for the mesh gives the same points, so it takes the one another skin's joints agree
    // with
    for (std::size_t at = 0; at < rig.binds.size(); at++) {
        std::optional<glm::dmat4> place;
        bool agree = true;
        for (std::size_t joint = 0; joint < dress.bones.size() && agree; joint++) {
            const std::optional<glm::dmat4>& known = rig.binds[at].places[dress.bones[joint]];
            if (known && !place) {
                place = *known * into(joint);
            }
            agree = !known || same(*known, *place * glm::inverse(into(joint)));
        }
        if (agree) {
            dress.bind = at;
            if (place) {
                dress.place = *place;
            }
            break;
        }
        dress.bind = at + 1;
    }
    if (dress.bind == rig.binds.size()) {
        rig.binds.push_back({ .name = skin.name, .places = {} });
    }
    std::vector<std::optional<glm::dmat4>>& places = rig.binds[dress.bind].places;
    places.resize(rig.bones.size());
    const bool agreed = std::ranges::any_of(dress.bones, [&places](std::size_t bone) { return places[bone].has_value(); });
    if (!agreed) {
        // where the mesh stands at rest is where a tool that shows the bind expects it
        const glm::dmat4 mesh = standing(wearer);
        const glm::dmat4 parent = rig.parent ? standing(*rig.parent) : glm::dmat4(1.0);
        dress.place = invertible(parent) && invertible(mesh) ? glm::inverse(parent) * mesh : glm::dmat4(1.0);
    }
    for (std::size_t joint = 0; joint < dress.bones.size(); joint++) {
        std::optional<glm::dmat4>& place = places[dress.bones[joint]];
        if (!place) {
            place = dress.place * glm::inverse(into(joint));
        }
    }
    if (dress.stand) {
        places[*dress.stand] = dress.place;
    }
}

};  // namespace v3d::interchange::usd::internal::skel
