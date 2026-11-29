/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Painter.h"

#include "Chevron.h"
#include "Plate.h"
#include "Shadow.h"

#include <api/render/realtime/canvas/Canvas.h>
#include <api/ui/input/LineEdit.h>
#include <api/ui/paint/Dressing.h>
#include <api/ui/paint/Text.h>
#include <api/ui/paint/Type.h>

#include <algorithm>
#include <cmath>

namespace v3d::ui::paint {

namespace {

/**
 * How many segments one rounded corner is approximated with. A corner is a small arc and a
 * handful of triangles is enough of one; the cost is per box per frame.
 **/
const unsigned int cornerSides = 6;

/**
 * A quarter turn, which each corner of a rounded box sweeps.
 **/
const float quarterTurn = 1.5707963267948966F;

/**
 * The angles the arcs of a rounded box's corners start from. The corner at the largest x and
 * y starts at no turn, and each corner after it, going round, starts a quarter turn later.
 **/
const float noTurn = 0.0F;
const float halfTurn = quarterTurn * 2.0F;
const float threeQuarterTurn = quarterTurn * 3.0F;

/**
 * How many bands a shadow's fade is drawn in. Each blends in a straight line, and three are
 * enough to follow the curve without a visible step.
 **/
const unsigned int fadeBands = 3;

/**
 * How thick a drop mark's strokes are, as a fraction of its width.
 **/
const float dropStroke = 0.26F;

/**
 * How wide the fade is that smooths a curved or slanted edge, in pixels, centred on the edge.
 * A pixel's worth makes the edge read as smooth without blurring it. A straight edge along an
 * axis is left hard.
 **/
const float smoothing = 1.0F;

/**
 * How much of a shadow's colour is left at a share of the way out across its fade. All of it is
 * left at the box's edge and none at the far end, and it falls fastest in the middle. It is half
 * a turn of a cosine, lifted to run from one down to zero.
 **/
float fade(float share) noexcept {
    return 0.5F + (0.5F * std::cos(halfTurn * share));
}

/**
 * A rectangle between two corners in any order, and nothing at all when they make no box.
 **/
void box(v3d::render::realtime::canvas::Canvas* canvas, const glm::vec2& first, const glm::vec2& second,
    const glm::vec4& colour) {
    const glm::vec2 low(std::min(first.x, second.x), std::min(first.y, second.y));
    const glm::vec2 high(std::max(first.x, second.x), std::max(first.y, second.y));
    if (high.x > low.x && high.y > low.y) {
        canvas->rect(low, high, colour);
    }
}

/**
 * One corner of an outline: the band that turns through it, and the square left over when
 * the outline is thicker than the corner is round.
 *
 * @param corner the box's corner, which the square runs inwards from
 * @param towards which way inwards is, each component 1 or -1
 * @param start where the quarter turn begins, as arc() takes it
 **/
void turn(v3d::render::realtime::canvas::Canvas* canvas, const glm::vec2& corner, const glm::vec2& towards,
    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - a radius, a width, then an angle
    float radius, float width, float start, const glm::vec4& colour) {
    const glm::vec2 centre = corner + towards * radius;
    const glm::vec4 clear(colour.r, colour.g, colour.b, 0.0F);
    const auto band = [&](float from, float to, const glm::vec4& in, const glm::vec4& out) {
        if (to > from) {
            canvas->ring({.centre = centre, .outer = to, .inner = from, .sides = cornerSides, .start = start, .sweep = quarterTurn},
                {.inner = in, .outer = out});
        }
    };
    // each curved edge fades across the smoothing, centred on it. A band thinner than that has
    // no solid core, and fades out both ways from its middle. An inner edge with no hole inside
    // it has nothing to fade into
    const float half = smoothing * 0.5F;
    const float inner = radius - width;
    const float middle = radius - (width * 0.5F);
    const float solid = inner > 0.0F ? std::min(inner + half, middle) : 0.0F;
    const float outer = std::max(radius - half, middle);
    if (inner > 0.0F) {
        band(std::max(0.0F, inner - half), solid, clear, colour);
    }
    band(solid, outer, colour, colour);
    band(outer, radius + half, colour, clear);
    // the turn fills a square of the radius. An outline thicker than that leaves the rest
    // of a square of its own width, and two rectangles beside the turn fill it
    if (width <= radius) {
        return;
    }
    box(canvas, corner + glm::vec2(towards.x * radius, 0.0F), corner + towards * width, colour);
    box(canvas, corner + glm::vec2(0.0F, towards.y * radius),
        corner + glm::vec2(towards.x * radius, towards.y * width), colour);
}

/**
 * Fill a box with rounded corners, each corner's curved edge smoothed or left hard.
 **/
void fill(v3d::render::realtime::canvas::Canvas* canvas, const glm::vec2& min, const glm::vec2& max,
    float radius, const glm::vec4& colour, bool smooth) {
    const glm::vec2 size = max - min;
    if (canvas == nullptr || size.x <= 0.0F || size.y <= 0.0F || colour.a <= 0.0F) {
        return;
    }
    // a radius past half the shorter side would fold the box over itself
    const float corner = std::min(radius, std::min(size.x, size.y) * 0.5F);
    if (corner <= 0.0F) {
        canvas->rect(min, max, colour);
        return;
    }

    // three bands and four wedges, none of them overlapping. A box is usually drawn with an
    // alpha, and anything drawn twice under one would show
    canvas->rect(glm::vec2(min.x + corner, min.y), glm::vec2(max.x - corner, max.y), colour);
    canvas->rect(glm::vec2(min.x, min.y + corner), glm::vec2(min.x + corner, max.y - corner), colour);
    canvas->rect(glm::vec2(max.x - corner, min.y + corner), glm::vec2(max.x, max.y - corner), colour);

    // a smoothed corner is solid to half the smoothing inside its rounding, and fades to nothing
    // half the smoothing outside it
    const float half = smooth ? std::min(smoothing * 0.5F, corner) : 0.0F;
    const glm::vec4 clear(colour.r, colour.g, colour.b, 0.0F);
    const auto wedge = [&](const glm::vec2& centre, float start) {
        canvas->arc({.centre = centre, .radius = corner - half, .sides = cornerSides, .start = start, .sweep = quarterTurn}, colour);
        if (half > 0.0F) {
            canvas->ring({.centre = centre, .outer = corner + half, .inner = corner - half, .sides = cornerSides, .start = start, .sweep = quarterTurn},
                {.inner = colour, .outer = clear});
        }
    };
    wedge(glm::vec2(min.x + corner, min.y + corner), halfTurn);
    wedge(glm::vec2(max.x - corner, min.y + corner), threeQuarterTurn);
    wedge(glm::vec2(max.x - corner, max.y - corner), noTurn);
    wedge(glm::vec2(min.x + corner, max.y - corner), quarterTurn);
}

};  // namespace

void fillBox(v3d::render::realtime::canvas::Canvas* canvas, const glm::vec2& min, const glm::vec2& max,
    float radius, const glm::vec4& colour) {
    fill(canvas, min, max, radius, colour, true);
}

void strokeBox(v3d::render::realtime::canvas::Canvas* canvas, const glm::vec2& min, const glm::vec2& max,
    float radius, float width, const glm::vec4& colour) {
    const glm::vec2 size = max - min;
    if (canvas == nullptr || size.x <= 0.0F || size.y <= 0.0F || width <= 0.0F || colour.a <= 0.0F) {
        return;
    }
    // an outline half the shorter side thick is the whole box, and neither it nor the
    // radius may pass that without folding the box over itself
    const float half = std::min(size.x, size.y) * 0.5F;
    const float corner = std::min(radius, half);
    const float thickness = std::min(width, half);

    if (corner <= 0.0F) {
        // a square outline is four runs, with each corner taken by the run above or below
        // it rather than by a turn of its own
        box(canvas, min, glm::vec2(max.x, min.y + thickness), colour);
        box(canvas, glm::vec2(min.x, max.y - thickness), max, colour);
        box(canvas, glm::vec2(min.x, min.y + thickness), glm::vec2(min.x + thickness, max.y - thickness), colour);
        box(canvas, glm::vec2(max.x - thickness, min.y + thickness), glm::vec2(max.x, max.y - thickness), colour);
        return;
    }

    // how far in from each corner the straight runs start, which is the corner's own
    // square or the outline's width where that is wider
    const float taken = std::max(corner, thickness);

    box(canvas, glm::vec2(min.x + taken, min.y), glm::vec2(max.x - taken, min.y + thickness), colour);
    box(canvas, glm::vec2(min.x + taken, max.y - thickness), glm::vec2(max.x - taken, max.y), colour);
    box(canvas, glm::vec2(min.x, min.y + taken), glm::vec2(min.x + thickness, max.y - taken), colour);
    box(canvas, glm::vec2(max.x - thickness, min.y + taken), glm::vec2(max.x, max.y - taken), colour);

    turn(canvas, min, glm::vec2(1.0F, 1.0F), corner, thickness, halfTurn, colour);
    turn(canvas, glm::vec2(max.x, min.y), glm::vec2(-1.0F, 1.0F), corner, thickness, threeQuarterTurn, colour);
    turn(canvas, max, glm::vec2(-1.0F, -1.0F), corner, thickness, noTurn, colour);
    turn(canvas, glm::vec2(min.x, max.y), glm::vec2(1.0F, -1.0F), corner, thickness, quarterTurn, colour);
}

void plateBox(v3d::render::realtime::canvas::Canvas* canvas, const glm::vec2& min, const glm::vec2& max,
    float radius, float width, const Plate& colours) {
    const glm::vec4& inside = colours.inside;
    const glm::vec4& outline = colours.outline;
    if (width <= 0.0F || outline.a <= 0.0F) {
        fillBox(canvas, min, max, radius, inside);
        return;
    }
    strokeBox(canvas, min, max, radius, width, outline);
    const glm::vec2 inset(width, width);
    fillBox(canvas, min + inset, max - inset, std::max(0.0F, radius - width), inside);
}

void shadowBox(v3d::render::realtime::canvas::Canvas* canvas, const glm::vec2& min, const glm::vec2& max,
    const Shadow& shadow) {
    const float width = shadow.reach;
    const glm::vec4& colour = shadow.colour;
    const glm::vec2 size = max - min;
    if (canvas == nullptr || size.x <= 0.0F || size.y <= 0.0F || colour.a <= 0.0F) {
        return;
    }
    const float corner = std::max(0.0F, std::min(shadow.radius, std::min(size.x, size.y) * 0.5F));
    if (width <= 0.0F) {
        fillBox(canvas, min, max, corner, colour);
        return;
    }
    // the fade starts at the box's edge, so the box under it is left hard
    fill(canvas, min, max, corner, colour, false);

    // each band runs from near to far past the box's edge. The straight runs stop where the
    // corners' squares start, and the corners turn about the box's own corner centres, so no
    // two pieces overlap
    for (unsigned int band = 0; band < fadeBands; band++) {
        const float from = static_cast<float>(band) / static_cast<float>(fadeBands);
        const float to = static_cast<float>(band + 1) / static_cast<float>(fadeBands);
        const float near = width * from;
        const float far = width * to;
        const glm::vec4 in(colour.r, colour.g, colour.b, colour.a * fade(from));
        const glm::vec4 out(colour.r, colour.g, colour.b, colour.a * fade(to));

        if (size.x > corner * 2.0F) {
            canvas->rect(glm::vec2(min.x + corner, min.y - far), glm::vec2(max.x - corner, min.y - near),
                {.topLeft = out, .topRight = out, .bottomRight = in, .bottomLeft = in});
            canvas->rect(glm::vec2(min.x + corner, max.y + near), glm::vec2(max.x - corner, max.y + far),
                {.topLeft = in, .topRight = in, .bottomRight = out, .bottomLeft = out});
        }
        if (size.y > corner * 2.0F) {
            canvas->rect(glm::vec2(min.x - far, min.y + corner), glm::vec2(min.x - near, max.y - corner),
                {.topLeft = out, .topRight = in, .bottomRight = in, .bottomLeft = out});
            canvas->rect(glm::vec2(max.x + near, min.y + corner), glm::vec2(max.x + far, max.y - corner),
                {.topLeft = in, .topRight = out, .bottomRight = out, .bottomLeft = in});
        }

        const auto bend = [&](const glm::vec2& centre, float start) {
            canvas->ring({.centre = centre, .outer = corner + far, .inner = corner + near, .sides = cornerSides, .start = start, .sweep = quarterTurn},
                {.inner = in, .outer = out});
        };
        bend(glm::vec2(min.x + corner, min.y + corner), halfTurn);
        bend(glm::vec2(max.x - corner, min.y + corner), threeQuarterTurn);
        bend(glm::vec2(max.x - corner, max.y - corner), noTurn);
        bend(glm::vec2(min.x + corner, max.y - corner), quarterTurn);
    }
}

void dropMark(v3d::render::realtime::canvas::Canvas* canvas, const glm::vec2& centre, float width, const glm::vec4& colour) {
    if (canvas == nullptr) {
        return;
    }
    const float half = width * 0.5F;
    const float stroke = std::max(width * dropStroke, 1.0F);
    const glm::vec2 tip(centre.x, centre.y + (half * 0.5F));
    chevron(canvas, {.from = glm::vec2(centre.x - half, centre.y - (half * 0.5F)), .tip = tip,
        .to = glm::vec2(centre.x + half, centre.y - (half * 0.5F)), .width = stroke}, colour);
}

void chevron(v3d::render::realtime::canvas::Canvas* canvas, const Chevron& shape, const glm::vec4& colour) {
    if (canvas == nullptr) {
        return;
    }
    const glm::vec2 first = shape.tip - shape.from;
    const glm::vec2 second = shape.to - shape.tip;
    const float firstLength = std::hypot(first.x, first.y);
    const float secondLength = std::hypot(second.x, second.y);
    if (firstLength <= 0.0F || secondLength <= 0.0F) {
        return;
    }
    const glm::vec2 into = first / firstLength;
    const glm::vec2 out = second / secondLength;
    // each stroke runs on past the tip until its outer edge meets the other's, so the outside of
    // the bend is a point rather than a notch. Half the width, by the tangent of half the turn
    const float cross = std::abs((into.x * out.y) - (into.y * out.x));
    const float along = (into.x * out.x) + (into.y * out.y);
    const float mitre = along > -1.0F ? shape.width * 0.5F * cross / (1.0F + along) : 0.0F;
    canvas->segment({.from = shape.from, .to = shape.tip + (into * mitre), .width = shape.width, .feather = smoothing}, colour);
    canvas->segment({.from = shape.tip - (out * mitre), .to = shape.to, .width = shape.width, .feather = smoothing}, colour);
}

float drawLine(v3d::render::realtime::canvas::Canvas* canvas, const Type& type, const input::LineEdit::Layout& laid,
    const glm::vec2& min, const glm::vec2& max, const Dressing& dress, const glm::vec4& text, bool caret) {
    const float room = std::max(max.x - min.x, 0.0F);
    const glm::vec2 pen(min.x - std::max(laid.caret - room, 0.0F), baseline(min.y, max.y - min.y, dress.lineHeight));
    if (canvas == nullptr) {
        return pen.x;
    }
    // the highlight goes behind the line, which is drawn whole in one colour
    for (const glm::vec2& run : laid.selected) {
        fillBox(canvas, glm::vec2(pen.x + run.x, min.y), glm::vec2(pen.x + run.y, max.y), 0.0F, dress.highlight);
    }
    type.draw(canvas, laid.text, pen, text);
    const float stem = std::max(dress.borderWidth, 1.0F);
    for (const glm::vec2& run : laid.composed) {
        canvas->rect(glm::vec2(pen.x + run.x, pen.y + stem), glm::vec2(pen.x + run.y, pen.y + (stem * 2.0F)), text);
    }
    if (caret) {
        canvas->rect(glm::vec2(pen.x + laid.caret, min.y), glm::vec2(pen.x + laid.caret + stem, max.y), dress.caret);
    }
    return pen.x;
}

bool inside(const glm::vec2& min, const glm::vec2& max, const glm::vec2& point) noexcept {
    return point.x >= min.x && point.y >= min.y && point.x < max.x && point.y < max.y;
}

};  // namespace v3d::ui::paint
