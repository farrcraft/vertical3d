/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "PanelSet.h"

#include <api/event/Event.h>
#include <api/log/Logger.h>
#include <vertical3d/src/app/Places.h>
#include <vertical3d/src/app/rig/FigureParts.h>
#include <vertical3d/src/control/ConsoleEditor.h>
#include <vertical3d/src/control/figure/Edits.h>
#include <vertical3d/src/control/figure/order/OrderPanel.h>
#include <vertical3d/src/control/figure/order/SetupOrder.h>
#include <vertical3d/src/control/GraphEditor.h>
#include <vertical3d/src/control/Outliner.h>
#include <vertical3d/src/control/Panels.h>
#include <vertical3d/src/control/PropertiesEditor.h>
#include <vertical3d/src/control/RenderSettingsEditor.h>
#include <vertical3d/src/control/RenderView.h>
#include <vertical3d/src/control/shading/InputWidgets.h>
#include <vertical3d/src/control/shading/MaterialEditor.h>
#include <vertical3d/src/control/shading/MaterialsPanel.h>
#include <vertical3d/src/control/shading/PatternEditor.h>
#include <vertical3d/src/control/TimelineEditor.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/render/DisplayColours.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/selection/ChosenMaterial.h>

#include <SDL3/SDL_events.h>
#include <SDL3/SDL_keycode.h>

#include <cstddef>
#include <optional>
#include <string>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::editor {

/**
 **/
void PanelSet::build(const Parts& parts, const v3d::log::Logger& logger) {
    parts_ = parts;
    const boost::shared_ptr<control::Outliner> outliner = boost::make_shared<control::Outliner>();
    outliner->icons(parts.icons);
    outliner->eye([document = parts.document, report = parts.report](const boost::shared_ptr<scene::item::Item>& item) {
        report(item->shown().views ? document->hide({ item }) : document->show({ item }));
    });
    const boost::shared_ptr<control::figure::Edits> edits = outliner->edits(parts.document, parts.report);
    outliner->slots(parts.slots);
    outliner->source(parts.document->scene(), parts.adding);
    const boost::shared_ptr<control::TimelineEditor> timeline =
        boost::make_shared<control::TimelineEditor>(parts.document, parts.playback, parts.keys, parts.report);
    timeline->icons(parts.icons);
    timeline->shortcuts(parts.shortcut);
    const boost::shared_ptr<control::GraphEditor> graph = boost::make_shared<control::GraphEditor>(parts.document, parts.curveKey, parts.report);
    graph->navigation(parts.navigated);
    console_ = boost::make_shared<control::ConsoleEditor>(parts.journal, parts.line);
    const boost::shared_ptr<selection::ChosenMaterial> material = boost::make_shared<selection::ChosenMaterial>();
    panels_.add(control::Outliner::KIND, outliner);
    const boost::shared_ptr<control::PropertiesEditor> properties = boost::make_shared<control::PropertiesEditor>(parts.document, parts.report);
    properties->slots(parts.slots);
    properties->commands(parts.run);
    properties->icons(parts.icons);
    properties->weights(parts.weights, parts.brush);
    properties->meshes(parts.meshes);
    panels_.add(control::PropertiesEditor::KIND, properties);
    panels_.add(control::figure::order::OrderPanel::KIND, boost::make_shared<control::figure::order::OrderPanel>(control::figure::order::OrderPanel::Parts{
        .document = parts.document, .order = boost::make_shared<control::figure::order::SetupOrder>(parts.document), .slots = parts.slots,
        .edits = edits, .figures = parts.figures, .icons = parts.icons, .adding = parts.adding, .report = parts.report }));
    panels_.add(control::TimelineEditor::KIND, timeline);
    panels_.add(control::GraphEditor::KIND, graph);
    panels_.add(control::ConsoleEditor::KIND, console_);
    panels_.add(control::RenderView::KIND, parts.renderView);
    panels_.add(control::RenderSettingsEditor::KIND, boost::make_shared<control::RenderSettingsEditor>(parts.document, parts.report));
    panels_.add(control::shading::MaterialsPanel::KIND,
        boost::make_shared<control::shading::MaterialsPanel>(parts.document, material, parts.report));
    const control::shading::InputWidgets::Parts inputs{ .document = parts.document, .colours = boost::make_shared<render::DisplayColours>(),
        .report = parts.report, .browse = parts.browse, .icons = parts.icons };
    panels_.add(control::shading::MaterialEditor::KIND, boost::make_shared<control::shading::MaterialEditor>(inputs, material));
    patterns_ = boost::make_shared<control::shading::PatternEditor>(inputs, material, parts.adding);
    panels_.add(control::shading::PatternEditor::KIND, patterns_);
    for (const std::string& kind : panels_.missing()) {
        logger.get()->error("No panel is registered for editor type {}", kind);
    }
}

/**
 **/
control::Panels& PanelSet::panels() noexcept {
    return panels_;
}

/**
 **/
bool PanelSet::key(const SDL_KeyboardEvent& pressed, const app::Places& places) {
    if (pressed.key == SDLK_UP || pressed.key == SDLK_DOWN) {
        if (!console_ || !console_->typing()) {
            return false;
        }
        console_->recall(pressed.key == SDLK_UP ? -1 : 1);
        return true;
    }
    if (!patterns_ || (pressed.key != SDLK_DELETE && pressed.key != SDLK_ESCAPE)) {
        return false;
    }
    const std::optional<app::Places::Placed> placed = places.placeOf(v3d::event::Event("panel"));
    if (!placed || placed->area >= placed->layout->areas().size()) {
        return false;
    }
    const std::size_t editor = placed->layout->areas()[placed->area].editor().id;
    return pressed.key == SDLK_DELETE ? patterns_->remove(editor) : patterns_->cancel(editor);
}

/**
 **/
bool PanelSet::slotKey(const SDL_KeyboardEvent& pressed, const app::Places& places) const {
    constexpr SDL_Keymod modifiers = SDL_KMOD_CTRL | SDL_KMOD_SHIFT | SDL_KMOD_ALT | SDL_KMOD_GUI;
    if (pressed.key != SDLK_DELETE || (pressed.mod & modifiers) != 0 || !parts_.slots) {
        return false;
    }
    if (app::rig::chosenSlots(*parts_.document->scene(), *parts_.slots).empty()) {
        return false;
    }
    const std::optional<app::Places::Placed> placed = places.placeOf(v3d::event::Event("panel"));
    const bool timeline = placed && placed->area < placed->layout->areas().size() &&
        placed->layout->areas()[placed->area].editor().kind == control::TimelineEditor::KIND;
    if (timeline && !parts_.keys->all().empty()) {
        return false;
    }
    if (!pressed.repeat) {
        parts_.run("edit::remove");
    }
    return true;
}

};  // namespace v3d::editor
