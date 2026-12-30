/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "OrderPanel.h"

#include <api/ui/Image.h>
#include <api/ui/Immediate.h>
#include <vertical3d/src/command/figure/order/Order.h>
#include <vertical3d/src/control/figure/LiveChange.h>
#include <vertical3d/src/control/figure/properties/Widgets.h>
#include <vertical3d/src/control/figure/RowPress.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/scene/Figures.h>
#include <vertical3d/src/scene/item/flat/Blend.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/selection/ChosenSlots.h>
#include <vertical3d/src/view/figure/Figures.h>
#include <vertical3d/src/view/figure/Posed.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "Row.h"
#include "Rows.h"
#include "Source.h"

#include <boost/shared_ptr.hpp>
#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::control::figure::order {

namespace {

namespace flat = scene::item::flat;

/**
 * The tint of a slot's icon, as in the outliner.
 **/
constexpr glm::vec4 TINT{ 0.690F, 0.553F, 0.902F, 1.0F };

/**
 * What a row says of the clips at its slot, or nothing.
 **/
std::string clipText(const Row& row) {
    if (row.clipStarts) {
        return row.clipEnds ? "clip starts, ends" : "clip starts";
    }
    return row.clipEnds ? "clip ends" : "";
}

/**
 * How many levels a row is indented.
 **/
unsigned int depthOf(const Row& row) {
    return row.clipped ? 1U : 0U;
}

};  // namespace

/**
 **/
OrderPanel::OrderPanel(const Parts& parts) :
    parts_(parts),
    live_(parts.document, parts.report) {
}

/**
 **/
v3d::ui::Image OrderPanel::image(const std::string& source) const {
    return parts_.icons ? parts_.icons(source) : v3d::ui::Image();
}

/**
 **/
boost::shared_ptr<flat::Figure> OrderPanel::listed(State* state) const {
    const scene::Scene& scene = *parts_.document->scene();
    boost::shared_ptr<flat::Figure> chosen;
    for (const boost::shared_ptr<scene::item::Item>& item : scene.selection()) {
        const boost::shared_ptr<flat::Figure> figure = scene::figureWith(scene, item);
        if (figure && (!chosen || figure->documentId() == state->figure)) {
            chosen = figure;
        }
    }
    if (!chosen) {
        const std::vector<boost::shared_ptr<flat::Figure>> figures = scene::figuresOf(scene);
        const auto last = std::ranges::find_if(figures, [state](const boost::shared_ptr<flat::Figure>& each) { return each->documentId() == state->figure; });
        if (last != figures.end()) {
            chosen = *last;
        } else if (!figures.empty()) {
            chosen = figures.front();
        }
    }
    state->figure = chosen ? chosen->documentId() : 0;
    return chosen;
}

/**
 **/
void OrderPanel::draw(const Drawn& drawn) {
    v3d::ui::Immediate* const ui = drawn.ui;
    const std::size_t editor = drawn.editor->id;
    State& state = states_[editor];
    const std::string id = "draw order " + std::to_string(editor);
    ui->region(id, { .position = glm::vec2(drawn.region.x, drawn.region.y), .size = glm::vec2(drawn.region.z, drawn.region.w) }, 1.0F);
    // two editors draw the same rows, so each draws under its own id
    ui->pushId(id);
    live_.begin(editor);
    const scene::Scene& scene = *parts_.document->scene();
    parts_.slots->prune(scene);
    const std::int64_t before = state.figure;
    const boost::shared_ptr<flat::Figure> figure = listed(&state);
    if (state.figure != before) {
        state.drag.reset();
    }
    if (!figure) {
        ui->text("The scene has no figure.", ui->dressing().secondaryText);
    } else {
        ui->heading(figure->name());
        const view::figure::Posed* posed = nullptr;
        if (parts_.figures) {
            const std::vector<view::figure::Posed>& all = parts_.figures->of(scene);
            const auto found = std::ranges::find(all, figure, &view::figure::Posed::figure);
            posed = found == all.end() ? nullptr : &*found;
        }
        const std::vector<Row> shown = rows(scene, *figure, parts_.order->read(*figure), posed);
        if (shown.empty()) {
            ui->text("The figure has no slot.", ui->dressing().secondaryText);
        }
        Held held;
        for (std::size_t index = 0; index < shown.size(); index++) {
            drawRow(ui, figure, shown, index, state, &held);
        }
        follow(figure, shown, held, &state);
    }
    live_.end();
    ui->popId();
    ui->endRegion();
}

/**
 **/
void OrderPanel::drawRow(v3d::ui::Immediate* ui, const boost::shared_ptr<flat::Figure>& figure, const std::vector<Row>& rows, std::size_t index,
    const State& state, Held* held) {
    const Row& row = rows[index];
    const std::int64_t slot = row.record.id;
    const bool selected = parts_.slots->has(slot) || (state.drag && state.drag->moving.contains(slot));
    const v3d::ui::Image eye = row.record.toggles ? image(row.record.shown ? "icon:eye" : "icon:eye-closed") : v3d::ui::Image();
    bool eyed = false;
    ui->pushId("row " + std::to_string(slot));
    // the row is drawn with no label, since the name shares the line with what else it says
    const bool clicked = ui->treeRow("", { .depth = depthOf(row), .selected = selected, .icon = image(row.record.icon), .iconTint = TINT,
        .dimmed = row.hidden, .end = eye, .endClicked = &eyed });
    const RowPress press = RowPress::of(ui, "");
    ui->popId();
    write(ui, row, glm::vec2(press.row.min.x - ui->dressing().spacing, press.row.min.y), selected);

    if (index == 0) {
        held->top = press.row.min.y;
    } else if (index == 1) {
        held->pitch = press.row.min.y - held->top;
    }
    const bool own = state.drag && state.drag->slot == slot;
    if (press.dragged || (own && press.row.held)) {
        held->row = index;
        held->cursor = press.row.cursor.y;
        held->released = press.row.released;
    } else if (clicked) {
        parts_.slots->click(parts_.document->scene().get(), { .slot = slot }, parts_.adding && parts_.adding());
    }
    if (eyed && parts_.edits) {
        parts_.edits->toggle(figure, row.record);
    }
}

/**
 **/
void OrderPanel::write(v3d::ui::Immediate* ui, const Row& row, const glm::vec2& corner, bool selected) const {
    const v3d::ui::paint::Dressing& dress = ui->dressing();
    const float line = dress.lineHeight;
    // the name starts where a tree row starts its label
    float left = corner.x - ui->rowWidth() + (line * static_cast<float>(depthOf(row) + 1));
    if (image(row.record.icon).valid()) {
        left += std::min(dress.iconSize, line) + (dress.padding * 0.5F);
    }
    // each eye takes the last line of its row, and a row without one keeps the place empty
    float edge = corner.x - line;
    // the name keeps a third of a narrow row
    const float least = left + (std::max(edge - left, 0.0F) / 3.0F);
    const auto tag = [&](const std::string& text, const glm::vec4& colour) {
        const float start = edge - ui->measure(text);
        if (!text.empty() && start >= least) {
            ui->textAt(text, glm::vec2(start, corner.y), colour);
            edge = start - dress.padding;
        }
    };
    tag(properties::Widgets::titled(flat::name(row.blend)), row.blend == flat::Blend::Normal || row.hidden ? dress.disabledText : dress.secondaryText);
    tag(clipText(row), dress.secondaryText);
    ui->clip(glm::vec2(left, corner.y), glm::vec2(std::max(left, edge), corner.y + line));
    const glm::vec4 ink = selected ? dress.activeText : dress.text;
    ui->textAt(row.record.name, glm::vec2(left, corner.y), row.hidden ? dress.disabledText : ink);
    ui->unclip();
}

/**
 **/
void OrderPanel::follow(const boost::shared_ptr<flat::Figure>& figure, const std::vector<Row>& rows, const Held& held, State* state) {
    if (!held.row) {
        state->drag.reset();
        return;
    }
    bool changed = false;
    if (!state->drag) {
        Drag drag{ .slot = rows[*held.row].record.id, .start = parts_.order->read(*figure), .from = *held.row, .to = *held.row };
        for (const selection::ChosenSlots::Chosen& each : parts_.slots->of(*parts_.document->scene(), *figure)) {
            drag.moving.insert(each.slot);
        }
        if (!drag.moving.contains(drag.slot)) {
            drag.moving = { drag.slot };
        }
        state->drag = drag;
    }
    Drag& drag = *state->drag;
    if (held.pitch > 0.0F) {
        // the rows go on past the ends of the list to a cursor that is out there
        const float last = static_cast<float>(rows.size() - 1);
        const std::size_t to = static_cast<std::size_t>(std::clamp(std::floor((held.cursor - held.top) / held.pitch), 0.0F, last));  // checked: the clamp holds it in the rows
        changed = to != drag.to;
        drag.to = to;
    }
    live_.follow("slot " + std::to_string(drag.slot), { .changed = changed, .finished = held.released },
        [&]() { return parts_.order->change(figure, reached(drag), drag.moving); });
    if (held.released) {
        state->drag.reset();
    }
}

/**
 **/
Source::Order OrderPanel::reached(const Drag& drag) {
    if (drag.to == drag.from) {
        return drag.start;
    }
    // how many of the slots that move are in front of the one held, which stays under the cursor
    std::size_t front = 0;
    for (auto slot = drag.start.rbegin(); slot != drag.start.rend() && *slot != drag.slot; ++slot) {
        front += drag.moving.contains(*slot) ? 1U : 0U;
    }
    const std::size_t still = drag.start.size() - drag.moving.size();
    const std::size_t first = std::min(drag.to - std::min(front, drag.to), still);
    return command::figure::order::gathered(drag.start, drag.moving, still - first);
}

/**
 **/
void OrderPanel::forget(std::size_t editor) {
    live_.forget(editor);
    states_.erase(editor);
}

};  // namespace v3d::editor::control::figure::order
