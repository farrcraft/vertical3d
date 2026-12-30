/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Panels.h"

#include <vertical3d/src/control/ConsoleEditor.h>
#include <vertical3d/src/control/figure/order/OrderPanel.h>
#include <vertical3d/src/control/GraphEditor.h>
#include <vertical3d/src/control/Outliner.h>
#include <vertical3d/src/control/Panel.h>
#include <vertical3d/src/control/PropertiesEditor.h>
#include <vertical3d/src/control/RenderSettingsEditor.h>
#include <vertical3d/src/control/RenderView.h>
#include <vertical3d/src/control/shading/MaterialEditor.h>
#include <vertical3d/src/control/shading/MaterialsPanel.h>
#include <vertical3d/src/control/shading/PatternEditor.h>
#include <vertical3d/src/control/TimelineEditor.h>
#include <vertical3d/src/view/AreaViews.h>

#include <algorithm>
#include <cstddef>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::control {

/**
 **/
const std::vector<Panels::Kind>& Panels::kinds() {
    static const std::vector<Kind> each{
        { .kind = std::string(view::AreaViews::KIND), .label = "Viewport" },
        { .kind = std::string(Outliner::KIND), .label = "Outliner" },
        { .kind = std::string(PropertiesEditor::KIND), .label = "Properties" },
        { .kind = std::string(figure::order::OrderPanel::KIND), .label = "Draw Order" },
        { .kind = std::string(TimelineEditor::KIND), .label = "Timeline" },
        { .kind = std::string(GraphEditor::KIND), .label = "Graph Editor" },
        { .kind = std::string(ConsoleEditor::KIND), .label = "Console" },
        { .kind = std::string(RenderView::KIND), .label = "Render View" },
        { .kind = std::string(RenderSettingsEditor::KIND), .label = "Render Settings" },
        { .kind = std::string(shading::MaterialsPanel::KIND), .label = "Materials" },
        { .kind = std::string(shading::MaterialEditor::KIND), .label = "Material Editor" },
        { .kind = std::string(shading::PatternEditor::KIND), .label = "Pattern Graph" },
    };
    return each;
}

/**
 **/
bool Panels::add(std::string_view kind, const boost::shared_ptr<Panel>& panel) {
    const std::vector<Kind>& each = kinds();
    if (!panel || kind == view::AreaViews::KIND || std::ranges::find(each, kind, &Kind::kind) == each.end() || panels_.contains(kind)) {
        return false;
    }
    panels_.emplace(std::string(kind), panel);
    return true;
}

/**
 **/
std::vector<std::string> Panels::missing() const {
    std::vector<std::string> made;
    for (const Kind& each : kinds()) {
        if (each.kind != view::AreaViews::KIND && !panels_.contains(each.kind)) {
            made.push_back(each.kind);
        }
    }
    return made;
}

/**
 **/
void Panels::draw(const Panel::Drawn& drawn) const {
    if (drawn.editor == nullptr) {
        return;
    }
    const auto found = panels_.find(drawn.editor->kind);
    if (found != panels_.end()) {
        found->second->draw(drawn);
    }
}

/**
 **/
void Panels::hold(const std::vector<std::size_t>& held) {
    std::set<std::size_t> now(held.begin(), held.end());
    for (const std::size_t editor : held_) {
        if (now.contains(editor)) {
            continue;
        }
        for (const auto& [kind, panel] : panels_) {
            panel->forget(editor);
        }
    }
    held_ = std::move(now);
}

};  // namespace v3d::editor::control
