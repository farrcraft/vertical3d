/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "PatternEditor.h"

#include <api/material/Input.h>
#include <api/material/Material.h>
#include <api/material/materialx/Definition.h>
#include <api/material/materialx/Port.h>
#include <api/ui/graph/Graph.h>
#include <api/ui/Immediate.h>
#include <vertical3d/src/command/Material.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/document/Outcome.h>
#include <vertical3d/src/scene/look/Libraries.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/selection/ChosenMaterial.h>

#include <algorithm>
#include <cstddef>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "InputWidgets.h"
#include "PatternGraph.h"

#include <boost/shared_ptr.hpp>
#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::control::shading {

namespace {

using Owner = command::Material::Address::Owner;

};  // namespace

/**
 **/
PatternEditor::PatternEditor(const InputWidgets::Parts& parts, const boost::shared_ptr<selection::ChosenMaterial>& chosen,
    const std::function<bool()>& adding) :
    parts_(parts),
    chosen_(chosen),
    adding_(adding),
    widgets_(parts) {
}

/**
 **/
boost::shared_ptr<const v3d::material::Material> PatternEditor::material() const {
    return parts_.document->scene()->material(chosen_->id());
}

/**
 **/
void PatternEditor::draw(v3d::ui::Immediate* ui, std::size_t editor, const glm::vec4& region) {
    State& state = states_[editor];
    state.typing = ui->typing();
    const std::string id = "patterns " + std::to_string(editor);
    boost::shared_ptr<const v3d::material::Material> held = material();
    if (!held) {
        widgets_.finish();
        state.material = {};
        state.shown.show(nullptr, state.all);
        ui->region(id, { .position = glm::vec2(region.x, region.y), .size = glm::vec2(region.z, region.w) }, 1.0F);
        ui->textDisabled("No material is chosen");
        ui->endRegion();
        return;
    }
    if (state.material != held->id) {
        widgets_.finish();
        state.material = held->id;
        state.graph.cancel();
        state.graph.select({});
        state.graph.centre();
    }
    state.shown.show(held, state.all);
    // the column is drawn first, so a field that a press on the graph ends the typing in is still
    // drawn when it ends
    const float width = std::min(ui->dressing().lineHeight * COLUMN, region.z * MOST);
    ui->region(id + " column", { .position = glm::vec2(region.x + region.z - width, region.y), .size = glm::vec2(width, region.w) }, 1.0F);
    ui->pushId(id + " column");
    column(ui, *held, &state);
    ui->popId();
    ui->endRegion();

    held = material();
    if (held) {
        state.shown.show(held, state.all);
        ui->region(id, { .position = glm::vec2(region.x, region.y), .size = glm::vec2(region.z - width, region.w) }, 1.0F);
        ui->pushId(id);
        graph(ui, *held, &state);
        ui->popId();
        ui->endRegion();
    }
}

/**
 **/
void PatternEditor::column(v3d::ui::Immediate* ui, const v3d::material::Material& material, State* state) {
    ui->tabBar("side");
    if (ui->tab("Node")) {
        node(ui, material, state);
    }
    if (ui->tab("Add")) {
        if (const std::optional<std::string> chosen = state->list.draw(ui, !material.displacement, parts_.icons("icon:search"))) {
            add(*chosen, state);
        }
    }
    ui->endTabBar();
}

/**
 **/
void PatternEditor::node(v3d::ui::Immediate* ui, const v3d::material::Material& material, State* state) {
    const std::set<v3d::ui::graph::Graph::NodeId>& selected = state->graph.selection();
    const std::optional<Address> address = selected.size() == 1 ? state->shown.addressOf(*selected.begin()) : std::nullopt;
    if (!address) {
        ui->textDisabled(selected.empty() ? "No node is selected" : std::to_string(selected.size()) + " nodes are selected");
        return;
    }
    if (address->owner == Owner::Node) {
        ui->text(material.nodes.at(address->node).definition);
        if (const std::optional<std::string> name = state->name.draw(ui, "Name", { .id = address->node, .name = address->node })) {
            widgets_.finish();
            const boost::shared_ptr<const v3d::material::Material> before = this->material();
            const document::Outcome outcome = parts_.document->renamePatternNode(material.id, address->node, *name);
            parts_.report(outcome);
            const boost::shared_ptr<const v3d::material::Material> after = this->material();
            // the name is made one the material can hold, so what it became is the one it lacked
            for (const auto& [made, each] : after->nodes) {
                if (outcome && !before->nodes.contains(made)) {
                    state->shown.renamed(*address, made);
                }
            }
            return;
        }
    } else {
        ui->text(command::Material::ownerOf(*address));
    }
    ui->separator();
    inputs(ui, material, *address, *state);
}

/**
 **/
void PatternEditor::inputs(v3d::ui::Immediate* ui, const v3d::material::Material& material, const Address& address, const State& state) {
    v3d::material::Material held = material;
    const std::map<std::string, v3d::material::Input>* const set = command::Material::inputsOf(&held, address);
    const std::string name = PatternGraph::definitionOf(material, address);
    const v3d::material::materialx::Definition* const definition = scene::look::definitions().find(name);
    if (definition == nullptr) {
        ui->textDisabled("MaterialX has no definition " + name);
        return;
    }
    // a node keeps its widgets apart from those of another with the same inputs
    ui->pushId(command::Material::ownerOf(address));
    for (const std::string& input : state.shown.inputsOf(*state.graph.selection().begin())) {
        const v3d::material::materialx::Port* const port = definition->input(input);
        if (port == nullptr) {
            continue;
        }
        Address at = address;
        at.input = input;
        const auto found = set->find(input);
        widgets_.draw({ .ui = ui, .material = material.id, .address = at, .port = port, .label = port->label.empty() ? port->name : port->label,
            .unset = port->geometry, .input = found == set->end() ? nullptr : &found->second });
    }
    ui->popId();
}

/**
 **/
void PatternEditor::graph(v3d::ui::Immediate* ui, const v3d::material::Material& material, State* state) {
    const std::vector<Address> nodes = deletable(*state);
    if (nodes.empty()) {
        ui->beginDisabled();
    }
    const bool wanted = ui->button("Delete");
    if (nodes.empty()) {
        ui->endDisabled();
    }
    ui->sameLine();
    if (ui->button("Frame All")) {
        state->graph.centre();
    }
    ui->sameLine();
    ui->checkbox("All Inputs", &state->all);
    const float height = std::max(ui->roomBelow(), 1.0F);
    state->size = glm::vec2(ui->rowWidth(), height) / ui->scale();
    const v3d::ui::graph::Graph::Edits edits = state->graph.draw(ui, "graph", state->shown.model(),
        { .height = height, .extend = adding_ && adding_(), .accepts = [state](const v3d::ui::graph::Graph::Link& link) { return state->shown.accepts(link); } });
    // an edit of a node's input ends with the selection, since its widget is no longer drawn
    if (edits.selected || !edits.moved.empty() || !edits.unlinked.empty() || edits.linked) {
        widgets_.finish();
    }
    if (!edits.moved.empty()) {
        parts_.report(parts_.document->movePatternNodes(material.id, state->shown.places(edits.moved)));
    }
    if (!edits.unlinked.empty() || edits.linked) {
        parts_.report(parts_.document->linkPatterns(material.id, state->shown.links(edits.unlinked, edits.linked)));
    }
    if (wanted) {
        remove(*state, nodes);
    }
}

/**
 **/
std::vector<PatternEditor::Address> PatternEditor::deletable(const State& state) {
    std::vector<Address> nodes;
    for (const v3d::ui::graph::Graph::NodeId each : state.graph.selection()) {
        const std::optional<Address> address = state.shown.addressOf(each);
        if (address && address->owner != Owner::Surface) {
            nodes.push_back(*address);
        }
    }
    return nodes;
}

/**
 **/
void PatternEditor::remove(const State& state, const std::vector<Address>& nodes) {
    if (!nodes.empty()) {
        widgets_.finish();
        parts_.report(parts_.document->removePatternNodes(state.material, nodes));
    }
}

/**
 **/
void PatternEditor::add(const std::string& definition, State* state) {
    const boost::shared_ptr<const v3d::material::Material> before = material();
    const glm::vec2 middle = state->graph.pan() + (state->size * 0.5F);
    widgets_.finish();
    const document::Outcome outcome = parts_.document->addPatternNode(before->id,
        { .definition = definition, .name = "", .position = middle / PatternGraph::UNIT });
    parts_.report(outcome);
    const boost::shared_ptr<const v3d::material::Material> after = material();
    if (!outcome || !after) {
        return;
    }
    state->shown.show(after, state->all);
    for (const v3d::ui::graph::Graph::Node& node : state->shown.model().nodes) {
        const std::optional<Address> address = state->shown.addressOf(node.id);
        if (!address) {
            continue;
        }
        const bool made = address->owner == Owner::Node ? !before->nodes.contains(address->node)
            : address->owner == Owner::Displacement && !before->displacement;
        if (made) {
            state->graph.select({ node.id });
        }
    }
}

/**
 **/
void PatternEditor::draw(const Drawn& drawn) {
    draw(drawn.ui, drawn.editor->id, drawn.region);
}

/**
 **/
void PatternEditor::forget(std::size_t editor) {
    if (states_.erase(editor) > 0) {
        widgets_.finish();
    }
}

/**
 **/
bool PatternEditor::remove(std::size_t editor) {
    const auto found = states_.find(editor);
    if (found == states_.end() || found->second.typing) {
        return false;
    }
    remove(found->second, deletable(found->second));
    return true;
}

/**
 **/
bool PatternEditor::cancel(std::size_t editor) {
    const auto found = states_.find(editor);
    return found != states_.end() && found->second.graph.cancel();
}

};  // namespace v3d::editor::control::shading
