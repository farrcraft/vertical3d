/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Carry.h"

#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/weight/Edit.h>
#include <api/brep/weight/Groups.h>
#include <api/type/Failure.h>
#include <vertical3d/src/command/figure/mesh/Joined.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Binds.h>
#include <vertical3d/src/scene/item/flat/LinkedMesh.h>
#include <vertical3d/src/scene/item/flat/Mesh.h>
#include <vertical3d/src/scene/item/flat/outline/Parts.h>
#include <vertical3d/src/scene/item/flat/outline/Path.h>
#include <vertical3d/src/scene/item/flat/Region.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/flat/Slot.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <string>
#include <tuple>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <glm/geometric.hpp>
#include <glm/mat2x2.hpp>
#include <glm/mat3x3.hpp>
#include <glm/matrix.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::command::figure::bone {

namespace {

namespace flat = scene::item::flat;

/**
 * A weight group whose weights go into another group, by their names.
 **/
using Merged = std::pair<std::string, std::string>;

/**
 * Change a region that is moved by a matrix of the plane so that it covers what it covered.
 * @return whether it does. Otherwise the matrix shears it, and it keeps its x axis and its area
 **/
bool carried(const glm::mat3& by, flat::Region* region) {
    const float turn = glm::radians(region->rotation);
    const glm::mat2 linear = glm::mat2(by) * glm::mat2(std::cos(turn), std::sin(turn), -std::sin(turn), std::cos(turn));
    const float length = glm::length(linear[0]);
    region->translation = glm::vec2(by * glm::vec3(region->translation, 1.0F));
    // the angle nearest to the one it had, so that a region turned twice stays so
    const float angle = glm::degrees(std::atan2(linear[0].y, linear[0].x));
    constexpr float FULL_TURN = 360.0F;
    region->rotation = angle + (FULL_TURN * std::round((region->rotation - angle) / FULL_TURN));
    region->scale *= glm::vec2(length, glm::determinant(linear) / length);
    constexpr float SQUARE = 1e-4F;
    return std::abs(glm::dot(linear[0], linear[1])) <= SQUARE * length * glm::length(linear[1]);
}

/**
 * The same for the binds of any other kind, whose points are moved apart from this, so that its
 * joints go on moving them as they did. The distance of a weld grows as the points do.
 * @return true, since its points hold any shear
 **/
template <typename Shape>
bool carried(const glm::mat3& by, Shape* shape) {
    if constexpr (requires { shape->binds; }) {
        const glm::mat3 back = flat::undone(by);
        for (auto& bind : shape->binds) {
            bind.matrix = bind.matrix * back;
        }
    }
    if constexpr (requires { shape->welds; }) {
        const float grown = std::sqrt(std::abs(glm::determinant(glm::mat2(by))));
        for (auto& weld : shape->welds) {
            weld.distance *= grown;
        }
    }
    return true;
}

/**
 * A linked mesh that is not bound and is on another slot than its source, when the slot is that of
 * either. One of the two cannot move without the other.
 **/
const flat::Attachment* linkedAcross(const flat::Setup& setup, std::int64_t slot) {
    const auto across = [&setup, slot](const flat::Attachment& each) {
        const auto* const linked = std::get_if<flat::LinkedMesh>(&each.shape);
        const flat::Attachment* const source = linked == nullptr ? nullptr : setup.attachment(linked->source);
        return source != nullptr && std::get<flat::Mesh>(source->shape).binds.empty() && (each.slot == slot) != (source->slot == slot);
    };
    const auto found = std::ranges::find_if(setup.attachments, across);
    return found == setup.attachments.end() ? nullptr : &*found;
}

/**
 * The shift of a joint, or null for one that has none.
 **/
const Shift* shiftOf(const std::vector<Shift>& shifts, std::int64_t joint) {
    const auto found = std::ranges::find(shifts, joint, &Shift::from);
    return found == shifts.end() ? nullptr : &*found;
}

/**
 * Give each bind to the joint that is followed afterwards.
 * @return each bind that stays where another came to its joint, with the one that came, which is
 *         gone
 **/
template <typename Bind>
std::vector<std::pair<Bind, Bind>> follow(const std::vector<Shift>& shifts, std::vector<Bind>* binds) {
    std::vector<std::pair<Bind, Bind>> twice;
    std::vector<Bind> made;
    // one that stays on its joint is kept before one that comes to it
    for (const bool comes : { false, true }) {
        for (const Bind& bind : *binds) {
            const Shift* const shift = shiftOf(shifts, bind.joint);
            if ((shift != nullptr && shift->to != shift->from) != comes) {
                continue;
            }
            Bind given = bind;
            if (shift != nullptr) {
                given.joint = shift->to;
                given.matrix = shift->by * bind.matrix;
            }
            const auto held = std::ranges::find(made, given.joint, &Bind::joint);
            if (held == made.end()) {
                made.push_back(given);
            } else {
                twice.emplace_back(*held, bind);
            }
        }
    }
    *binds = std::move(made);
    return twice;
}

/**
 * A copy of a geometry whose groups have taken the weights of others.
 * @param merged each group that takes weights, and the one it takes them of
 **/
boost::shared_ptr<v3d::brep::BRep> merge(const v3d::brep::BRep& geometry, const std::vector<Merged>& merged) {
    namespace weight = v3d::brep::weight;
    boost::shared_ptr<v3d::brep::BRep> made = boost::make_shared<v3d::brep::BRep>(geometry);
    for (const auto& [into, from] : merged) {
        const std::optional<v3d::brep::Index> taking = weight::groupNamed(*made, into);
        const std::optional<v3d::brep::Index> given = weight::groupNamed(*made, from);
        if (!taking || !given) {
            continue;
        }
        for (v3d::brep::Index point = 0; point < made->vertexCount(); point++) {
            const float share = weight::weightOf(*made, point, *given);
            if (share > 0.0F) {
                std::ignore = weight::add(*made, { point }, *taking, share, {});
                std::ignore = weight::set(*made, { point }, *given, 0.0F, {});
            }
        }
    }
    return made;
}

/**
 * Give what an attachment is bound to the joints that are followed afterwards.
 **/
void follow(const std::vector<Shift>& shifts, flat::Attachment* attachment) {
    if (auto* const path = std::get_if<flat::outline::Path>(&attachment->shape)) {
        std::ignore = follow(shifts, &path->binds);
        for (std::vector<flat::outline::Path::Influence>& control : path->influences) {
            std::vector<flat::outline::Path::Influence> made;
            for (flat::outline::Path::Influence each : control) {
                const Shift* const shift = shiftOf(shifts, each.joint);
                each.joint = shift == nullptr ? each.joint : shift->to;
                const auto held = std::ranges::find(made, each.joint, &flat::outline::Path::Influence::joint);
                if (held == made.end()) {
                    made.push_back(each);
                } else {
                    held->weight += each.weight;
                }
            }
            control = made;
        }
        return;
    }
    std::vector<Merged> merged;
    std::visit([&shifts, &merged](auto& shape) {
        if constexpr (requires { shape.binds.front().group; }) {
            for (const auto& [held, given] : follow(shifts, &shape.binds)) {
                merged.emplace_back(held.group, given.group);
            }
        }
    }, attachment->shape);
    if (!merged.empty()) {
        attachment->geometry(merge(*attachment->geometry(), merged));
    }
}

/**
 * Bind each mesh that gives up a joint to the joint that is followed afterwards, where a weld holds
 * it to a mesh that is bound to that one. The two then follow it from one place, and the seam stays
 * closed though the joints are posed. The new group has no weight yet.
 **/
void bindAsJoined(const std::vector<Shift>& shifts, flat::Setup* setup) {
    const flat::Setup before = *setup;
    for (flat::Attachment& each : setup->attachments) {
        auto* const mesh = std::get_if<flat::Mesh>(&each.shape);
        if (mesh == nullptr) {
            continue;
        }
        const auto has = [](const flat::Mesh& held, std::int64_t joint) { return std::ranges::find(held.binds, joint, &flat::Mesh::Bind::joint); };
        for (const Shift& shift : shifts) {
            if (shift.to == shift.from || has(*mesh, shift.from) == mesh->binds.end() || has(*mesh, shift.to) != mesh->binds.end()) {
                continue;
            }
            for (const mesh::Joined& other : mesh::joined(before, each.id)) {
                const auto& held = std::get<flat::Mesh>(before.attachment(other.attachment)->shape);
                const auto bind = has(held, shift.to);
                if (bind == held.binds.end()) {
                    continue;
                }
                const boost::shared_ptr<v3d::brep::BRep> geometry = boost::make_shared<v3d::brep::BRep>(*mesh->geometry);
                const std::unordered_set<std::string> taken(geometry->groups().begin(), geometry->groups().end());
                const std::string group = scene::Scene::unused(bind->group, taken);
                if (v3d::brep::weight::addGroup(*geometry, group)) {
                    mesh->geometry = geometry;
                    mesh->binds.push_back({ .group = group, .joint = shift.to, .matrix = bind->matrix * flat::undone(other.to) });
                }
                break;
            }
        }
    }
}

};  // namespace

/**
 **/
std::expected<bool, v3d::type::Failure> carry(flat::Setup* setup, std::int64_t slot, const glm::mat3& by) {
    if (const flat::Attachment* const linked = linkedAcross(*setup, slot)) {
        return v3d::type::fail("its parts cannot stay where they are, since the mesh " + linked->name + " is linked to one of another slot and is not bound");
    }
    bool exact = true;
    for (flat::Attachment& each : setup->attachments) {
        if (each.slot != slot) {
            continue;
        }
        exact = std::visit([&by](auto& shape) { return carried(by, &shape); }, each.shape) && exact;
        flat::outline::moveAll(&each, [&by](std::size_t /*control*/, const glm::vec2& point) { return glm::vec2(by * glm::vec3(point, 1.0F)); });
    }
    return exact;
}

/**
 **/
std::expected<bool, v3d::type::Failure> carry(flat::Setup* setup, const std::vector<Shift>& shifts) {
    bindAsJoined(shifts, setup);
    bool exact = true;
    for (flat::Slot& slot : setup->slots) {
        const Shift* const shift = shiftOf(shifts, slot.joint);
        if (shift == nullptr) {
            continue;
        }
        const std::expected<bool, v3d::type::Failure> kept = carry(setup, slot.id, shift->by);
        if (!kept) {
            return kept;
        }
        exact = *kept && exact;
        slot.joint = shift->to;
    }
    for (flat::Attachment& each : setup->attachments) {
        follow(shifts, &each);
    }
    return exact;
}

};  // namespace v3d::editor::command::figure::bone
