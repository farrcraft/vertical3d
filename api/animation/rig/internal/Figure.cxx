/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Figure.h"

#include <api/animation/rig/Pose.h>
#include <api/animation/rig/Rig.h>
#include <api/animation/rig/Solved.h>
#include <api/animation/rig/attachment/Vertices.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

#include <glm/mat3x3.hpp>
#include <glm/matrix.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::animation::rig::internal {

Figure::Figure(const Rig& rig, const Pose& pose, std::size_t skin) :
    rig_(rig),
    skin_(skin),
    shown_(showing(rig, skin)) {
    world(rig, pose, &world_);
    move();
}

Figure::Figure(const Rig& rig, const Solved& solved, std::size_t skin) :
    rig_(rig),
    skin_(skin),
    world_(solved.worlds()),
    shown_(showing(rig, skin)) {
    if (world_.size() != rig.joints.size()) {
        throw std::invalid_argument("a solved pose has another number of joints than its rig");
    }
    move();
}

void Figure::move() {
    std::vector<glm::mat3> setup;
    world(rig_, rest(rig_), &setup);
    moves_.resize(setup.size());
    for (std::size_t index = 0; index < setup.size(); index++) {
        // a joint scaled to nothing in its setup pose has no inverse, and its points move with
        // it as though it stood at the origin
        const bool invertible = std::abs(glm::determinant(setup[index])) > 1e-12F;
        moves_[index] = invertible ? world_[index] * glm::inverse(setup[index]) : world_[index];
    }
}

const glm::mat3& Figure::joint(std::uint16_t index) const {
    return world_[index];
}

std::uint16_t Figure::slotJoint(std::uint16_t slot) const {
    return rig_.slots[slot].joint;
}

bool Figure::shown(std::uint16_t joint) const {
    return joint < shown_.size() && shown_[joint];
}

std::optional<std::uint32_t> Figure::attachment(std::uint16_t slot, std::int32_t name) const {
    if (slot >= rig_.slots.size() || name < 0 || static_cast<std::size_t>(name) >= rig_.slots[slot].names.size()) {
        return std::nullopt;
    }
    const std::pair<std::uint16_t, std::uint16_t> key{ slot, static_cast<std::uint16_t>(name) };
    for (const std::size_t from : { skin_, std::size_t{ 0 } }) {
        if (from >= rig_.skins.size()) {
            continue;
        }
        const auto found = rig_.skins[from].attachments.find(key);
        if (found != rig_.skins[from].attachments.end() && found->second < rig_.attachments.size()) {
            return found->second;
        }
    }
    return std::nullopt;
}

bool Figure::place(const attachment::Vertices& vertices, std::uint16_t joint, const std::vector<glm::vec2>* offsets, std::vector<glm::vec2>* out) const {
    const std::size_t count = vertices.positions.size();
    const bool weighted = !vertices.influences.empty();
    if ((weighted && vertices.influences.size() != count) || joint >= moves_.size() || (offsets != nullptr && offsets->size() != count)) {
        return false;
    }
    // a joint with no bind of its own is bound at its setup pose
    std::vector<glm::mat3> bound;
    if (weighted && !vertices.binds.empty()) {
        bound = moves_;
        for (const attachment::Vertices::Bind& bind : vertices.binds) {
            if (bind.joint >= bound.size()) {
                return false;
            }
            bound[bind.joint] = world_[bind.joint] * bind.matrix;
        }
    }
    const std::vector<glm::mat3>& moves = bound.empty() ? moves_ : bound;
    out->resize(count);
    for (std::size_t vertex = 0; vertex < count; vertex++) {
        const glm::vec3 at(vertices.positions[vertex] + (offsets != nullptr ? (*offsets)[vertex] : glm::vec2(0.0F)), 1.0F);
        if (!weighted) {
            (*out)[vertex] = glm::vec2(moves_[joint] * at);
            continue;
        }
        glm::vec2 sum(0.0F);
        bool weighed = false;
        for (const attachment::Vertices::Influence& influence : vertices.influences[vertex]) {
            if (influence.joint >= moves.size()) {
                return false;
            }
            sum += influence.weight * glm::vec2(moves[influence.joint] * at);
            weighed = weighed || influence.weight != 0.0F;
        }
        (*out)[vertex] = weighed ? sum : glm::vec2(moves[joint] * at);
    }
    return true;
}

std::vector<bool> Figure::showing(const Rig& rig, std::size_t skin) {
    std::vector<bool> owned(rig.joints.size(), false);
    std::vector<bool> ownedHere(rig.joints.size(), false);
    for (std::size_t index = 0; index < rig.skins.size(); index++) {
        for (const std::uint16_t joint : rig.skins[index].joints) {
            if (joint < owned.size()) {
                owned[joint] = true;
                ownedHere[joint] = ownedHere[joint] || index == skin;
            }
        }
    }
    // a joint is shown when no skin owns it or this one does, and its parent is shown
    std::vector<bool> result(rig.joints.size(), false);
    for (std::size_t joint = 0; joint < rig.joints.size(); joint++) {
        const std::int32_t parent = rig.joints[joint].parent;
        const bool parentShown = parent < 0 || (static_cast<std::size_t>(parent) < joint && result[static_cast<std::size_t>(parent)]);
        result[joint] = parentShown && (!owned[joint] || ownedHere[joint]);
    }
    return result;
}

};  // namespace v3d::animation::rig::internal
