/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Form.h"

#include <api/animation/rig/attachment/LinkedMesh.h>
#include <api/animation/rig/attachment/Mesh.h>
#include <api/animation/rig/attachment/Vertices.h>
#include <api/animation/rig/Part.h>
#include <api/animation/rig/Pose.h>
#include <api/animation/rig/Rig.h>
#include <api/interchange/mesh/Influence.h>
#include <vertical3d/src/scene/figure/Cut.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <utility>
#include <variant>
#include <vector>

#include "Frames.h"
#include "Placements.h"

#include <glm/geometric.hpp>
#include <glm/mat3x3.hpp>
#include <glm/matrix.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::scene::exchange::drawn {

namespace {

namespace rig = v3d::animation::rig;

/** How far from its place a point can come, against the size of the figure. **/
constexpr float NEAR = 1.0e-5F;

/**
 * The points of a part that joints weight, or null for one that follows its slot's joint.
 **/
const rig::attachment::Vertices* weightedBy(const rig::Rig& rig, std::uint32_t attachment) {
    const rig::Attachment* shown = &rig.attachments.at(attachment);
    if (const auto* const linked = std::get_if<rig::attachment::LinkedMesh>(shown)) {
        shown = &rig.attachments.at(linked->source);
    }
    const auto* const mesh = std::get_if<rig::attachment::Mesh>(shown);
    return mesh == nullptr || mesh->vertices.influences.empty() ? nullptr : &mesh->vertices;
}

/**
 * The matrix each joint of a rig binds the points of a mesh with. A joint with no bind of its own
 * is bound at its setup pose.
 **/
std::vector<glm::mat3> bindsOf(const rig::Rig& rig, const rig::attachment::Vertices& vertices) {
    std::vector<glm::mat3> made;
    rig::world(rig, rig::rest(rig), &made);
    for (glm::mat3& each : made) {
        each = glm::inverse(each);
    }
    for (const rig::attachment::Vertices::Bind& bind : vertices.binds) {
        made.at(bind.joint) = bind.matrix;
    }
    return made;
}

/** Whether a matrix has an inverse that numbers can hold. **/
bool turnsBack(const glm::mat3& matrix) {
    const float area = std::abs(glm::determinant(matrix));
    return std::isfinite(area) && area > 0.0F;
}

/**
 * The share of a point each joint has, by its place in the rig.
 *
 * @param slot the joint a point that none weights moves with
 **/
std::map<std::size_t, float> sharesOf(const rig::attachment::Vertices& vertices, const figure::Cut::Point& point, std::size_t slot) {
    std::map<std::size_t, float> made;
    for (int corner = 0; corner < 3; corner++) {
        const float share = point.weights[corner];
        bool weighed = false;
        for (const rig::attachment::Vertices::Influence& influence : vertices.influences[point.corners[static_cast<std::size_t>(corner)]]) {
            made[influence.joint] += share * influence.weight;
            weighed = weighed || influence.weight != 0.0F;
        }
        if (!weighed) {
            made[slot] += share;
        }
    }
    std::erase_if(made, [](const auto& each) { return each.second == 0.0F; });
    return made;
}

/**
 * A part as a skin of the joints' nodes, or nothing when that does not put its points where they
 * are.
 **/
std::optional<Form::Skin> skinOf(const Frames::Shown& shown, std::size_t part, const figure::Cut& cut, const std::vector<std::vector<glm::vec2>>& places) {
    const rig::Rig& rig = shown.translation.rig;
    const rig::Part& drawn = shown.moments.front().parts[part];
    const rig::attachment::Vertices* const vertices = weightedBy(rig, drawn.attachment);
    if (vertices == nullptr) {
        return std::nullopt;
    }
    const std::vector<glm::mat3> binds = bindsOf(rig, *vertices);
    std::vector<std::map<std::size_t, float>> shares;
    std::map<std::size_t, std::uint32_t> used;
    Form::Skin made;
    for (const figure::Cut::Point& point : cut.points) {
        made.points.push_back(point.mix(vertices->positions));
        shares.push_back(sharesOf(*vertices, point, rig.slots[drawn.slot].joint));
        for (const auto& [joint, share] : shares.back()) {
            if (share < 0.0F || !turnsBack(binds[joint])) {
                return std::nullopt;
            }
            used.emplace(joint, 0);
        }
    }
    for (auto& [joint, place] : used) {
        place = static_cast<std::uint32_t>(made.joints.size());
        made.joints.push_back({ .joint = joint, .bind = binds[joint] });
    }
    for (const std::map<std::size_t, float>& each : shares) {
        v3d::interchange::mesh::Influences& influences = made.influences.emplace_back();
        for (const auto& [joint, share] : each) {
            influences.push_back({ .joint = used.at(joint), .weight = share });
        }
    }
    for (std::size_t frame = 0; frame < places.size(); frame++) {
        const std::vector<glm::mat3>& nodes = shown.moments[frame].nodes;
        for (std::size_t point = 0; point < made.points.size(); point++) {
            glm::vec2 at(0.0F);
            float sum = 0.0F;
            for (const auto& [joint, share] : shares[point]) {
                at += share * glm::vec2(nodes[joint] * binds[joint] * glm::vec3(made.points[point], 1.0F));
                sum += share;
            }
            // a reader divides the shares by their sum
            if (!(sum > 0.0F) || glm::distance(at / sum, places[frame][point]) > NEAR * shown.extent) {
                return std::nullopt;
            }
        }
    }
    return made;
}

};  // namespace

/**
 **/
Form Form::of(const Frames::Shown& shown, std::size_t part, const figure::Cut& cut) {
    Form made;
    for (const Frames::Moment& moment : shown.moments) {
        std::vector<glm::vec2>& places = made.places.emplace_back();
        for (const figure::Cut::Point& point : cut.points) {
            places.push_back(point.mix(moment.parts[part].positions));
        }
    }
    made.skin = skinOf(shown, part, cut, made.places);
    if (!made.skin) {
        const std::size_t slot = shown.moments.front().parts[part].slot;
        std::vector<glm::mat3> joint;
        joint.reserve(shown.moments.size());
        for (const Frames::Moment& moment : shown.moments) {
            joint.push_back(moment.joints[shown.translation.rig.slots[slot].joint]);
        }
        made.placements = Placements::of(joint, made.places, NEAR * shown.extent);
    }
    if (made.skin || made.placements) {
        made.places.clear();
        return made;
    }
    const std::vector<glm::vec2>& first = made.places.front();
    const bool still = std::ranges::all_of(made.places, [&](const std::vector<glm::vec2>& places) {
        return std::ranges::equal(places, first, [&shown](const glm::vec2& at, const glm::vec2& to) { return glm::distance(at, to) <= NEAR * shown.extent; });
    });
    if (still) {
        made.places.resize(1);
    }
    return made;
}

};  // namespace v3d::editor::scene::exchange::drawn
