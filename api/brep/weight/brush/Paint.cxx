/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Paint.h"

#include <api/brep/Assign.h>
#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/weight/Edit.h>
#include <api/brep/weight/Influence.h>
#include <api/brep/weight/brush/internal/Point.h>
#include <api/brep/weight/internal/Editor.h>
#include <api/brep/weight/internal/Neighbours.h>
#include <api/type/Failure.h>

#include <algorithm>
#include <expected>
#include <string>
#include <vector>

#include "Brush.h"
#include "Coat.h"
#include "Keeping.h"

#include <glm/common.hpp>

namespace v3d::brep::weight::brush {

namespace {

/**
 * Why a mesh cannot be painted as asked, or nothing.
 **/
std::expected<void, v3d::type::Failure> check(const BRep& mesh, const std::vector<Coat>& coats, const Brush& brush, const Keeping& keeping,
    const std::expected<weight::internal::Editor, v3d::type::Failure>& editor) {
    if (const auto checked = brush.check(); !checked) {
        return checked;
    }
    if (keeping.limit && *keeping.limit == 0) {
        return v3d::type::fail("a point keeps at least one influence");
    }
    if (!editor) {
        return std::unexpected(editor.error());
    }
    for (const Coat& coat : coats) {
        if (const auto free = editor->changeable(coat.group); !free) {
            return free;
        }
        if (coat.shares.size() != mesh.vertexCount()) {
            return v3d::type::fail("a stroke gives " + std::to_string(coat.shares.size()) + " shares to a mesh of " + std::to_string(mesh.vertexCount()) + " vertices");
        }
        if (std::ranges::count(coats, coat.group, &Coat::group) != 1) {
            return v3d::type::fail("weight group " + mesh.groups()[coat.group] + " is painted twice at once");
        }
    }
    return {};
}

/**
 * A point's new weight in a painted group.
 * @param beside the points an edge joins it to, which only a brush that smooths reads
 **/
float weighed(const BRep& mesh, const Brush& brush, const Coat& coat, Index point, const std::vector<Index>& beside) {
    const float held = weightOf(mesh, point, coat.group);
    const float amount = brush.strength * coat.shares[point];
    float made = held;
    switch (brush.kind) {
        case Brush::Kind::Add:
            made = held + amount;
            break;
        case Brush::Kind::Remove:
            made = held - amount;
            break;
        case Brush::Kind::Replace:
            made = held + ((brush.weight - held) * amount);
            break;
        case Brush::Kind::Smooth:
            if (!beside.empty()) {
                float total = 0.0F;
                for (const Index other : beside) {
                    total += weightOf(mesh, other, coat.group);
                }
                made = held + (((total / static_cast<float>(beside.size())) - held) * amount);
            }
            break;
    }
    return glm::clamp(made, 0.0F, 1.0F);
}

/**
 * A point with its new weight in each painted group, before the others give way.
 **/
internal::Point repainted(const BRep& mesh, const weight::internal::Editor& editor, const std::vector<Coat>& coats, const Brush& brush, Index point,
    const std::vector<Index>& beside) {
    internal::Point made;
    for (const Influence& influence : editor.held(point)) {
        if (std::ranges::find(coats, influence.group, &Coat::group) == coats.end()) {
            made.add(influence, editor.isLocked(influence.group) ? internal::Point::Part::Locked : internal::Point::Part::Other);
        }
    }
    for (const Coat& coat : coats) {
        made.add({ .group = coat.group, .weight = weighed(mesh, brush, coat, point, beside) }, internal::Point::Part::Painted);
    }
    return made;
}

};  // namespace

/**
 **/
Assigned paint(BRep& mesh, const std::vector<Coat>& coats, const Brush& brush, const Keeping& keeping) {
    std::vector<Index> points;
    for (Index point = 0; point < mesh.vertexCount(); point++) {
        const bool reached = std::ranges::any_of(coats, [point](const Coat& coat) { return point < coat.shares.size() && coat.shares[point] > 0.0F; });
        if (reached) {
            points.push_back(point);
        }
    }
    std::expected<weight::internal::Editor, v3d::type::Failure> editor = weight::internal::Editor::of(&mesh, points, keeping.locked);
    if (const auto checked = check(mesh, coats, brush, keeping, editor); !checked) {
        return std::unexpected(checked.error());
    }
    const std::vector<std::vector<Index>> beside = brush.kind == Brush::Kind::Smooth ? weight::internal::neighbours(mesh, points) : std::vector<std::vector<Index>>();
    const std::vector<Index> none;
    std::vector<Influences> made;
    made.reserve(points.size());
    for (const Index point : points) {
        const Influences& held = editor->held(point);
        const internal::Point painted = repainted(mesh, *editor, coats, brush, point, beside.empty() ? none : beside[point]);
        made.push_back(painted.changed(held) ? painted.kept(held, keeping) : held);
    }
    return editor->write(made);
}

};  // namespace v3d::brep::weight::brush
