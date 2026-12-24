/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Edit.h"

#include <api/brep/Assign.h>
#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/HalfEdge.h>
#include <api/brep/Index.h>
#include <api/brep/weight/internal/Editor.h>
#include <api/type/Failure.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <expected>
#include <functional>
#include <optional>
#include <vector>

#include "Influence.h"
#include "Lists.h"

namespace v3d::brep::weight {

namespace {

/**
 * Change each point's list with a function of the editor and the list as it stands.
 **/
template <typename Change>
Assigned each(std::expected<internal::Editor, v3d::type::Failure> editor, const Change& change) {
    if (!editor) {
        return std::unexpected(editor.error());
    }
    std::vector<Influences> made;
    made.reserve(editor->points().size());
    for (const Index point : editor->points()) {
        made.push_back(change(*editor, editor->held(point)));
    }
    return editor->write(made);
}

/**
 * Change the weight of one group in each point's list, with a function of the weight, which is 0
 * for a point not in the group.
 **/
template <typename Change>
Assigned eachWeight(BRep* mesh, const std::vector<Index>& points, Index group, const std::vector<Index>& locked, const Change& change) {
    const std::expected<internal::Editor, v3d::type::Failure> editor = internal::Editor::of(mesh, points, locked);
    const std::expected<void, v3d::type::Failure> free = editor.and_then([group](const internal::Editor& checked) { return checked.changeable(group); });
    if (!free) {
        return std::unexpected(free.error());
    }
    return each(editor, [group, &change](const internal::Editor& /*editor*/, const Influences& held) {
        Influences made = held;
        const auto at = std::ranges::lower_bound(made, group, std::ranges::less{}, &Influence::group);
        const bool inside = at != made.end() && at->group == group;
        const float weight = std::clamp(change(inside ? at->weight : 0.0F), 0.0F, 1.0F);
        if (inside && weight > 0.0F) {
            at->weight = weight;
        } else if (inside) {
            made.erase(at);
        } else if (weight > 0.0F) {
            made.insert(at, Influence{ .group = group, .weight = weight });
        }
        return made;
    });
}

/**
 * The points an edge joins to each of some points.
 *
 * @return a list for every vertex of the mesh, empty for one that is not among the points
 **/
std::vector<std::vector<Index>> neighbours(const BRep& mesh, const std::vector<Index>& points) {
    std::vector<bool> chosen(mesh.vertexCount(), false);
    for (const Index point : points) {
        chosen[point] = true;
    }
    std::vector<std::vector<Index>> beside(mesh.vertexCount());
    std::vector<bool> seen(mesh.fullEdgeCount(), false);
    for (Index edge = 0; edge < mesh.edgeCount(); edge++) {
        // the next half edge in a loop starts at the vertex this one ends at
        const HalfEdge* next = mesh.edge(mesh.edge(edge)->next());
        if (next == nullptr || seen[next->fullEdge()]) {
            continue;
        }
        seen[next->fullEdge()] = true;
        const Index from = mesh.edge(edge)->vertex();
        const Index to = next->vertex();
        if (chosen[from]) {
            beside[from].push_back(to);
        }
        if (chosen[to]) {
            beside[to].push_back(from);
        }
    }
    return beside;
}

};  // namespace

/**
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the point, then the group it may be in
float weightOf(const BRep& mesh, Index point, Index group) {
    const std::vector<Influences>* lists = mesh.attributes().values<Influences>(Attributes::WEIGHTS);
    if (lists == nullptr || point >= lists->size()) {
        return 0.0F;
    }
    const Influences& held = (*lists)[point];
    const auto at = std::ranges::lower_bound(held, group, std::ranges::less{}, &Influence::group);
    return at != held.end() && at->group == group ? at->weight : 0.0F;
}

/**
 **/
Assigned set(BRep& mesh, const std::vector<Index>& points, Index group, float weight, const std::vector<Index>& locked) {
    if (std::isnan(weight)) {
        return v3d::type::fail("a weight has to be a number");
    }
    return eachWeight(&mesh, points, group, locked, [weight](float /*held*/) { return weight; });
}

/**
 **/
Assigned add(BRep& mesh, const std::vector<Index>& points, Index group, float amount, const std::vector<Index>& locked) {
    if (std::isnan(amount)) {
        return v3d::type::fail("a weight has to be a number");
    }
    return eachWeight(&mesh, points, group, locked, [amount](float held) { return held + amount; });
}

/**
 **/
Assigned scale(BRep& mesh, const std::vector<Index>& points, Index group, float factor, const std::vector<Index>& locked) {
    if (!std::isfinite(factor) || factor < 0.0F) {
        return v3d::type::fail("weights are scaled by a number that is not negative");
    }
    return eachWeight(&mesh, points, group, locked, [factor](float held) { return held * factor; });
}

/**
 **/
Assigned normalize(BRep& mesh, const std::vector<Index>& points, const std::vector<Index>& locked) {
    return each(internal::Editor::of(&mesh, points, locked), [](const internal::Editor& editor, const Influences& held) {
        float kept = 0.0F;
        float free = 0.0F;
        for (const Influence& influence : held) {
            (editor.isLocked(influence.group) ? kept : free) += influence.weight;
        }
        if (free <= 0.0F || std::abs(kept + free - 1.0F) <= WHOLE_TOLERANCE) {
            return held;
        }
        const float left = 1.0F - kept;
        Influences made;
        for (const Influence& influence : held) {
            if (editor.isLocked(influence.group)) {
                made.push_back(influence);
            } else if (const float weight = left > WHOLE_TOLERANCE ? influence.weight / free * left : 0.0F; weight > 0.0F) {
                made.push_back({ .group = influence.group, .weight = std::min(weight, 1.0F) });
            }
        }
        return made;
    });
}

/**
 **/
Assigned limit(BRep& mesh, const std::vector<Index>& points, std::size_t count, const std::vector<Index>& locked) {
    if (count == 0) {
        return v3d::type::fail("a point keeps at least one influence");
    }
    return each(internal::Editor::of(&mesh, points, locked), [count](const internal::Editor& editor, const Influences& held) {
        Influences free;
        for (const Influence& influence : held) {
            if (!editor.isLocked(influence.group)) {
                free.push_back(influence);
            }
        }
        const std::size_t staying = held.size() - free.size();
        return editor.merged(held, largest(free, count - std::min(count, staying)), std::nullopt);
    });
}

/**
 **/
Assigned prune(BRep& mesh, const std::vector<Index>& points, float below, const std::vector<Index>& locked) {
    if (std::isnan(below)) {
        return v3d::type::fail("a weight has to be a number");
    }
    return each(internal::Editor::of(&mesh, points, locked), [below](const internal::Editor& editor, const Influences& held) {
        Influences made = held;
        std::erase_if(made, [&editor, below](const Influence& influence) { return influence.weight < below && !editor.isLocked(influence.group); });
        return made;
    });
}

/**
 **/
Assigned smooth(BRep& mesh, const std::vector<Index>& points, const std::optional<Index>& group, float strength,
    const std::vector<Index>& locked) {
    if (std::isnan(strength) || strength < 0.0F || strength > 1.0F) {
        return v3d::type::fail("weights are smoothed by a strength from 0 to 1");
    }
    std::expected<internal::Editor, v3d::type::Failure> editor = internal::Editor::of(&mesh, points, locked);
    if (!editor) {
        return std::unexpected(editor.error());
    }
    if (group) {
        if (const auto free = editor->changeable(*group); !free) {
            return std::unexpected(free.error());
        }
    }
    const std::vector<Influences>* lists = mesh.attributes().values<Influences>(Attributes::WEIGHTS);
    if (lists == nullptr) {
        return false;
    }
    const std::vector<std::vector<Index>> beside = neighbours(mesh, points);
    std::vector<Influences> made;
    made.reserve(points.size());
    for (const Index point : points) {
        const Influences& held = (*lists)[point];
        if (beside[point].empty()) {
            made.push_back(held);
            continue;
        }
        std::vector<Attributes::Weight> from{ { .part = point, .weight = 1.0F - strength } };
        for (const Index other : beside[point]) {
            from.push_back({ .part = other, .weight = strength / static_cast<float>(beside[point].size()) });
        }
        made.push_back(editor->merged(held, mixed(*lists, from), group));
    }
    return editor->write(made);
}

};  // namespace v3d::brep::weight
