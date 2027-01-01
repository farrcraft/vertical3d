/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Weld.h"

#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/weight/Taken.h>
#include <api/brep/weight/Transfer.h>
#include <api/type/Failure.h>
#include <vertical3d/src/command/figure/Change.h>
#include <vertical3d/src/command/figure/Named.h>
#include <vertical3d/src/document/Counted.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/LinkedMesh.h>
#include <vertical3d/src/scene/item/flat/Mesh.h>
#include <vertical3d/src/scene/item/flat/Placement.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/flat/Slot.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <numeric>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "Seam.h"
#include "Seams.h"
#include "Source.h"

namespace v3d::editor::command::figure::mesh {

namespace {

namespace brep = v3d::brep;
namespace flat = scene::item::flat;
using Checked = std::expected<void, v3d::type::Failure>;

/**
 * The mesh an attachment is, when it can be welded to another, or why it cannot be.
 **/
std::expected<flat::Mesh*, v3d::type::Failure> weldable(const flat::Setup& setup, flat::Attachment* attachment) {
    if (const auto* const linked = std::get_if<flat::LinkedMesh>(&attachment->shape)) {
        return v3d::type::fail(attachment->name + " is linked to " + inSlot(setup, *setup.attachment(linked->source)) + ", which is welded instead");
    }
    auto* const mesh = std::get_if<flat::Mesh>(&attachment->shape);
    if (mesh == nullptr) {
        return v3d::type::fail(attachment->name + " is a " + std::string(attachment->kind()) + " and not a mesh");
    }
    return mesh;
}

/**
 * Why a mesh cannot take weights from another, or nothing when it can.
 **/
Checked joins(const flat::Setup& setup, const flat::Attachment& attachment, const flat::Attachment& source) {
    if (attachment.id == source.id) {
        return v3d::type::fail(attachment.name + " cannot be welded to itself");
    }
    if (setup.welded(source, attachment.id)) {
        return v3d::type::fail(attachment.name + " cannot be welded to " + inSlot(setup, source) + ", which takes weights from it");
    }
    const auto to = toSource(std::get<flat::Mesh>(attachment.shape), std::get<flat::Mesh>(source.shape));
    if (!to) {
        return v3d::type::fail(attachment.name + " cannot be welded to " + inSlot(setup, source) + ", since " + to.error().reason);
    }
    return {};
}

/**
 * How many points of a source lie on the outline of a mesh that is welded to it, where the mesh has
 * no point.
 **/
std::size_t missed(const flat::Mesh& sewn, const flat::Mesh& other) {
    brep::BRep beside = *other.geometry;
    std::vector<brep::Index> points(beside.vertexCount());
    std::iota(points.begin(), points.end(), brep::Index{ 0 });
    const auto to = toSource(other, sewn);
    const auto taken = to ? brep::weight::transferWithin(beside, points, *sewn.geometry, { .toSource = flat::inSpace(*to), .groups = {} }, {})
        : std::expected<brep::weight::Taken, v3d::type::Failure>();
    return taken ? taken->unpaired.size() : 0;
}

};  // namespace

/**
 **/
Change::Made weld(const Change::Subject& subject, const Named& source, const std::optional<float>& distance) {
    return Change::ofRegion(subject, {}, "weld", [&](Change::Draft* draft, const flat::Slot* /*slot*/, flat::Attachment* attachment) -> Checked {
        const std::expected<flat::Mesh*, v3d::type::Failure> mesh = weldable(draft->setup, attachment);
        if (!mesh) {
            return std::unexpected(mesh.error());
        }
        const std::expected<const flat::Attachment*, v3d::type::Failure> from = sourceOf(&draft->setup, source);
        if (!from) {
            return std::unexpected(from.error());
        }
        if (const Checked joined = joins(draft->setup, *attachment, **from); !joined) {
            return joined;
        }
        if (distance && (!std::isfinite(*distance) || *distance < 0.0F)) {
            return v3d::type::fail("a distance is a number from 0 up");
        }
        std::vector<flat::Mesh::Weld>& welds = (*mesh)->welds;
        auto held = std::ranges::find(welds, (*from)->id, &flat::Mesh::Weld::source);
        if (held == welds.end()) {
            held = welds.insert(held, { .source = (*from)->id, .distance = SHARE * longestSide(**mesh) });
        }
        held->distance = distance.value_or(held->distance);
        const float reach = held->distance;
        const auto place = static_cast<std::size_t>(held - welds.begin());
        flat::Mesh sewn = **mesh;
        return sew(draft->setup, &sewn).and_then([&](const std::vector<Seam>& seams) -> Checked {
            const Seam& seam = seams[place];
            const std::string named = inSlot(draft->setup, **from);
            if (seam.held.empty()) {
                return v3d::type::fail("no point of " + attachment->name + " that another weld does not hold is within " + std::format("{:.3g}", reach) + " of " + named);
            }
            draft->said = "welded " + attachment->name + " to " + named + ", which weighs " + document::counted(seam.held.size(), "point", "points") +
                " of it within " + std::format("{:.3g}", reach);
            const std::size_t alone = seam.unpaired.size() + missed(sewn, std::get<flat::Mesh>((*from)->shape));
            if (alone > 0) {
                draft->said += ". " + document::counted(alone, "point", "points") + " on a shared edge " + (alone == 1 ? "has" : "have") +
                    " no partner on the other mesh, so a bend can leave a thin gap there";
            }
            return {};
        });
    });
}

/**
 **/
Change::Made unweld(const Change::Subject& subject, const std::optional<Named>& source) {
    return Change::ofRegion(subject, {}, "unweld", [&](Change::Draft* draft, const flat::Slot* /*slot*/, flat::Attachment* attachment) -> Checked {
        const std::expected<flat::Mesh*, v3d::type::Failure> mesh = weldable(draft->setup, attachment);
        if (!mesh) {
            return std::unexpected(mesh.error());
        }
        std::vector<flat::Mesh::Weld>& welds = (*mesh)->welds;
        if (!source) {
            if (welds.empty()) {
                return v3d::type::fail(attachment->name + " is welded to no mesh");
            }
            std::string named;
            for (const flat::Mesh::Weld& weld : welds) {
                named += (named.empty() ? "" : " and ") + inSlot(draft->setup, *draft->setup.attachment(weld.source));
            }
            welds.clear();
            draft->said = "unwelded " + attachment->name + " from " + named + ". It keeps its weights";
            return {};
        }
        return sourceOf(&draft->setup, *source).and_then([&](const flat::Attachment* from) -> Checked {
            const std::int64_t id = from->id;
            const std::size_t taken = std::erase_if(welds, [id](const flat::Mesh::Weld& weld) { return weld.source == id; });
            if (taken == 0) {
                return v3d::type::fail(attachment->name + " is not welded to " + inSlot(draft->setup, *from));
            }
            draft->said = "unwelded " + attachment->name + " from " + inSlot(draft->setup, *from) + ". It keeps its weights";
            return {};
        });
    });
}

};  // namespace v3d::editor::command::figure::mesh
