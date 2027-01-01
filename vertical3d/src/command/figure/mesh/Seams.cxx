/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Seams.h"

#include "Sewing.h"

#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/type/Failure.h>
#include <vertical3d/src/command/figure/mesh/Freed.h>
#include <vertical3d/src/command/figure/mesh/Seam.h>
#include <vertical3d/src/document/Counted.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Binds.h>
#include <vertical3d/src/scene/item/flat/Mesh.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/flat/Slot.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <limits>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/mat3x3.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::command::figure::mesh {

namespace {

namespace brep = v3d::brep;
namespace flat = scene::item::flat;
using brep::Index;

/**
 * How far apart two joints may put a point and still agree, as a share of the mesh's longest side.
 * It allows for the rounding of the binds.
 **/
constexpr float SAME_POSE = 1.0e-3F;

/**
 * The corners of the box round a mesh's points, the lowest and the highest.
 **/
using Box = std::array<glm::vec2, 2>;

Box boxOf(const brep::BRep& geometry) {
    Box box{ glm::vec2(std::numeric_limits<float>::max()), glm::vec2(std::numeric_limits<float>::lowest()) };
    for (Index point = 0; point < geometry.vertexCount(); point++) {
        const glm::vec2 at(geometry.vertex(point)->point());
        box = { glm::min(box[0], at), glm::max(box[1], at) };
    }
    return box;
}

float sideOf(const Box& box) {
    const glm::vec2 size = box[1] - box[0];
    return std::max(size.x, size.y);
}

glm::vec2 moved(const glm::mat3& by, const glm::vec2& point) {
    return { by * glm::vec3(point, 1.0F) };
}

/**
 * The mesh an attachment of a setup is, or null when it is none.
 **/
const flat::Mesh* meshOf(const flat::Setup& setup, std::int64_t id) {
    const flat::Attachment* const held = setup.attachment(id);
    return held == nullptr ? nullptr : std::get_if<flat::Mesh>(&held->shape);
}

/**
 * Whether two setups give a mesh the same points, weights, binds and welds.
 **/
bool sameMesh(const flat::Setup& before, const flat::Setup& after, std::int64_t id) {
    const flat::Mesh* const was = meshOf(before, id);
    const flat::Mesh* const is = meshOf(after, id);
    return was != nullptr && is != nullptr && was->geometry == is->geometry && was->binds == is->binds && was->welds == is->welds;
}

/**
 * The sources of a mesh's welds that hold a point of it.
 **/
std::set<std::int64_t> holding(const flat::Setup& setup, std::int64_t id) {
    std::set<std::int64_t> sources;
    if (const flat::Mesh* const mesh = meshOf(setup, id)) {
        flat::Mesh sewn = *mesh;
        for (const Seam& seam : sew(setup, &sewn).value_or(std::vector<Seam>())) {
            if (!seam.held.empty()) {
                sources.insert(seam.source);
            }
        }
    }
    return sources;
}

/**
 * What to say of a mesh that its welds were applied to.
 *
 * @param before what the figure held before the change
 * @param bound how many joints it was bound to before its welds were applied
 **/
std::string told(const flat::Setup& before, const flat::Attachment& attachment, const flat::Setup& setup, const std::vector<Seam>& seams, std::size_t bound) {
    const flat::Mesh& mesh = std::get<flat::Mesh>(attachment.shape);
    std::string said;
    if (mesh.binds.size() > bound) {
        said += ". Bound " + attachment.name + " to " + document::counted(mesh.binds.size() - bound, "more joint", "more joints") + " of what it is welded to";
    }
    const auto idle = [](const Seam& seam) { return seam.held.empty(); };
    if (std::ranges::none_of(seams, idle)) {
        return said;
    }
    const std::set<std::int64_t> held = holding(before, attachment.id);
    for (const Seam& seam : seams) {
        if (idle(seam) && held.contains(seam.source)) {
            said += ". The weld of " + attachment.name + " to " + inSlot(setup, *setup.attachment(seam.source)) + " holds no point now, since " +
                (seam.loose.empty() ? "no point is within its distance that another weld does not hold" : seam.loose);
        }
    }
    return said;
}

};  // namespace

/**
 **/
std::string inSlot(const flat::Setup& setup, const flat::Attachment& attachment) {
    return attachment.name + " of the slot " + setup.slot(attachment.slot)->name;
}

/**
 **/
float longestSide(const flat::Mesh& mesh) {
    return sideOf(boxOf(*mesh.geometry));
}

/**
 **/
std::expected<glm::mat3, v3d::type::Failure> toSource(const flat::Mesh& mesh, const flat::Mesh& source) {
    const Box box = boxOf(*mesh.geometry);
    const float same = SAME_POSE * sideOf(box);
    std::optional<glm::mat3> found;
    for (const flat::Mesh::Bind& bind : mesh.binds) {
        const auto other = std::ranges::find(source.binds, bind.joint, &flat::Mesh::Bind::joint);
        if (other == source.binds.end()) {
            continue;
        }
        const glm::mat3 to = flat::undone(other->matrix) * bind.matrix;
        if (!found) {
            found = to;
            continue;
        }
        // the distance is measured among the points of the mesh, so the two are brought back there
        const glm::mat3 between = flat::undone(*found) * to;
        for (const glm::vec2& corner : { box[0], glm::vec2(box[1].x, box[0].y), glm::vec2(box[0].x, box[1].y), box[1] }) {
            if (glm::distance(moved(between, corner), corner) > same) {
                return v3d::type::fail("they were bound at two poses. Bind both at one pose");
            }
        }
    }
    if (!found) {
        return v3d::type::fail("they are bound to no joint in common. Bind both to one joint at least, at one pose");
    }
    return *found;
}

/**
 **/
std::expected<std::vector<Seam>, v3d::type::Failure> sew(const flat::Setup& setup, flat::Mesh* mesh) {
    Sewing sewing(*mesh);
    std::vector<Seam> seams;
    for (const flat::Mesh::Weld& weld : mesh->welds) {
        std::expected<Seam, v3d::type::Failure> seam = sewing.take(weld, *meshOf(setup, weld.source));
        if (!seam) {
            return std::unexpected(seam.error());
        }
        seams.push_back(std::move(*seam));
    }
    *mesh = sewing.finished();
    return seams;
}

/**
 **/
std::expected<std::string, v3d::type::Failure> applyWelds(const flat::Setup& before, flat::Setup* setup) {
    std::string said;
    std::set<std::int64_t> done;
    using Applied = std::expected<void, v3d::type::Failure>;
    const std::function<Applied(std::int64_t)> apply = [&](std::int64_t id) -> Applied {
        const auto attachment = std::ranges::find(setup->attachments, id, &flat::Attachment::id);
        auto* const mesh = std::get_if<flat::Mesh>(&attachment->shape);
        if (mesh == nullptr || mesh->welds.empty() || !done.insert(id).second) {
            return {};
        }
        bool same = true;
        for (const flat::Mesh::Weld& weld : mesh->welds) {
            if (const Applied first = apply(weld.source); !first) {
                return first;
            }
            same = same && sameMesh(before, *setup, weld.source);
        }
        if (same && sameMesh(before, *setup, id)) {
            return {};
        }
        const std::size_t bound = mesh->binds.size();
        return sew(*setup, mesh).transform([&](const std::vector<Seam>& seams) { said += told(before, *attachment, *setup, seams, bound); });
    };
    for (const flat::Attachment& each : setup->attachments) {
        if (const Applied applied = apply(each.id); !applied) {
            return v3d::type::fail("the welds of " + inSlot(*setup, each) + " cannot be applied: " + applied.error().reason);
        }
    }
    return said;
}

/**
 **/
std::expected<Freed, v3d::type::Failure> freeOf(const flat::Setup& setup, const flat::Attachment& attachment, const std::vector<Index>& points) {
    const auto* const mesh = std::get_if<flat::Mesh>(&attachment.shape);
    if (mesh == nullptr || mesh->welds.empty()) {
        return Freed{ .points = points };
    }
    flat::Mesh sewn = *mesh;
    const std::expected<std::vector<Seam>, v3d::type::Failure> seams = sew(setup, &sewn);
    if (!seams) {
        return std::unexpected(seams.error());
    }
    Freed freed{ .points = points };
    std::string sources;
    for (const Seam& seam : *seams) {
        const std::set<Index> held(seam.held.begin(), seam.held.end());
        const std::size_t left = std::erase_if(freed.points, [&held](Index point) { return held.contains(point); });
        if (left > 0) {
            sources += (sources.empty() ? "" : " and ") + inSlot(setup, *setup.attachment(seam.source));
        }
    }
    const std::size_t left = points.size() - freed.points.size();
    if (left > 0 && freed.points.empty()) {
        return v3d::type::fail(attachment.name + " is welded to " + sources + ", which weighs " + (left == 1 ? "that point" : "those points") + " instead");
    }
    if (left > 0) {
        freed.said = ". Left out " + document::counted(left, "point", "points") + " that a weld holds, since " + sources + " weighs " + (left == 1 ? "it" : "them");
    }
    return freed;
}

};  // namespace v3d::editor::command::figure::mesh
