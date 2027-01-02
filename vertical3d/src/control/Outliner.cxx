/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Outliner.h"

#include <api/brep/BRep.h>
#include <api/material/Material.h>
#include <api/ui/Image.h>
#include <api/ui/Immediate.h>
#include <vertical3d/src/command/chain/Joints.h>
#include <vertical3d/src/command/Deform.h>
#include <vertical3d/src/control/deform/Record.h>
#include <vertical3d/src/control/deform/Records.h>
#include <vertical3d/src/control/figure/Edits.h>
#include <vertical3d/src/control/figure/Record.h>
#include <vertical3d/src/control/figure/Records.h>
#include <vertical3d/src/control/figure/RowPress.h>
#include <vertical3d/src/control/Text.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/scene/constraint/Constraint.h>
#include <vertical3d/src/scene/constraint/List.h>
#include <vertical3d/src/scene/Figures.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/selection/ChosenSlots.h>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::control {

/**
 **/
std::string Outliner::label(const scene::item::Item& item) {
    return item.name().empty() ? scene::item::name(item.kind()) : item.name();
}

/**
 **/
std::string Outliner::text(const Row& row) {
    if (row.record) {
        return row.record->name;
    }
    if (row.deformer) {
        return row.deformer->name;
    }
    std::string named = label(*row.item);
    if (row.sharing > 1) {
        named += " (shared by " + std::to_string(row.sharing) + ")";
    }
    if (!row.posing.empty()) {
        named += " (posed by " + (row.posing.size() == 1 ? row.posing.front() : std::to_string(row.posing.size()) + " constraints") + ")";
    }
    return named;
}

/**
 **/
Outliner::Mark Outliner::mark(scene::item::Item::Kind kind) {
    switch (kind) {
        case scene::item::Item::Kind::Mesh:
            return { .icon = "icon:item-mesh", .colour = MESH };
        case scene::item::Item::Kind::Camera:
            return { .icon = "icon:item-camera", .colour = CAMERA };
        case scene::item::Item::Kind::Light:
            return { .icon = "icon:item-light", .colour = LIGHT };
        case scene::item::Item::Kind::Group:
            return { .icon = "icon:item-group", .colour = GROUP };
        case scene::item::Item::Kind::Joint:
            return { .icon = "icon:item-joint", .colour = JOINT };
        case scene::item::Item::Kind::Joint2D:
            return { .icon = "icon:item-joint-2d", .colour = JOINT };
        case scene::item::Item::Kind::Figure:
            return { .icon = "icon:item-figure", .colour = FIGURE };
        case scene::item::Item::Kind::Lattice:
            return { .icon = "icon:item-lattice", .colour = LATTICE };
        case scene::item::Item::Kind::Curve:
            return { .icon = "icon:item-curve", .colour = CURVE };
    }
    return {};
}

/**
 **/
Outliner::Mark Outliner::mark(const Row& row) {
    if (row.deformer) {
        return { .icon = row.deformer->icon, .colour = deform::TINT };
    }
    return row.record ? Mark{ .icon = row.record->icon, .colour = FIGURE } : mark(row.item->kind());
}

/**
 **/
Outliner::Mark Outliner::sceneMark() {
    return { .icon = "icon:item-scene", .colour = GROUP };
}

/**
 **/
void Outliner::icons(const Icons& resolve) {
    icons_ = resolve;
}

/**
 **/
void Outliner::eye(const Eye& clicked) {
    eye_ = clicked;
}

/**
 **/
boost::shared_ptr<figure::Edits> Outliner::edits(const boost::shared_ptr<document::Document>& document, const figure::Edits::Report& report) {
    document_ = document;
    report_ = report;
    edits_ = boost::make_shared<figure::Edits>(document, report);
    return edits_;
}

/**
 **/
void Outliner::slots(const boost::shared_ptr<selection::ChosenSlots>& slots) {
    slots_ = slots;
}

/**
 **/
void Outliner::clock(const Now& now) {
    now_ = now;
}

/**
 **/
v3d::ui::Image Outliner::image(const Mark& mark) const {
    return icons_ ? icons_(mark.icon) : v3d::ui::Image();
}

/**
 **/
std::vector<Outliner::Row> Outliner::rows(const scene::Scene& scene, const std::string& filter, const std::set<std::int64_t>& folded) {
    const std::vector<std::string> wanted = words(filter);
    std::map<const v3d::brep::BRep*, std::size_t> sharing;
    for (const boost::shared_ptr<scene::item::Item>& item : scene.items()) {
        if (const boost::shared_ptr<scene::item::Mesh> mesh = scene::item::as<scene::item::Mesh>(item)) {
            sharing[mesh->geometry().get()]++;
        }
    }
    // one whose target is gone poses nothing
    std::set<std::int64_t> there;
    std::ranges::transform(scene.items(), std::inserter(there, there.end()), [](const boost::shared_ptr<scene::item::Item>& item) { return item->documentId(); });
    std::map<std::int64_t, std::vector<std::string>> posing;
    const scene::constraint::List constraints = scene.constraints();
    for (const scene::constraint::Constraint& each : constraints.constraints()) {
        if (each.on && there.contains(each.target)) {
            for (const std::int64_t posed : each.items) {
                posing[posed].push_back(each.name);
            }
        }
    }
    const Walk walk{ .scene = scene, .words = wanted, .folded = folded, .sharing = sharing, .posing = posing };
    std::vector<Row> made;
    for (const boost::shared_ptr<scene::item::Item>& item : scene.children(0)) {
        gather(walk, item, 0, &made);
    }
    return made;
}

/**
 **/
scene::Materials Outliner::materials(const scene::Scene& scene, const std::string& filter) {
    const std::vector<std::string> wanted = words(filter);
    scene::Materials kept;
    for (const boost::shared_ptr<const v3d::material::Material>& material : scene.materials()) {
        if (holds(material->name, wanted)) {
            kept.push_back(material);
        }
    }
    return kept;
}

/**
 **/
void Outliner::drawMaterials(v3d::ui::Immediate* ui, const scene::Scene& scene, State* state) {
    if (scene.materials().empty()) {
        return;
    }
    bool open = !state->materialsFolded;
    ui->treeRow("Materials", { .depth = 0, .open = &open });
    state->materialsFolded = !open;
    if (!open) {
        return;
    }
    for (const boost::shared_ptr<const v3d::material::Material>& material : materials(scene, state->filter)) {
        ui->pushId(material->id.text());
        ui->treeRow(material->name, { .depth = 1 });
        ui->popId();
    }
}

/**
 **/
void Outliner::draw(v3d::ui::Immediate* ui, scene::Scene* scene, std::size_t editor, const glm::vec4& region, bool adding) {
    State& state = states_[editor];
    const std::string id = "outliner " + std::to_string(editor);
    ui->region(id, { .position = glm::vec2(region.x, region.y), .size = glm::vec2(region.z, region.w) }, 1.0F);
    // two outliners draw the same labels, so each draws under its own id
    ui->pushId(id);
    ui->textField("Filter", &state.filter,
        v3d::ui::Immediate::FieldLook{ .icon = icons_ ? icons_("icon:search") : v3d::ui::Image(), .labelled = false, .limit = 0 });
    ui->separator();
    // the Scene row folds every item and selects nothing
    bool sceneOpen = !state.sceneFolded;
    const Mark scened = sceneMark();
    ui->treeRow("Scene", { .depth = 0, .open = &sceneOpen, .selected = false, .icon = image(scened), .iconTint = scened.colour });
    state.sceneFolded = !sceneOpen;
    const std::vector<Row> shown = sceneOpen ? rows(*scene, state.filter, state.folded) : std::vector<Row>();
    slots_->prune(*scene);
    Drag drag;
    for (const Row& row : shown) {
        if (state.renaming == key(row)) {
            drawName(ui, row, &state);
        } else {
            drawRow(ui, scene, row, region, adding, &state, &drag);
        }
    }
    drop(ui, drag, &state);
    drawMaterials(ui, *scene, &state);
    ui->popId();
    ui->endRegion();
}

/**
 **/
void Outliner::drawRow(v3d::ui::Immediate* ui, scene::Scene* scene, const Row& row, const glm::vec4& region, bool adding, State* state, Drag* drag) {
    const std::int64_t id = key(row);
    ui->pushId("row " + std::to_string(id));
    bool open = row.open;
    const Mark marked = mark(row);
    v3d::ui::Image eye;
    if (!row.record || row.record->toggles) {
        const bool own = row.deformer ? row.deformer->on : row.item->shown().views;
        const bool shown = row.record ? row.record->shown : own;
        eye = image({ .icon = shown ? "icon:eye" : "icon:eye-closed", .colour = glm::vec4(1.0F) });
    }
    bool eyed = false;
    const bool over = !row.record && state->over == id;
    const bool clicked = ui->treeRow(text(row), { .depth = row.depth + 1, .open = row.parent ? &open : nullptr, .selected = over || chosen(row),
        .icon = image(marked), .iconTint = marked.colour, .dimmed = row.hidden, .end = eye, .endClicked = &eyed });
    const bool iconed = follow(ui, row, region, drag);
    ui->popId();
    if (open != row.open) {
        if (open) {
            state->folded.erase(id);
        } else {
            state->folded.insert(id);
        }
    }
    if (eyed) {
        toggle(row);
    }
    if (!clicked) {
        return;
    }
    if (iconed) {
        chooseBranch(scene, row.item, adding);
        state->clicked = 0;
        return;
    }
    choose(scene, row, adding);
    const double now = now_ ? now_() : std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
    const bool twice = state->clicked == id && now - state->clickedAt <= TWICE;
    const bool named = !row.record || row.record->kind != figure::Record::Kind::Skins;
    if (twice && !adding && named && edits_) {
        state->renaming = id;
        state->focus = true;
    }
    // a click while adding, or the one that renames, is not the first of two
    state->clicked = adding || twice ? 0 : id;
    state->clickedAt = now;
}

/**
 **/
void Outliner::toggle(const Row& row) const {
    if (row.record) {
        if (edits_) {
            edits_->toggle(scene::item::as<scene::item::flat::Figure>(row.item), *row.record);
        }
    } else if (row.deformer) {
        if (document_) {
            report_(document_->deform(command::Deform::enable(
                { .scene = document_->scene(), .mesh = scene::item::as<scene::item::Mesh>(row.item), .deformer = row.deformer->name }, !row.deformer->on)));
        }
    } else if (eye_) {
        eye_(row.item);
    }
}

/**
 **/
void Outliner::rename(const Row& row, const std::string& name) const {
    if (row.record) {
        edits_->rename(scene::item::as<scene::item::flat::Figure>(row.item), *row.record, name);
    } else if (row.deformer) {
        report_(document_->deform(command::Deform::rename(
            { .scene = document_->scene(), .mesh = scene::item::as<scene::item::Mesh>(row.item), .deformer = row.deformer->name }, name)));
    } else {
        report_(document_->rename(row.item, name));
    }
}

/**
 **/
void Outliner::drawName(v3d::ui::Immediate* ui, const Row& row, State* state) const {
    const float line = ui->dressing().lineHeight;
    ui->nextItemWidth(line * static_cast<float>(row.depth + 2));
    ui->surface("indent", line);
    ui->sameLine();
    if (state->focus) {
        ui->focusNext();
        state->focus = false;
    }
    const std::string current = row.record || row.deformer ? text(row) : row.item->name();
    const std::optional<std::string> name = state->name.draw(ui, "Name", { .id = "name " + std::to_string(key(row)), .name = current });
    if (!ui->itemTyping()) {
        state->renaming = 0;
    }
    // a row is only renamed once edits() has given the document
    if (name && edits_) {
        rename(row, *name);
    }
}

/**
 **/
bool Outliner::follow(v3d::ui::Immediate* ui, const Row& row, const glm::vec4& region, Drag* drag) const {
    const bool slot = row.record && row.record->kind == figure::Record::Kind::Slot;
    const bool own = !row.record && !row.deformer && command::chain::isJoint(row.item);
    if (!slot && !own) {
        return false;
    }
    const boost::shared_ptr<scene::item::flat::Joint> joint = own ? scene::item::as<scene::item::flat::Joint>(row.item) : nullptr;
    const figure::RowPress press = figure::RowPress::of(ui, text(row));
    const v3d::ui::Immediate::Surface& held = press.row;
    if (slot && press.dragged) {
        drag->slot = row;
        drag->released = held.released;
        drag->cursor = held.cursor;
    }
    const bool inside = held.cursor.x >= region.x && held.cursor.x < region.x + region.z && held.cursor.y >= region.y && held.cursor.y < region.y + region.w;
    if (joint && inside && held.cursor.y >= held.min.y && held.cursor.y < held.max.y) {
        drag->over = joint;
    }
    return own && icons_ && press.onIcon(ui, row.depth + 1);
}

/**
 **/
void Outliner::drop(v3d::ui::Immediate* ui, const Drag& drag, State* state) const {
    state->over = 0;
    if (!drag.slot || !drag.slot->record || !edits_) {
        return;
    }
    const bool other = drag.over && drag.over->documentId() != drag.slot->record->joint;
    if (!drag.released) {
        state->over = other ? drag.over->documentId() : 0;
        const float line = ui->dressing().lineHeight;
        ui->textAt(text(*drag.slot), drag.cursor + glm::vec2(line, 0.0F), ui->dressing().secondaryText);
    } else if (other) {
        edits_->put(scene::item::as<scene::item::flat::Figure>(drag.slot->item), *drag.slot->record, drag.over);
    }
}

/**
 **/
void Outliner::choose(scene::Scene* scene, const Row& row, bool adding) const {
    if (row.record && row.record->kind == figure::Record::Kind::Skins) {
        return;
    }
    if (row.record && row.record->slot != 0) {
        const bool attachment = row.record->kind == figure::Record::Kind::Attachment;
        slots_->click(scene, { .slot = row.record->slot, .attachment = attachment ? row.record->id : 0 }, adding);
        return;
    }
    if (!adding) {
        scene->deselect();
        slots_->clear();
    }
    row.item->selected(!adding || !row.item->selected());
}

/**
 **/
void Outliner::chooseBranch(scene::Scene* scene, const boost::shared_ptr<scene::item::Item>& top, bool adding) const {
    const scene::Items joints = command::chain::branch(*scene, top);
    const bool all = std::ranges::all_of(joints, [](const boost::shared_ptr<scene::item::Item>& each) { return each->selected(); });
    if (!adding) {
        scene->deselect();
        slots_->clear();
    }
    for (const boost::shared_ptr<scene::item::Item>& each : joints) {
        each->selected(!adding || !all);
    }
}

/**
 **/
bool Outliner::chosen(const Row& row) const {
    if (row.deformer) {
        return false;
    }
    if (!row.record) {
        return row.item->selected();
    }
    const auto held = std::ranges::find(slots_->all(), row.record->slot, &selection::ChosenSlots::Chosen::slot);
    if (row.record->slot == 0 || held == slots_->all().end()) {
        return false;
    }
    return row.record->kind == figure::Record::Kind::Slot || held->attachment == row.record->id;
}

/**
 **/
void Outliner::source(const boost::shared_ptr<scene::Scene>& scene, const Adding& adding) {
    source_ = scene;
    adding_ = adding;
}

/**
 **/
void Outliner::draw(const Drawn& drawn) {
    if (source_) {
        draw(drawn.ui, source_.get(), drawn.editor->id, drawn.region, adding_ && adding_());
    }
}

/**
 **/
void Outliner::forget(std::size_t editor) {
    states_.erase(editor);
}

/**
 **/
bool Outliner::holds(const std::string& label, const std::vector<std::string>& words) {
    const std::string named = lower(label);
    return std::ranges::all_of(words, [&named](const std::string& word) { return named.find(word) != std::string::npos; });
}

/**
 **/
std::int64_t Outliner::key(const Row& row) {
    if (row.deformer) {
        return row.deformer->id;
    }
    if (!row.record) {
        return row.item->documentId();
    }
    return row.record->kind == figure::Record::Kind::Skins ? -row.item->documentId() : row.record->id;
}

/**
 **/
bool Outliner::place(const Walk& walk, Row row, const std::string& label, const std::vector<Row>& below, std::vector<Row>* into) {
    if (below.empty() && !holds(label, walk.words)) {
        return false;
    }
    // a filtered tree shows each row it keeps where it sits, with nothing folded
    const bool filtering = !walk.words.empty();
    row.parent = !filtering && !below.empty();
    row.open = filtering ? !below.empty() : !walk.folded.contains(key(row));
    into->push_back(row);
    if (row.open) {
        into->insert(into->end(), below.begin(), below.end());
    }
    return true;
}

/**
 **/
void Outliner::gatherDeformers(const Walk& walk, const boost::shared_ptr<scene::item::Mesh>& mesh, unsigned int depth, std::vector<Row>* into) {
    const bool hidden = !walk.scene.shown(mesh->id()).views;
    for (const deform::Record& each : deform::recordsOf(mesh->deformers())) {
        place(walk, { .item = mesh, .depth = depth, .deformer = each, .hidden = hidden || !each.on }, each.name, {}, into);
    }
}

/**
 **/
void Outliner::gatherSlots(const Walk& walk, const scene::item::Item& joint, unsigned int depth, std::vector<Row>* into) {
    const boost::shared_ptr<scene::item::flat::Figure> owner = scene::figureWith(walk.scene, walk.scene.item(joint.id()));
    if (!owner) {
        return;
    }
    const scene::item::flat::Setup& setup = owner->setup();
    const bool hidden = !walk.scene.shown(joint.id()).views;
    for (const figure::Record& slot : figure::slotsOf(setup, joint.documentId())) {
        std::vector<Row> below;
        for (const figure::Record& each : figure::attachmentsOf(setup, *setup.slot(slot.id))) {
            place(walk, { .item = owner, .depth = depth + 1, .record = each, .hidden = hidden || !each.shown }, each.name, {}, &below);
        }
        place(walk, { .item = owner, .depth = depth, .record = slot, .hidden = hidden || !slot.shown }, slot.name, below, into);
    }
}

/**
 **/
void Outliner::gatherSkins(const Walk& walk, const boost::shared_ptr<scene::item::flat::Figure>& owner, unsigned int depth, std::vector<Row>* into) {
    std::vector<Row> below;
    for (const figure::Record& skin : figure::skinsOf(owner->setup())) {
        place(walk, { .item = owner, .depth = depth + 1, .record = skin, .hidden = !skin.shown }, skin.name, {}, &below);
    }
    const figure::Record heading = figure::skinsHeading();
    place(walk, { .item = owner, .depth = depth, .record = heading }, heading.name, below, into);
}

/**
 **/
bool Outliner::gather(const Walk& walk, const boost::shared_ptr<scene::item::Item>& item, unsigned int depth, std::vector<Row>* into) {
    std::vector<Row> below;
    if (item->kind() == scene::item::Item::Kind::Joint2D) {
        gatherSlots(walk, *item, depth + 1, &below);
    }
    const boost::shared_ptr<scene::item::Mesh> mesh = scene::item::as<scene::item::Mesh>(item);
    if (mesh) {
        gatherDeformers(walk, mesh, depth + 1, &below);
    }
    for (const boost::shared_ptr<scene::item::Item>& child : walk.scene.children(item->id())) {
        gather(walk, child, depth + 1, &below);
    }
    if (const boost::shared_ptr<scene::item::flat::Figure> owner = scene::item::as<scene::item::flat::Figure>(item)) {
        gatherSkins(walk, owner, depth + 1, &below);
    }
    Row row{ .item = item, .depth = depth, .hidden = !walk.scene.shown(item->id()).views };
    if (mesh) {
        row.sharing = walk.sharing.at(mesh->geometry().get());
    }
    if (const auto posed = walk.posing.find(item->documentId()); posed != walk.posing.end()) {
        row.posing = posed->second;
    }
    return place(walk, row, label(*item), below, into);
}

};  // namespace v3d::editor::control
