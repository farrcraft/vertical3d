/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "MaterialEditor.h"

#include <api/material/Id.h>
#include <api/material/Material.h>
#include <api/ui/Immediate.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/selection/ChosenMaterial.h>

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <optional>
#include <string>
#include <vector>

#include "InputRows.h"

#include <boost/shared_ptr.hpp>
#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::control::shading {

/**
 **/
MaterialEditor::MaterialEditor(const InputRows::Parts& parts, const boost::shared_ptr<selection::ChosenMaterial>& chosen) :
    parts_(parts),
    chosen_(chosen),
    rows_(parts) {
}

/**
 **/
void MaterialEditor::draw(v3d::ui::Immediate* ui, std::size_t editor, const glm::vec4& region) {
    const std::string id = "material " + std::to_string(editor);
    ui->region(id, { .position = glm::vec2(region.x, region.y), .size = glm::vec2(region.z, region.w) }, 1.0F);
    ui->pushId(id);
    State& state = states_[editor];
    const boost::shared_ptr<scene::item::Mesh> item = wearer();
    follow(item);
    if (item) {
        slots(ui, item, &state);
    }
    if (const boost::shared_ptr<const v3d::material::Material> material = parts_.document->scene()->material(chosen_->id())) {
        ui->text(material->name);
        rows_.draw(ui, *material, &state.open);
    } else {
        rows_.finish();
        ui->textDisabled("No material is chosen");
    }
    ui->popId();
    ui->endRegion();
}

/**
 **/
boost::shared_ptr<scene::item::Mesh> MaterialEditor::wearer() const {
    const scene::Scene& scene = *parts_.document->scene();
    const std::vector<boost::shared_ptr<scene::item::Mesh>> meshes = scene.selected<scene::item::Mesh>();
    return meshes.size() == 1 ? meshes.front() : nullptr;
}

/**
 **/
void MaterialEditor::follow(const boost::shared_ptr<scene::item::Mesh>& item) {
    const unsigned int now = item ? item->id() : 0;
    if (now == followed_) {
        return;
    }
    followed_ = now;
    if (!item) {
        return;
    }
    for (const std::string& slot : item->geometry()->slots()) {
        if (const v3d::material::Id worn = item->material(slot); !worn.nil()) {
            chosen_->choose(worn);
            return;
        }
    }
}

/**
 **/
void MaterialEditor::slots(v3d::ui::Immediate* ui, const boost::shared_ptr<scene::item::Mesh>& item, State* state) {
    const scene::Scene& scene = *parts_.document->scene();
    // a slot is renamed or taken out below, which changes the geometry's own list
    const std::vector<std::string> names = item->geometry()->slots();
    ui->text(item->name());
    if (names.empty()) {
        ui->textDisabled("No material slots");
        ui->separator();
        return;
    }
    for (const std::string& name : names) {
        const boost::shared_ptr<const v3d::material::Material> worn = scene.material(item->material(name));
        ui->pushId(name);
        if (ui->selectable(name + " - " + (worn ? worn->name : std::string("No Material")), name == state->slot)) {
            state->slot = name;
            chosen_->choose(item->material(name));
        }
        ui->popId();
    }
    if (std::ranges::find(names, state->slot) != names.end()) {
        const std::string slot = state->slot;
        ui->nextItemWidth(std::max(ui->rowWidth() - ui->dressing().barHeight - ui->dressing().spacing, 1.0F));
        if (const std::optional<std::string> name = state->name.draw(ui, "Slot", { .id = std::to_string(item->id()) + " " + slot, .name = slot })) {
            const std::size_t index = static_cast<std::size_t>(std::distance(names.begin(), std::ranges::find(names, slot)));
            parts_.report(parts_.document->renameSlot(item, { .slot = slot, .name = *name }));
            // the name is made unique among the slots, so what it became is read back
            if (index < item->geometry()->slots().size()) {
                state->slot = item->geometry()->slots()[index];
            }
        }
        ui->sameLine();
        if (ui->iconButton("remove slot", { .icon = parts_.icons("icon:cross"), .tooltip = "Remove the slot" })) {
            parts_.report(parts_.document->removeSlot(item, slot));
        }
    }
    ui->separator();
}

/**
 **/
void MaterialEditor::draw(const Drawn& drawn) {
    draw(drawn.ui, drawn.editor->id, drawn.region);
}

/**
 **/
void MaterialEditor::forget(std::size_t editor) {
    if (states_.erase(editor) > 0) {
        rows_.finish();
    }
}

};  // namespace v3d::editor::control::shading
