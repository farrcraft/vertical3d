/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Clips.h"

#include <api/animation/rig/Part.h>
#include <api/animation/rig/PolygonClip.h>
#include <vertical3d/src/scene/figure/Cut.h>

#include <cstddef>
#include <optional>
#include <utility>
#include <vector>

#include "Cutting.h"
#include "Frames.h"

namespace v3d::editor::scene::exchange::drawn {

namespace {

namespace rig = v3d::animation::rig;

/**
 * The clip that is open over a part.
 *
 * @return the place of its start among the parts, or nothing when none is open
 **/
std::optional<std::size_t> openOver(const std::vector<rig::Part>& parts, std::size_t part) {
    std::optional<std::size_t> open;
    for (std::size_t each = 0; each < part; each++) {
        if (parts[each].kind == rig::Part::Kind::ClipStart) {
            open = each;
        } else if (parts[each].kind == rig::Part::Kind::ClipEnd) {
            open.reset();
        }
    }
    return open;
}

};  // namespace

/**
 **/
Clips Clips::of(const Frames::Shown& shown, std::size_t part) {
    const std::optional<std::size_t> start = openOver(shown.moments.front().parts, part);
    if (!start) {
        return { .cut = figure::Cut::whole(shown.moments.front().parts[part]) };
    }
    Clips made;
    std::optional<Cutting> first;
    std::size_t from = 0;
    bool changes = false;
    for (std::size_t frame = 0; frame < shown.moments.size(); frame++) {
        const std::vector<rig::Part>& parts = shown.moments[frame].parts;
        rig::PolygonClip clip;
        // a polygon that is refused leaves the parts uncut, as the views do
        clip.set(parts[*start].positions, parts[*start].outside ? rig::PolygonClip::Keep::Outside : rig::PolygonClip::Keep::Inside);
        Cutting cutting = Cutting::of(parts[part], parts[*start].positions, clip, shown.extent);
        if (first) {
            changes = changes || !first->same(cutting, shown.extent);
        } else if (cutting.holds(Cutting::State::Some) || cutting.holds(Cutting::State::Whole)) {
            made.cut = clip.active() ? figure::Cut::of(parts[part], clip) : figure::Cut::whole(parts[part]);
            first = std::move(cutting);
            from = frame;
        } else {
            changes = changes || cutting.holds(Cutting::State::None);
        }
    }
    if (first && changes) {
        made.held = from;
    }
    if (first && !first->holds(Cutting::State::Some) && !first->holds(Cutting::State::None)) {
        // a concave clip can split a triangle that it leaves whole
        made.cut = figure::Cut::whole(shown.moments.front().parts[part]);
    }
    return made;
}

};  // namespace v3d::editor::scene::exchange::drawn
