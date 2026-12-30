/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "StackRows.h"

#include <api/brep/BRep.h>
#include <api/type/Failure.h>
#include <api/ui/Image.h>
#include <api/ui/Immediate.h>
#include <vertical3d/src/command/blend/Change.h>
#include <vertical3d/src/command/Deform.h>
#include <vertical3d/src/command/lattice/Change.h>
#include <vertical3d/src/control/Outliner.h>
#include <vertical3d/src/document/Counted.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/scene/deform/Deformer.h>
#include <vertical3d/src/scene/deform/Stack.h>
#include <vertical3d/src/scene/deform/Targets.h>
#include <vertical3d/src/scene/deform/wrap/Fitting.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/lattice/Cage.h>
#include <vertical3d/src/scene/item/lattice/Lattice.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/tool/WeightBrush.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <iterator>
#include <optional>
#include <string>
#include <vector>

#include "Parts.h"
#include "Pick.h"
#include "Record.h"
#include "Records.h"

#include <boost/shared_ptr.hpp>

namespace v3d::editor::control::deform {

namespace {

using scene::item::lattice::Lattice;
using scene::item::Mesh;

/**
 * The items of a class that a scene holds, without one of them.
 **/
template <typename Class>
std::vector<boost::shared_ptr<Class>> others(const scene::Scene& scene, const boost::shared_ptr<scene::item::Item>& without = nullptr) {
    std::vector<boost::shared_ptr<Class>> found;
    for (const boost::shared_ptr<scene::item::Item>& item : scene.items()) {
        const boost::shared_ptr<Class> each = scene::item::as<Class>(item);
        if (each && item != without) {
            found.push_back(each);
        }
    }
    return found;
}

/**
 * Draw a list of items, by the names the outliner shows.
 *
 * @param current the document id of the item shown, or 0 for none
 * @return another item, on the frame it is chosen, or null
 **/
template <typename Class>
boost::shared_ptr<Class> pick(v3d::ui::Immediate* ui, const std::string& label, const std::vector<boost::shared_ptr<Class>>& offered, std::int64_t current) {
    std::vector<std::string> names;
    std::size_t chosen = offered.size();
    for (const boost::shared_ptr<Class>& each : offered) {
        if (each->documentId() == current) {
            chosen = names.size();
        }
        names.push_back(Outliner::label(*each));
    }
    const std::optional<std::size_t> picked = deform::pick(ui, label, names, chosen);
    return picked ? offered[*picked] : nullptr;
}

};  // namespace

/**
 **/
StackRows::StackRows(const Parts& parts) :
    parts_(parts),
    skin_(parts) {
}

/**
 **/
void StackRows::icons(const Icons& resolve) {
    icons_ = resolve;
}

/**
 **/
void StackRows::brush(const boost::shared_ptr<const tool::WeightBrush>& brush) {
    skin_.brush(brush);
}

/**
 **/
void StackRows::draw(v3d::ui::Immediate* ui, std::size_t editor, const boost::shared_ptr<Mesh>& mesh, const Numbers& numbers) {
    State& state = states_[editor];
    // a copy, since a change made on the way down gives the item another stack
    const scene::deform::Stack stack = mesh->deformers();
    const std::vector<scene::deform::Deformer>& each = stack.deformers();
    std::erase_if(state.names, [&each](const auto& held) { return std::ranges::find(each, held.first, &scene::deform::Deformer::id) == each.end(); });
    for (std::size_t place = 0; place < each.size(); place++) {
        ui->pushId("deformer " + std::to_string(each[place].id));
        row(ui, mesh, { .deformer = each[place], .place = place, .count = each.size() }, numbers, &state);
        ui->popId();
    }
    add(ui, mesh);
}

/**
 **/
void StackRows::row(v3d::ui::Immediate* ui, const boost::shared_ptr<Mesh>& mesh, const Placed& placed, const Numbers& numbers, State* state) const {
    const Subject subject{ .scene = parts_.document->scene(), .mesh = mesh, .deformer = placed.deformer.name };
    const Record record = recordOf(placed.deformer);
    const auto image = [this](const std::string& source) { return icons_ ? icons_(source) : v3d::ui::Image(); };
    bool open = !state->folded.contains(record.id);
    bool switched = false;
    if (ui->treeRow(record.name, { .depth = 0, .open = &open, .icon = image(record.icon), .iconTint = TINT, .dimmed = !record.on,
        .end = image(record.on ? "icon:eye" : "icon:eye-closed"), .endClicked = &switched })) {
        open = !open;
    }
    if (open) {
        state->folded.erase(record.id);
    } else {
        state->folded.insert(record.id);
    }
    if (switched) {
        parts_.settle();
        parts_.report(parts_.document->deform(command::Deform::enable(subject, !record.on)));
    }
    if (!open) {
        return;
    }
    if (const std::optional<std::string> named = state->names[record.id].draw(ui, "Name", { .id = "name", .name = record.name })) {
        parts_.settle();
        parts_.report(parts_.document->deform(command::Deform::rename(subject, *named)));
        // what is drawn under the old name has no deformer to change
        return;
    }
    if (placed.deformer.kind->binds()) {
        bool listed = !state->unlisted.contains(record.id);
        skin_.draw(ui, subject, placed.deformer, &listed);
        if (listed) {
            state->unlisted.erase(record.id);
        } else {
            state->unlisted.insert(record.id);
        }
    }
    refersTo(ui, subject, placed.deformer);
    const scene::Curves curves = subject.scene->curves(mesh->id());
    for (const auto& [setting, value] : placed.deformer.numbers) {
        const std::string path = scene::deform::Stack::path(record.id, setting);
        numbers({ path });
        if (const auto driven = curves.find(path); driven != curves.end()) {
            ui->textDisabled(document::counted(driven->second.keys().size(), "key", "keys"));
        }
    }
    buttons(ui, subject, placed);
}

/**
 **/
void StackRows::buttons(v3d::ui::Immediate* ui, const Subject& subject, const Placed& placed) const {
    const auto button = [ui](const std::string& label, bool able) {
        if (!able) {
            ui->beginDisabled();
        }
        const bool clicked = ui->smallButton(label);
        if (!able) {
            ui->endDisabled();
        }
        return clicked && able;
    };
    const bool earlier = button("Move Up", placed.place > 0);
    ui->sameLine();
    const bool later = button("Move Down", placed.place + 1 < placed.count);
    ui->sameLine();
    const bool gone = button("Remove", true);
    if (earlier || later) {
        parts_.settle();
        parts_.report(parts_.document->deform(command::Deform::reorder(subject, earlier ? placed.place - 1 : placed.place + 1)));
    } else if (gone) {
        parts_.settle();
        parts_.report(parts_.document->deform(command::Deform::remove(subject)));
    }
}

/**
 **/
void StackRows::refersTo(v3d::ui::Immediate* ui, const Subject& subject, const scene::deform::Deformer& deformer) const {
    if (deformer.kind->blends()) {
        const std::vector<std::string> targets = scene::deform::targetsOf(subject.mesh->geometry()->attributes());
        const std::size_t chosen = static_cast<std::size_t>(std::distance(targets.begin(), std::ranges::find(targets, deformer.target)));
        if (targets.empty()) {
            ui->textDisabled("The mesh has no target");
        } else if (const std::optional<std::size_t> picked = pick(ui, "Target", targets, chosen)) {
            parts_.settle();
            parts_.report(parts_.document->deform(command::blend::Change::use(subject, targets[*picked])));
        }
    } else if (deformer.kind->wraps()) {
        surface(ui, subject, deformer);
    } else if (deformer.kind->refers() == scene::item::Item::Kind::Lattice) {
        const std::vector<boost::shared_ptr<Lattice>> lattices = others<Lattice>(*subject.scene);
        if (lattices.empty()) {
            ui->textDisabled("The scene has no lattice");
        } else if (const boost::shared_ptr<Lattice> picked = pick(ui, "Lattice", lattices, deformer.item)) {
            parts_.settle();
            parts_.report(parts_.document->deform(
                command::lattice::use({ .scene = subject.scene, .mesh = subject.mesh, .deformer = subject.deformer }, picked)));
        }
    }
}

/**
 **/
void StackRows::surface(v3d::ui::Immediate* ui, const Subject& subject, const scene::deform::Deformer& deformer) const {
    const std::vector<boost::shared_ptr<Mesh>> meshes = others<Mesh>(*subject.scene, subject.mesh);
    if (meshes.empty()) {
        ui->textDisabled("The scene has no other mesh");
        return;
    }
    if (const boost::shared_ptr<Mesh> picked = pick(ui, "Surface", meshes, deformer.item)) {
        parts_.settle();
        parts_.report(parts_.document->deform(command::Deform::bind(subject, picked)));
        return;
    }
    const bool follows = std::ranges::any_of(meshes, [&deformer](const boost::shared_ptr<Mesh>& each) { return each->documentId() == deformer.item; });
    if (!follows) {
        return;
    }
    if (const std::expected<void, v3d::type::Failure> fits = scene::deform::wrap::fitting(*subject.scene, *subject.mesh, deformer); !fits) {
        ui->textWrapped(fits.error().reason);
    }
    if (ui->smallButton(deformer.binding ? "Bind Again" : "Bind")) {
        parts_.settle();
        parts_.report(parts_.document->deform(command::Deform::bind(subject, nullptr)));
    }
}

/**
 **/
void StackRows::add(v3d::ui::Immediate* ui, const boost::shared_ptr<Mesh>& mesh) const {
    const Subject subject{ .scene = parts_.document->scene(), .mesh = mesh };
    const v3d::brep::BRep& geometry = *mesh->geometry();
    ui->text("Add");
    ui->pushId("add");
    const std::vector<std::string> targets = scene::deform::targetsOf(geometry.attributes());
    if (!targets.empty()) {
        if (const std::optional<std::size_t> picked = pick(ui, "Blend Shape", targets, targets.size())) {
            parts_.settle();
            parts_.report(parts_.document->deform(command::blend::Change::use(subject, targets[*picked])));
        }
    }
    const std::vector<boost::shared_ptr<Mesh>> meshes = others<Mesh>(*subject.scene, mesh);
    std::vector<boost::shared_ptr<Mesh>> alike;
    std::ranges::copy_if(meshes, std::back_inserter(alike), [&geometry](const boost::shared_ptr<Mesh>& each) {
        return each->geometry()->vertexCount() == geometry.vertexCount() && each->geometry()->faceCount() == geometry.faceCount();
    });
    if (!alike.empty()) {
        if (const boost::shared_ptr<Mesh> picked = pick(ui, "Shape of", alike, 0)) {
            parts_.settle();
            parts_.report(parts_.document->deform(command::blend::Change::from(subject, picked, std::string())));
        }
    }
    const std::vector<boost::shared_ptr<Lattice>> lattices = others<Lattice>(*subject.scene);
    std::vector<std::string> names{ "New Lattice" };
    for (const boost::shared_ptr<Lattice>& each : lattices) {
        names.push_back(Outliner::label(*each));
    }
    if (const std::optional<std::size_t> picked = pick(ui, "Lattice", names, names.size())) {
        parts_.settle();
        parts_.report(parts_.document->deform(*picked == 0 ? command::lattice::fit(subject.scene, { mesh }, scene::item::lattice::Cage()) :
            command::lattice::use({ .scene = subject.scene, .mesh = mesh }, lattices[*picked - 1])));
    }
    if (!meshes.empty()) {
        if (const boost::shared_ptr<Mesh> picked = pick(ui, "Wrap Round", meshes, 0)) {
            parts_.settle();
            parts_.report(parts_.document->deform(command::Deform::bind(subject, picked)));
        }
    }
    // a skin that is there has a list of its own, and binding again would change it
    const bool skinned = std::ranges::any_of(mesh->deformers().deformers(), [](const scene::deform::Deformer& each) { return each.kind->binds(); });
    if (!skinned) {
        skin_.bindTo(ui, "Skin", subject);
    }
    ui->popId();
}

/**
 **/
void StackRows::forget(std::size_t editor) {
    states_.erase(editor);
}

};  // namespace v3d::editor::control::deform
