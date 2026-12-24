/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "MaterialsPanel.h"

#include <api/material/Id.h>
#include <api/material/Material.h>
#include <api/ui/Immediate.h>
#include <vertical3d/src/command/Attribute.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/document/Outcome.h>
#include <vertical3d/src/scene/item/Components.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/selection/ChosenMaterial.h>

#include <algorithm>
#include <cstddef>
#include <functional>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::control::shading {

/**
 **/
MaterialsPanel::MaterialsPanel(const boost::shared_ptr<document::Document>& document, const boost::shared_ptr<selection::ChosenMaterial>& chosen,
    const Report& report) :
    document_(document),
    chosen_(chosen),
    report_(report) {
}

/**
 **/
void MaterialsPanel::draw(v3d::ui::Immediate* ui, std::size_t editor, const glm::vec4& region) {
    const std::string id = "materials " + std::to_string(editor);
    ui->region(id, { .position = glm::vec2(region.x, region.y), .size = glm::vec2(region.z, region.w) }, 1.0F);
    ui->pushId(id);
    operations(ui);
    ui->separator();
    list(ui);
    ui->popId();
    ui->endRegion();
}

/**
 **/
void MaterialsPanel::operations(v3d::ui::Immediate* ui) {
    const boost::shared_ptr<scene::Scene>& scene = document_->scene();
    if (button(ui, "New", true)) {
        make([this]() { return document_->createMaterial(""); });
    }
    const boost::shared_ptr<const v3d::material::Material> chosen = scene->material(chosen_->id());
    ui->sameLine();
    if (button(ui, "Duplicate", chosen != nullptr)) {
        make([this, &chosen]() { return document_->duplicateMaterial(chosen->id); });
    }
    ui->sameLine();
    if (button(ui, "Delete", chosen != nullptr)) {
        report_(document_->deleteMaterial(chosen->id));
    }
    if (chosen) {
        if (const std::optional<std::string> name = name_.draw(ui, "Name", { .id = chosen->id.text(), .name = chosen->name })) {
            report_(document_->renameMaterial(chosen->id, *name));
        }
    }
    // no material is assigned as the nil id, which leaves what it is assigned to with none
    const v3d::material::Id assigned = chosen ? chosen->id : v3d::material::Id();
    const std::vector<boost::shared_ptr<scene::item::Mesh>> meshes = scene->selected<scene::item::Mesh>();
    if (button(ui, "Assign to Items", !meshes.empty())) {
        report_(document_->assignMaterial(scene->selection(), assigned));
    }
    const bool faces = std::ranges::any_of(meshes, [&scene](const boost::shared_ptr<scene::item::Mesh>& mesh) {
        return !command::attributeParts(*scene, *mesh, scene::item::Component::Face).empty();
    });
    ui->sameLine();
    if (button(ui, "Assign to Faces", faces)) {
        report_(document_->assignMaterialToFaces(assigned));
    }
}

/**
 **/
void MaterialsPanel::list(v3d::ui::Immediate* ui) const {
    const scene::Scene& scene = *document_->scene();
    const bool none = scene.material(chosen_->id()) == nullptr;
    if (ui->selectable("No Material", none)) {
        chosen_->choose(v3d::material::Id());
    }
    for (const boost::shared_ptr<const v3d::material::Material>& material : scene.materials()) {
        ui->pushId(material->id.text());
        if (ui->selectable(material->name, material->id == chosen_->id())) {
            chosen_->choose(material->id);
        }
        ui->popId();
    }
}

/**
 **/
bool MaterialsPanel::button(v3d::ui::Immediate* ui, const char* label, bool usable) {
    if (!usable) {
        ui->beginDisabled();
    }
    const bool clicked = ui->button(label);
    if (!usable) {
        ui->endDisabled();
    }
    return clicked && usable;
}

/**
 **/
void MaterialsPanel::make(const std::function<document::Outcome()>& operation) const {
    const scene::Scene& scene = *document_->scene();
    std::set<v3d::material::Id> before;
    for (const boost::shared_ptr<const v3d::material::Material>& material : scene.materials()) {
        before.insert(material->id);
    }
    report_(operation());
    for (const boost::shared_ptr<const v3d::material::Material>& material : scene.materials()) {
        if (!before.contains(material->id)) {
            chosen_->choose(material->id);
        }
    }
}

/**
 **/
void MaterialsPanel::draw(const Drawn& drawn) {
    draw(drawn.ui, drawn.editor->id, drawn.region);
}

/**
 **/
void MaterialsPanel::forget(std::size_t /*editor*/) {
}

};  // namespace v3d::editor::control::shading
