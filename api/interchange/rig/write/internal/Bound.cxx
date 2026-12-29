/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Bound.h"

#include <api/animation/rig/attachment/Vertices.h>
#include <api/interchange/mesh/Influence.h>
#include <api/interchange/rig/write/Weighed.h>
#include <api/type/Failure.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <vector>

#include <glm/mat3x3.hpp>
#include <glm/matrix.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include "Setup.h"

namespace v3d::interchange::rig::write::internal {

namespace {

using v3d::animation::rig::attachment::Vertices;

/**
 * The points' influences, with every point that no joint weights on the slot's joint.
 *
 * @param leans set to whether there is such a point
 **/
std::vector<std::vector<Vertices::Influence>> influencesOf(const Vertices& points, std::uint16_t joint, bool* leans) {
    std::vector<std::vector<Vertices::Influence>> influences = points.influences;
    if (influences.empty()) {
        influences.resize(points.positions.size());
    }
    const auto nothing = [](const Vertices::Influence& influence) { return influence.weight == 0.0F; };
    for (std::vector<Vertices::Influence>& point : influences) {
        if (std::ranges::all_of(point, nothing)) {
            point.push_back({ .joint = joint, .weight = 1.0F });
            *leans = true;
        }
    }
    return influences;
}

/**
 * The bind of each joint at the setup pose. A joint with no size there has the identity.
 **/
std::vector<glm::mat3> bindsOf(const Setup& setup) {
    std::vector<glm::mat3> binds;
    binds.reserve(setup.setup.size());
    for (std::size_t joint = 0; joint < setup.setup.size(); joint++) {
        binds.push_back(setup.sized(static_cast<std::uint16_t>(joint)) ? glm::inverse(setup.setup[joint]) : glm::mat3(1.0F));
    }
    return binds;
}

};  // namespace

std::expected<Bound, v3d::type::Failure> Bound::of(const Vertices& points, std::uint16_t joint, const Setup& setup) {
    const std::size_t count = points.positions.size();
    if (count == 0) {
        return v3d::type::fail("it has no points");
    }
    const auto endless = [](const glm::vec2& at) { return !std::isfinite(at.x) || !std::isfinite(at.y); };
    if (std::ranges::any_of(points.positions, endless)) {
        return v3d::type::fail("a point of it is not finite");
    }
    Bound bound;
    bound.positions = points.positions;
    // a joint with no size at rest places no point, so what stands on it is weighted to it
    if (points.influences.empty() && setup.sized(joint)) {
        bound.place = glm::inverse(setup.setup[joint]);
        for (glm::vec2& at : bound.positions) {
            at = glm::vec2(bound.place * glm::vec3(at, 1.0F));
        }
        return bound;
    }
    const std::vector<std::vector<Vertices::Influence>> influences = influencesOf(points, joint, &bound.leans);
    if (influences.size() != count) {
        return v3d::type::fail("it does not hold influences for each of its points");
    }
    std::vector<glm::mat3> binds = bindsOf(setup);
    for (const Vertices::Bind& bind : points.binds) {
        if (bind.joint >= binds.size()) {
            return v3d::type::fail("it is bound to a joint the rig does not hold");
        }
        binds[bind.joint] = bind.matrix;
        bound.apart = true;
    }
    Weighed& weighed = bound.weighed.emplace();
    for (const std::vector<Vertices::Influence>& point : influences) {
        mesh::Influences all;
        for (const Vertices::Influence& influence : point) {
            if (influence.joint >= binds.size()) {
                return v3d::type::fail("it is weighted to a joint the rig does not hold");
            }
            mesh::addInfluence(&all, { .joint = influence.joint, .weight = influence.weight });
            bound.apart = bound.apart || !setup.sized(influence.joint);
        }
        const mesh::Influences kept = mesh::largest(all, Weighed::MOST);
        if (kept.empty()) {
            return v3d::type::fail("the weights of a point of it are not above 0");
        }
        bound.lost += all.size() > Weighed::MOST ? 1 : 0;
        weighed.add(kept);
    }
    for (std::size_t each = 0; each < binds.size(); each++) {
        bound.inverseBinds.push_back(setup.inverseBind(static_cast<std::uint16_t>(each), binds[each]));
    }
    return bound;
}

};  // namespace v3d::interchange::rig::write::internal
