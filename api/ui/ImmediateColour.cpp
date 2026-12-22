/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/render/realtime/canvas/Canvas.h>
#include <api/ui/Immediate.h>
#include <api/ui/immediate/Context.h>
#include <api/ui/immediate/Picker.h>
#include <api/ui/immediate/Reaction.h>
#include <api/ui/paint/Dressing.h>
#include <api/ui/paint/Painter.h>

#include <algorithm>
#include <string>

#include <glm/common.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::ui {

bool Immediate::colour(const std::string& label, glm::vec3* value, const ColourLook& look) {
    if (context_->canvas == nullptr || value == nullptr) {
        return false;
    }
    const paint::Dressing& dress = context_->dressing;
    const glm::vec2 size(context_->itemWidth(), dress.barHeight);
    const glm::vec2 min = context_->place(size);
    const glm::vec2 max = min + size;
    const Id id = context_->identify(label);

    // an edit the picker made last frame is taken now, by the call that holds the caller's colour
    immediate::Picker& picker = context_->picker;
    bool changed = false;
    if (picker.edit.id == id) {
        changed = picker.edit.colour != *value;
        *value = picker.edit.colour;
        context_->itemFinished = picker.edit.finished;
        picker.edit = immediate::Picker::Edit();
    }

    const immediate::Reaction reaction = context_->interact(id, min, max);
    if (reaction.clicked) {
        picker.wanted = id;
    }
    const bool open = picker.id == id && context_->disabled == 0;
    if (open) {
        picker.asked = true;
        picker.boxMin = min;
        picker.boxMax = max;
        picker.look = look;
        if (picker.stale || picker.colour != *value) {
            picker.colour = *value;
            picker.hsv = immediate::Picker::toHsv(*value, picker.hsv);
            picker.stale = false;
        }
    }

    paint::fillBox(context_->canvas, min, max, dress.radius, context_->eased(id, context_->face(open || reaction.held, reaction.hovered)));
    context_->label(label, min + glm::vec2(dress.padding, 0.0F), size, context_->ink(dress.secondaryText));
    // the swatch fills the right half, and never starts before the label has ended
    const float ended = label.empty() ? min.x : min.x + dress.padding + context_->measure(label) + dress.spacing;
    const float inset = dress.spacing * 0.5F;
    const glm::vec2 low(std::max(ended, label.empty() ? min.x : min.x + (size.x * 0.5F)) + inset, min.y + inset);
    const glm::vec2 high = max - glm::vec2(inset);
    if (high.x > low.x) {
        glm::vec4 shown = immediate::Context::displayed(look, *value);
        shown.a = context_->disabled > 0 ? disabledSwatch : 1.0F;
        paint::plateBox(context_->canvas, low, high, dress.radius, dress.borderWidth, {.inside = shown, .outline = dress.border});
    }
    return changed;
}

glm::vec4 immediate::Context::displayed(const Immediate::ColourLook& look, const glm::vec3& colour) {
    const glm::vec3 shown = look.shown ? look.shown(colour) : colour;
    return { glm::clamp(shown, 0.0F, 1.0F), 1.0F };
}

void Immediate::endPicker() {
    immediate::Picker& picker = context_->picker;
    // an edit nothing took belongs to a swatch that was not drawn
    picker.edit = immediate::Picker::Edit();
    if (picker.id != 0) {
        if (!picker.asked || context_->canvas == nullptr) {
            // a swatch that was not drawn this frame cannot hold a picker open
            closePicker();
        } else {
            drawPicker();
        }
    }
    picker.asked = false;
    picker.dismissed = false;
    if (picker.wanted != 0) {
        const bool same = picker.wanted == picker.id;
        closePicker();
        if (!same) {
            picker.id = picker.wanted;
            picker.stale = true;
        }
        picker.wanted = 0;
    }
}

void Immediate::closePicker() {
    immediate::Picker& picker = context_->picker;
    if (picker.id != 0 && picker.editing) {
        // closing ends an edit that was still under way
        picker.edit = {.id = picker.id, .colour = picker.colour, .finished = true};
    }
    picker.id = 0;
    picker.editing = false;
}

void Immediate::drawPicker() {
    immediate::Context& context = *context_;
    immediate::Picker& picker = context.picker;
    const paint::Dressing& dress = context.dressing;
    const float side = dress.lineHeight * pickerSide;
    const float named = picker.look.space.empty() ? 0.0F : dress.lineHeight + dress.spacing;
    const glm::vec2 size((dress.padding * 2.0F) + side + dress.spacing + dress.lineHeight,
        (dress.padding * 2.0F) + named + side + ((dress.spacing + dress.barHeight) * 3.0F));

    // just under the swatch, above it where it would leave the canvas, and kept on the canvas
    const glm::vec2 room(static_cast<float>(context.canvas->width()), static_cast<float>(context.canvas->height()));
    glm::vec2 min(picker.boxMin.x, picker.boxMax.y);
    if (min.y + size.y > room.y && picker.boxMin.y >= size.y) {
        min.y = picker.boxMin.y - size.y;
    }
    min = glm::clamp(min, glm::vec2(0.0F), glm::max(room - size, glm::vec2(0.0F)));
    const glm::vec2 max = min + size;
    paint::plateBox(context.canvas, min, max, dress.radius, dress.borderWidth, {.inside = dress.panel, .outline = dress.border});
    if (paint::inside(min, max, context.input.cursor)) {
        // the picker takes the cursor from what it covers
        context.hovering = picker.id;
    }

    // the picker's own rows, whose ids hang off the swatch's
    context.row = immediate::Row();
    context.row.margin = min.x + dress.padding;
    context.row.right = max.x - dress.padding;
    context.row.penY = min.y + dress.padding;
    context.nextWidth = 0.0F;
    context.disabled = 0;
    context.ids.push_back(picker.id);
    if (!picker.look.space.empty()) {
        textDisabled(picker.look.space);
    }
    const glm::vec3 before = picker.colour;
    const bool dragged = pickPlane(side);
    const bool typed = pickChannels();
    context.ids.pop_back();

    picker.editing = picker.editing || picker.colour != before;
    const bool finished = picker.editing && (dragged || typed);
    if (finished || picker.colour != before) {
        picker.edit = {.id = picker.id, .colour = picker.colour, .finished = finished};
    }
    picker.editing = picker.editing && !finished;

    // a press outside the picker closes it. One on the swatch is left to the swatch, whose click
    // closes it
    const glm::vec2& cursor = context.input.cursor;
    const bool outside = context.input.pressed && !paint::inside(min, max, cursor) && !paint::inside(picker.boxMin, picker.boxMax, cursor);
    if (outside || picker.dismissed) {
        closePicker();
    }
}

bool Immediate::pickPlane(float side) {
    immediate::Context& context = *context_;
    immediate::Picker& picker = context.picker;
    nextItemWidth(side);
    const Surface plane = surface("plane", side);
    sameLine();
    const Surface strip = surface("hue", side);

    const float most = picker.look.most;
    if (plane.held || strip.held) {
        if (plane.held) {
            const glm::vec2 along = glm::clamp((plane.cursor - plane.min) / side, 0.0F, 1.0F);
            picker.hsv.y = along.x;
            picker.hsv.z = (1.0F - along.y) * most;
        } else {
            picker.hsv.x = std::clamp((strip.cursor.y - strip.min.y) / side, 0.0F, 1.0F) * wholeHue;
        }
        picker.colour = immediate::Picker::toRgb(picker.hsv);
    }

    // the plane is a grid of quads, since the space's conversion bends what lies between corners
    const auto at = [&picker, most](unsigned int column, unsigned int row) {
        const glm::vec2 part = glm::vec2(static_cast<float>(column), static_cast<float>(row)) / static_cast<float>(planeCells);
        return immediate::Context::displayed(picker.look, immediate::Picker::toRgb({ picker.hsv.x, part.x, (1.0F - part.y) * most }));
    };
    const float cell = side / static_cast<float>(planeCells);
    for (unsigned int row = 0; row < planeCells; row++) {
        for (unsigned int column = 0; column < planeCells; column++) {
            const glm::vec2 corner = plane.min + (glm::vec2(static_cast<float>(column), static_cast<float>(row)) * cell);
            context.canvas->rect(corner, corner + glm::vec2(cell), {.topLeft = at(column, row), .topRight = at(column + 1, row),
                .bottomRight = at(column + 1, row + 1), .bottomLeft = at(column, row + 1)});
        }
    }
    const auto hue = [&picker, most](unsigned int row) {
        const float turn = wholeHue * static_cast<float>(row) / static_cast<float>(hueCells);
        return immediate::Context::displayed(picker.look, immediate::Picker::toRgb({ turn, 1.0F, most }));
    };
    const float step = side / static_cast<float>(hueCells);
    for (unsigned int row = 0; row < hueCells; row++) {
        const float top = strip.min.y + (step * static_cast<float>(row));
        const glm::vec4 above = hue(row);
        const glm::vec4 below = hue(row + 1);
        context.canvas->rect(glm::vec2(strip.min.x, top), glm::vec2(strip.max.x, top + step),
            {.topLeft = above, .topRight = above, .bottomRight = below, .bottomLeft = below});
    }

    // each mark is light inside dark, so it shows on any colour
    const glm::vec4 light(1.0F);
    const glm::vec4 dark(0.0F, 0.0F, 0.0F, 1.0F);
    const float reach = context.dressing.lineHeight * markReach;
    const float width = context.dressing.borderWidth;
    const float value = most > 0.0F ? std::clamp(picker.hsv.z / most, 0.0F, 1.0F) : 0.0F;
    const glm::vec2 centre = plane.min + (glm::vec2(std::clamp(picker.hsv.y, 0.0F, 1.0F), 1.0F - value) * side);
    paint::strokeBox(context.canvas, centre - glm::vec2(reach + width), centre + glm::vec2(reach + width), reach + width, width, dark);
    paint::strokeBox(context.canvas, centre - glm::vec2(reach), centre + glm::vec2(reach), reach, width, light);
    // a light line with a dark one either side
    const float thick = width * 3.0F;
    const float across = strip.min.y + (std::clamp(picker.hsv.x / wholeHue, 0.0F, 1.0F) * side);
    paint::plateBox(context.canvas, glm::vec2(strip.min.x, across - (thick * 0.5F)), glm::vec2(strip.max.x, across + (thick * 0.5F)), 0.0F, width,
        {.inside = light, .outline = dark});
    return plane.released || strip.released;
}

bool Immediate::pickChannels() {
    immediate::Picker& picker = context_->picker;
    const float most = picker.look.most;
    const float half = std::max((rowWidth() - context_->dressing.spacing) * 0.5F, 1.0F);
    glm::vec3 colour = picker.colour;
    glm::vec3 hsv = picker.hsv;
    bool channels = false;
    bool turned = false;
    bool finished = false;
    // a number from 0 to high, which a drag crosses at the same pace whatever its range
    const auto field = [this, half, &finished](const char* label, float* value, float high) {
        nextItemWidth(half);
        const bool changed = dragFloat(label, value, high * channelSpeed);
        finished = finished || itemFinished();
        if (changed) {
            *value = std::clamp(*value, 0.0F, high);
        }
        return changed;
    };
    channels = field("R", &colour.r, most) || channels;
    sameLine();
    turned = field("H", &hsv.x, wholeHue) || turned;
    channels = field("G", &colour.g, most) || channels;
    sameLine();
    turned = field("S", &hsv.y, 1.0F) || turned;
    channels = field("B", &colour.b, most) || channels;
    sameLine();
    turned = field("V", &hsv.z, most) || turned;

    if (channels) {
        picker.colour = colour;
        picker.hsv = immediate::Picker::toHsv(colour, picker.hsv);
    } else if (turned) {
        picker.hsv = hsv;
        picker.colour = immediate::Picker::toRgb(hsv);
    }
    return finished;
}

};  // namespace v3d::ui
