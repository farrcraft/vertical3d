/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "PropertiesEditor.h"

#include <api/brep/Assign.h>
#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/Layer.h>
#include <api/ui/Image.h>
#include <api/ui/Immediate.h>
#include <vertical3d/src/command/Attribute.h>
#include <vertical3d/src/command/Edit.h>
#include <vertical3d/src/command/figure/Change.h>
#include <vertical3d/src/command/Keyed.h>
#include <vertical3d/src/command/Reorder.h>
#include <vertical3d/src/command/Stack.h>
#include <vertical3d/src/control/constraint/ConstraintRows.h>
#include <vertical3d/src/control/deform/Parts.h>
#include <vertical3d/src/control/deform/StackRows.h>
#include <vertical3d/src/control/figure/properties/Widgets.h>
#include <vertical3d/src/control/Outliner.h>
#include <vertical3d/src/control/rig/Parts.h>
#include <vertical3d/src/control/Text.h>
#include <vertical3d/src/document/Counted.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/document/Outcome.h>
#include <vertical3d/src/scene/constraint/Constraint.h>
#include <vertical3d/src/scene/constraint/List.h>
#include <vertical3d/src/scene/deform/Deformer.h>
#include <vertical3d/src/scene/deform/Stack.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/item/Camera.h>
#include <vertical3d/src/scene/item/Components.h>
#include <vertical3d/src/scene/item/Curve.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/lattice/Cage.h>
#include <vertical3d/src/scene/item/lattice/Lattice.h>
#include <vertical3d/src/scene/item/Light.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Properties.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/scene/Units.h>
#include <vertical3d/src/selection/ChosenSlots.h>
#include <vertical3d/src/tool/MeshSettings.h>
#include <vertical3d/src/tool/WeightBrush.h>
#include <vertical3d/src/view/OverlayLook.h>
#include <vertical3d/src/view/weight/Shown.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <functional>
#include <iterator>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::control {

namespace {

/**
 * The colours a row of x, y and z leads each field's letter with, the axes' as the views draw them.
 **/
constexpr std::array<glm::vec4, 3> AXES = { view::OverlayLook::X_AXIS, view::OverlayLook::Y_AXIS, view::OverlayLook::Z_AXIS };

/**
 * The group of a constraint's numbers that are not along an axis.
 **/
constexpr const char* CONSTRAINT = "Constraint";

/**
 * The name of a constraint's setting, without the constraint's id.
 **/
std::string settingOf(const std::string& path) {
    return path.substr(path.find('.', path.find('.') + 1) + 1);
}

/**
 * A setting's name as a person reads it, such as "Offset Scale" for offset.scale.
 **/
std::string titled(std::string setting) {
    std::ranges::replace(setting, '.', '_');
    return figure::properties::Widgets::titled(setting);
}

/**
 * How one number of a constraint is shown. One along an axis has the axis's letter.
 **/
PropertiesEditor::Field constrained(const std::string& path, float speed) {
    const std::string setting = settingOf(path);
    // a turn is dragged as an item's own is
    constexpr float TURN = 0.5F;
    for (const auto& [end, label] : { std::pair{ ".x", "X" }, std::pair{ ".y", "Y" }, std::pair{ ".z", "Z" } }) {
        if (setting.ends_with(end)) {
            return { .group = titled(setting.substr(0, setting.size() - 2)), .label = label, .speed = setting.starts_with("offset.rotation") ? TURN : speed };
        }
    }
    return { .group = CONSTRAINT, .label = titled(setting), .speed = speed };
}

};  // namespace

/**
 **/
PropertiesEditor::Field PropertiesEditor::field(const std::string& path) {
    const auto found = fields().find(path);
    if (found == fields().end()) {
        return { .group = std::string(), .label = path, .speed = DEFAULT_SPEED };
    }
    return found->second;
}

/**
 **/
PropertiesEditor::Field PropertiesEditor::field(const scene::item::Item& item, const std::string& path) {
    if (const std::optional<scene::item::lattice::Cage::Part> part = scene::item::lattice::Cage::partAt(path)) {
        return { .group = "Point " + std::to_string(part->point), .label = std::string(1, "XYZ"[part->axis]), .speed = DEFAULT_SPEED };
    }
    if (item.kind() == scene::item::Item::Kind::Mesh) {
        for (const scene::deform::Deformer& deformer : static_cast<const scene::item::Mesh&>(item).deformers().deformers()) {
            for (const auto& [setting, value] : deformer.numbers) {
                if (scene::deform::Stack::path(deformer.id, setting) == path) {
                    return { .group = deformer.name, .label = figure::properties::Widgets::titled(setting), .speed = DEFAULT_SPEED };
                }
            }
        }
    }
    return scene::constraint::List::owns(path) ? constrained(path, DEFAULT_SPEED) : field(path);
}

/**
 **/
PropertiesEditor::PropertiesEditor(const boost::shared_ptr<document::Document>& document, const Report& report) :
    document_(document),
    report_(report),
    history_(document->history()),
    stack_(deforming()),
    lattice_(deforming()),
    constraints_(deforming()),
    rig_(deforming()),
    sections_(document, [this](const document::Outcome& outcome) { run(outcome); }) {
}

/**
 **/
deform::Parts PropertiesEditor::deforming() {
    return { .document = document_, .report = [this](const document::Outcome& outcome) { run(outcome); }, .settle = [this]() { finish(); } };
}

/**
 **/
void PropertiesEditor::slots(const boost::shared_ptr<selection::ChosenSlots>& slots) {
    sections_.slots(slots);
}

/**
 **/
void PropertiesEditor::commands(const std::function<void(const std::string& command)>& run) {
    sections_.commands(run);
    rig::Parts shared = rig_.parts();
    shared.run = run;
    rig_.share(shared);
}

/**
 **/
void PropertiesEditor::weights(const boost::shared_ptr<view::weight::Shown>& shown, const boost::shared_ptr<tool::WeightBrush>& brush) {
    rig::Parts shared = rig_.parts();
    shared.shown = shown;
    shared.brush = brush;
    rig_.share(shared);
    stack_.brush(brush);
}

/**
 **/
void PropertiesEditor::meshes(const boost::shared_ptr<tool::MeshSettings>& settings) {
    sections_.meshes(settings);
}

/**
 **/
void PropertiesEditor::icons(const deform::StackRows::Icons& resolve) {
    stack_.icons(resolve);
    constraints_.icons(resolve);
    rig::Parts shared = rig_.parts();
    shared.icons = resolve;
    rig_.share(shared);
}

/**
 **/
void PropertiesEditor::run(const document::Outcome& outcome) const {
    if (report_) {
        report_(outcome);
    }
}

/**
 **/
void PropertiesEditor::draw(v3d::ui::Immediate* ui, std::size_t editor, const glm::vec4& region) {
    const boost::shared_ptr<scene::Scene>& scene = document_->scene();
    scene_ = scene;
    editor_ = editor;
    const std::string id = "properties " + std::to_string(editor);
    ui->region(id, { .position = glm::vec2(region.x, region.y), .size = glm::vec2(region.z, region.w) }, 1.0F);
    ui->pushId(id);
    sections_.begin(editor);
    rig_.begin(editor);
    const scene::Items selected = scene->selection();
    // an edit whose item is no longer shown cannot end at its field, so it ends here
    if (pending_ && (selected.size() != 1 || !edits(*scene, *selected.front(), *pending_->item))) {
        finish();
    }
    if (painting_) {
        const boost::shared_ptr<scene::item::Mesh> shown = selected.size() == 1 ? scene::item::as<scene::item::Mesh>(selected.front()) : nullptr;
        if (!shown || shown->geometry() != painting_->mesh) {
            finishAttributes();
        }
    }
    if (selected.empty()) {
        sceneSettings(ui, scene);
    } else if (selected.size() > 1) {
        ui->textDisabled(std::to_string(selected.size()) + " items are selected");
    } else {
        const boost::shared_ptr<scene::item::Item>& item = selected.front();
        ui->tabBar("tabs");
        if (ui->tab("Item")) {
            itemTab(ui, scene, item);
        }
        if (item->kind() == scene::item::Item::Kind::Mesh && ui->tab("Mesh")) {
            meshCounts(ui, *scene, item);
        }
        if (ui->tab("Keys")) {
            keys(ui, *scene, *item);
        }
        ui->endTabBar();
    }
    sections_.end();
    rig_.end();
    ui->popId();
    ui->endRegion();
}

/**
 **/
PropertiesEditor::Seen PropertiesEditor::see(const scene::Scene& scene, const boost::shared_ptr<scene::item::Item>& item) {
    // the angles shown are kept closest to the last ones, so a drag through a half turn does
    // not jump to the other set of angles that give the same rotation
    if (turned_ != item) {
        turned_ = item;
        angles_ = glm::vec3(0.0F);
    }
    Seen seen{ .pose = scene.evaluate().pose(*item), .length = scene.length() };
    seen.values = values(item->kind(), seen.pose, angles_);
    if (item->kind() != scene::item::Item::Kind::Joint2D) {
        angles_ = glm::vec3(seen.values.at("rotation.x"), seen.values.at("rotation.y"), seen.values.at("rotation.z"));
    }
    return seen;
}

/**
 **/
PropertiesEditor::Seen PropertiesEditor::other(const scene::Scene& scene, const scene::item::Item& item) {
    Seen seen{ .pose = scene.evaluate().pose(item), .length = scene.length() };
    seen.values = values(item.kind(), seen.pose, glm::vec3(0.0F));
    return seen;
}

/**
 **/
bool PropertiesEditor::edits(const scene::Scene& scene, const scene::item::Item& shown, const scene::item::Item& edited) {
    return &shown == &edited || constraint::ConstraintRows::holders(scene, shown).contains(edited.documentId());
}

/**
 **/
void PropertiesEditor::itemTab(v3d::ui::Immediate* ui, const boost::shared_ptr<scene::Scene>& scene, const boost::shared_ptr<scene::item::Item>& item) {
    const scene::item::Item::Kind kind = item->kind();
    const Seen seen = see(*scene, item);
    std::vector<std::string> placed;
    std::vector<std::string> own;
    for (const std::string& path : scene::properties(kind)) {
        const bool placing = path.starts_with("translation.") || path.starts_with("rotation") || path.starts_with("scale.") || path.starts_with("shear.");
        (placing ? placed : own).push_back(path);
    }
    const auto folding = [this, ui](const std::string& title) { return heading(ui, title); };
    if (sections_.chosen(ui, item, folding)) {
        ui->separator();
        if (const std::optional<command::figure::Change::Subject> part = sections_.mesh(item)) {
            // the item has a name of its own further down
            ui->pushId("weighed");
            rig_.weights(ui, { .scene = scene, .part = part }, folding);
            ui->popId();
            ui->separator();
        }
    }
    if (heading(ui, "Transform")) {
        numbers(ui, item, seen, placed);
    }
    sections_.own(ui, item, folding);
    rig_.own(ui, item, folding);
    // what else a kind has of its own is headed by the kind's name
    if (!own.empty() || kind == scene::item::Item::Kind::Curve) {
        ui->separator();
        if (heading(ui, scene::item::name(kind))) {
            numbers(ui, item, seen, own);
            settings(ui, item);
        }
    }
    const deform::Numbers bending = [&](const std::vector<std::string>& paths) { numbers(ui, item, seen, paths); };
    if (const boost::shared_ptr<scene::item::Mesh> mesh = scene::item::as<scene::item::Mesh>(item)) {
        ui->separator();
        if (heading(ui, "Deformers")) {
            stack_.draw(ui, editor_, mesh, bending);
        }
    } else if (const boost::shared_ptr<scene::item::lattice::Lattice> lattice = scene::item::as<scene::item::lattice::Lattice>(item)) {
        ui->separator();
        if (heading(ui, scene::item::name(kind))) {
            lattice_.draw(ui, lattice, bending);
        }
    }
    ui->separator();
    if (heading(ui, "Item")) {
        itemSettings(ui, scene, item);
    }
    // no constraint can pose or follow a 2D joint
    if (kind == scene::item::Item::Kind::Joint2D) {
        return;
    }
    ui->separator();
    if (heading(ui, "Constraints")) {
        constraints_.draw(ui, editor_, item, [&](const boost::shared_ptr<scene::item::Item>& holder, const std::vector<std::string>& paths) {
            numbers(ui, holder, holder == item ? seen : other(*scene, *holder), paths);
        });
    }
}

/**
 **/
bool PropertiesEditor::heading(v3d::ui::Immediate* ui, const std::string& title) {
    std::set<std::string>& folded = folded_[editor_];
    bool open = !folded.contains(title);
    const bool shown = ui->heading(title, &open);
    if (open) {
        folded.erase(title);
    } else {
        folded.insert(title);
    }
    return shown;
}

/**
 **/
void PropertiesEditor::itemSettings(v3d::ui::Immediate* ui, const boost::shared_ptr<scene::Scene>& scene, const boost::shared_ptr<scene::item::Item>& item) {
    std::string name = item->name();
    if (ui->textField("Name", &name, v3d::ui::Immediate::FieldLook{ .icon = v3d::ui::Image(), .labelled = true, .limit = 0 })) {
        begin(item, "rename");
        item->name(name);
    }
    if (ui->itemFinished()) {
        finish();
    }

    // an item can go beneath any other but itself and what is beneath it
    const boost::shared_ptr<scene::item::Item> current = scene->parent(item->id());
    scene::Items offered{ nullptr };
    std::vector<std::string> names{ "None" };
    int chosen = 0;
    for (const boost::shared_ptr<scene::item::Item>& other : scene->items()) {
        const scene::Items above = scene->ancestors(other->id());
        if (other == item || std::ranges::find(above, item) != above.end()) {
            continue;
        }
        if (other == current) {
            chosen = static_cast<int>(offered.size());
        }
        offered.push_back(other);
        names.push_back(Outliner::label(*other));
    }
    if (ui->combo("Parent", &chosen, names) && chosen >= 0 && static_cast<std::size_t>(chosen) < offered.size()) {
        finish();
        const boost::shared_ptr<scene::item::Item>& parent = offered[static_cast<std::size_t>(chosen)];
        if (parent != current) {
            run(document_->reparent(item, parent));
        }
    }

    scene::item::Item::Shown shown = item->shown();
    if (ui->checkbox("Shown in renders", &shown.renders)) {
        finish();
        run(document_->renders({ item }, shown.renders));
    }
}

/**
 **/
void PropertiesEditor::numbers(v3d::ui::Immediate* ui, const boost::shared_ptr<scene::item::Item>& item, const Seen& seen,
    const std::vector<std::string>& paths) {
    for (std::size_t at = 0; at < paths.size();) {
        const std::string group = field(*item, paths[at]).group;
        std::size_t end = at;
        while (end < paths.size() && field(*item, paths[end]).group == group) {
            end++;
        }
        if (!scene::deform::Stack::owns(paths[at]) && group != CONSTRAINT) {
            ui->text(group);
        }
        // a group along x and y, or along x, y and z, shares one row, each field an equal part of
        // it, edged in its axis's colour
        const std::size_t count = end - at;
        const bool axes = count > 1 && count <= AXES.size() && paths[at].ends_with(".x") && paths[at + 1].ends_with(".y") &&
            (count == 2 || paths[at + 2].ends_with(".z"));
        const float share = (ui->rowWidth() - (static_cast<float>(count - 1) * ui->dressing().spacing)) / static_cast<float>(count);
        for (std::size_t index = at; index < end; index++) {
            v3d::ui::Immediate::NumberLook look{ .labelColour = std::nullopt, .unit = unit(paths[index], seen.length) };
            if (axes) {
                if (index > at) {
                    ui->sameLine();
                }
                ui->nextItemWidth(share);
                look.labelColour = AXES[index - at];
                look.edge = AXES[index - at];
            }
            number(ui, item, seen, paths[index], look);
        }
        if (group == "Rotation" && item->kind() != scene::item::Item::Kind::Joint2D) {
            order(ui, item);
        }
        at = end;
    }
}

/**
 **/
void PropertiesEditor::number(v3d::ui::Immediate* ui, const boost::shared_ptr<scene::item::Item>& item, const Seen& seen,
    const std::string& path, const v3d::ui::Immediate::NumberLook& look) {
    const Field named = field(*item, path);
    ui->pushId(path);
    float value = seen.values.at(path);
    if (ui->dragFloat(named.label, &value, named.speed, look)) {
        begin(item, "edit " + lower(named.group));
        std::map<std::string, float> set;
        if (path.starts_with("rotation.")) {
            // a rotation is set whole, so the angles not dragged are given as they are shown
            set = { { "rotation.x", angles_.x }, { "rotation.y", angles_.y }, { "rotation.z", angles_.z } };
        }
        set[path] = value;
        command::Edit::Values wanted = command::Edit::of(*item);
        wanted.pose = posed(item->kind(), seen.pose, set);
        if (valid(*item, wanted)) {
            command::Edit::apply(item.get(), wanted);
        }
    }
    if (ui->itemFinished()) {
        finish();
    }
    ui->popId();
}

/**
 **/
void PropertiesEditor::order(v3d::ui::Immediate* ui, const boost::shared_ptr<scene::item::Item>& item) {
    const auto& orders = scene::item::Item::ORDERS;
    std::vector<std::string> names;
    names.reserve(orders.size());
    for (const scene::item::Item::Order each : orders) {
        names.emplace_back(scene::item::name(each));
    }
    int chosen = static_cast<int>(std::distance(orders.begin(), std::ranges::find(orders, item->order())));
    if (ui->combo("Order", &chosen, names) && chosen >= 0 && static_cast<std::size_t>(chosen) < orders.size()) {
        finish();
        const scene::item::Item::Order picked = orders[static_cast<std::size_t>(chosen)];
        if (picked != item->order()) {
            run(document_->reorder({ item }, picked, command::Reorder::Keep::Angles));
        }
    }
}

/**
 **/
void PropertiesEditor::sceneSettings(v3d::ui::Immediate* ui, const boost::shared_ptr<scene::Scene>& scene) {
    ui->text("Scene");
    std::vector<std::string> names;
    int chosen = 0;
    for (std::size_t index = 0; index < scene::LENGTHS.size(); index++) {
        names.emplace_back(scene::name(scene::LENGTHS[index]));
        if (scene::LENGTHS[index] == scene->length()) {
            chosen = static_cast<int>(index);
        }
    }
    if (ui->combo("Unit", &chosen, names) && chosen >= 0 && static_cast<std::size_t>(chosen) < scene::LENGTHS.size()) {
        const scene::Length unit = scene::LENGTHS[static_cast<std::size_t>(chosen)];
        if (unit != scene->length()) {
            run(document_->units(unit));
        }
    }
}

/**
 **/
void PropertiesEditor::meshCounts(v3d::ui::Immediate* ui, const scene::Scene& scene, const boost::shared_ptr<scene::item::Item>& item) {
    const boost::shared_ptr<scene::item::Mesh> mesh = scene::item::as<scene::item::Mesh>(item);
    if (!mesh) {
        return;
    }
    ui->text("Vertices " + std::to_string(mesh->geometry()->vertexCount()));
    ui->text("Faces " + std::to_string(mesh->geometry()->faceCount()));
    const std::size_t sharing = scene.sharing(mesh->geometry().get()).size();
    if (sharing > 1) {
        ui->text("Shared by " + document::counted(sharing, "item", "items"));
        if (ui->button("Make Unique")) {
            run(document_->makeUnique({ item }));
        }
    }
    meshAttributes(ui, scene, *mesh);
    ui->separator();
    rig_.weights(ui, { .scene = document_->scene(), .mesh = mesh }, [this, ui](const std::string& title) { return heading(ui, title); });
}

/**
 **/
void PropertiesEditor::meshAttributes(v3d::ui::Immediate* ui, const scene::Scene& scene, const scene::item::Mesh& item) {
    const boost::shared_ptr<v3d::brep::BRep>& mesh = item.geometry();
    using Component = scene::item::Component;
    for (const auto& [kind, singular, plural] : { std::tuple{ Component::Vertex, "vertex", "vertices" }, std::tuple{ Component::Edge, "edge", "edges" },
        std::tuple{ Component::Face, "face", "faces" } }) {
        const std::vector<v3d::brep::Index> parts = command::attributeParts(scene, item, kind);
        if (parts.empty()) {
            continue;
        }
        ui->separator();
        ui->pushId(plural);
        ui->text(document::counted(parts.size(), singular, plural) + " selected");
        if (kind != Component::Face) {
            const v3d::brep::Domain domain = kind == Component::Edge ? v3d::brep::Domain::Edge : v3d::brep::Domain::Point;
            const Field named{ .group = "Crease", .label = "Crease", .speed = CREASE_SPEED };
            attributeNumber(ui, mesh, named, v3d::brep::creaseOf(*mesh, domain, parts), "crease",
                [&mesh, domain, &parts](float value) { std::ignore = v3d::brep::setCrease(*mesh, domain, parts, value); });
        }
        if (kind != Component::Edge) {
            const v3d::brep::Domain domain = kind == Component::Vertex ? v3d::brep::Domain::Point : v3d::brep::Domain::Face;
            const glm::vec4 shown = v3d::brep::colorOf(*mesh, domain, parts);
            ui->text("Colour");
            for (const auto& [channel, label] : { std::pair{ 0, "Red" }, std::pair{ 1, "Green" }, std::pair{ 2, "Blue" } }) {
                const Field named{ .group = "Colour", .label = label, .speed = COLOUR_SPEED };
                attributeNumber(ui, mesh, named, shown[channel], "color", [&mesh, domain, &parts, shown, channel](float value) {
                    glm::vec4 painted = shown;
                    painted[channel] = value;
                    std::ignore = v3d::brep::setColor(*mesh, domain, parts, painted);
                });
            }
        }
        ui->popId();
    }
}

/**
 **/
void PropertiesEditor::attributeNumber(v3d::ui::Immediate* ui, const boost::shared_ptr<v3d::brep::BRep>& mesh, const Field& named, float value,
    const std::string& what, const std::function<void(float value)>& write) {
    ui->pushId(named.label);
    float dragged = value;
    if (ui->dragFloat(named.label, &dragged, named.speed)) {
        beginAttributes(mesh, what);
        write(dragged);
    }
    if (ui->itemFinished()) {
        finishAttributes();
    }
    ui->popId();
}

/**
 **/
void PropertiesEditor::keys(v3d::ui::Immediate* ui, const scene::Scene& scene, const scene::item::Item& item) {
    const scene::Curves curves = scene.curves(item.id());
    if (curves.empty()) {
        ui->textDisabled("No keys");
        return;
    }
    const scene::constraint::List constraints = scene.constraints();
    for (const auto& [path, curve] : curves) {
        Field named = field(item, path);
        for (const scene::constraint::Constraint& each : constraints.constraints()) {
            if (path == scene::constraint::List::path(each.id, settingOf(path))) {
                named.group = named.group == CONSTRAINT ? each.name : each.name + " " + named.group;
            }
        }
        const std::size_t count = curve.keys().size();
        ui->text(named.group + " " + named.label + "  " + document::counted(count, "key", "keys"));
    }
}

/**
 **/
std::string PropertiesEditor::unit(const std::string& path, scene::Length length) {
    if (scene::constraint::List::owns(path)) {
        const std::string setting = settingOf(path);
        if (setting.starts_with("offset.translation.")) {
            return " " + std::string(scene::symbol(length));
        }
        return setting.starts_with("offset.rotation.") ? "°" : "";
    }
    if (path.starts_with("translation.") || path == "lens.near" || path == "lens.far" || path == "lens.extent") {
        return " " + std::string(scene::symbol(length));
    }
    if (path.starts_with("rotation") || path.starts_with("shear.") || path == "lens.fov") {
        return "°";
    }
    if (path == "emission.cone" || path == "emission.delta") {
        return " rad";
    }
    return std::string();
}

/**
 **/
void PropertiesEditor::settings(v3d::ui::Immediate* ui, const boost::shared_ptr<scene::item::Item>& item) {
    command::Edit::Values wanted = command::Edit::of(*item);
    bool changed = false;
    std::string what;
    switch (item->kind()) {
        case scene::item::Item::Kind::Camera: {
            int chosen = wanted.pose.lens.projection == scene::item::Camera::Projection::Orthographic ? 1 : 0;
            if (ui->combo("Projection", &chosen, { "Perspective", "Orthographic" })) {
                wanted.pose.lens.projection = chosen == 1 ? scene::item::Camera::Projection::Orthographic : scene::item::Camera::Projection::Perspective;
                changed = true;
                what = "edit projection";
            }
            break;
        }
        case scene::item::Item::Kind::Light: {
            int chosen = static_cast<int>(wanted.pose.emission.type);
            if (ui->combo("Type", &chosen, { "Point", "Distant", "Spot" })) {
                wanted.pose.emission.type = static_cast<scene::item::Light::Type>(chosen);
                changed = true;
                what = "edit light type";
            }
            break;
        }
        case scene::item::Item::Kind::Curve: {
            ui->text("Render");
            changed = ui->checkbox("Ribbons", &wanted.style.renders);
            what = "edit render";
            if (ui->dragFloat("Width", &wanted.style.width, WIDTH_SPEED) && valid(*item, wanted)) {
                begin(item, "edit width");
                command::Edit::apply(item.get(), wanted);
            }
            if (ui->itemFinished()) {
                finish();
            }
            break;
        }
        case scene::item::Item::Kind::Mesh:
        case scene::item::Item::Kind::Group:
        case scene::item::Item::Kind::Joint:
        case scene::item::Item::Kind::Joint2D:
        case scene::item::Item::Kind::Figure:
        case scene::item::Item::Kind::Lattice:
            break;
    }
    // a choice is a whole edit, which ends as it is made
    if (changed && valid(*item, wanted)) {
        begin(item, what);
        command::Edit::apply(item.get(), wanted);
        finish();
    }
}

/**
 **/
void PropertiesEditor::begin(const boost::shared_ptr<scene::item::Item>& item, const std::string& what) {
    if (pending_ && pending_->item != item) {
        finish();
    }
    if (!pending_) {
        pending_ = Pending{ .scene = scene_, .item = item, .before = command::Edit::of(*item), .what = what,
            .clears = history_ ? history_->clears() : 0 };
    }
}

/**
 **/
void PropertiesEditor::finish() {
    if (!pending_) {
        return;
    }
    if (history_ && history_->clears() != pending_->clears) {
        pending_.reset();
        return;
    }
    // a name is free to match another while it is typed, and is made unique when the edit ends
    if (pending_->scene) {
        const std::string name = pending_->scene->available(pending_->item->name(), *pending_->item);
        if (name != pending_->item->name()) {
            pending_->item->name(name);
        }
    }
    if (!command::Edit::same(pending_->before, command::Edit::of(*pending_->item)) && history_) {
        const command::Keyed::Change change{ .item = pending_->item, .before = pending_->before.pose, .after = scene::pose(*pending_->item) };
        history_->push(command::Keyed::record(pending_->scene, boost::make_shared<command::Edit>(pending_->item, pending_->before, pending_->what), { change }));
    }
    pending_.reset();
}

/**
 **/
void PropertiesEditor::beginAttributes(const boost::shared_ptr<v3d::brep::BRep>& mesh, const std::string& what) {
    if (painting_ && painting_->mesh != mesh) {
        finishAttributes();
    }
    if (!painting_) {
        painting_ = PendingAttributes{ .mesh = mesh, .before = mesh->attributes(), .what = what, .clears = history_ ? history_->clears() : 0 };
    }
}

/**
 **/
void PropertiesEditor::finishAttributes() {
    if (!painting_) {
        return;
    }
    const bool cleared = history_ && history_->clears() != painting_->clears;
    if (!cleared && history_ && !(painting_->mesh->attributes() == painting_->before)) {
        const command::Attribute::Change change{ .mesh = painting_->mesh, .before = painting_->before, .after = painting_->mesh->attributes() };
        history_->push(boost::make_shared<command::Attribute>(std::vector<command::Attribute::Change>{ change }, painting_->what));
    }
    painting_.reset();
}

/**
 **/
const std::map<std::string, PropertiesEditor::Field>& PropertiesEditor::fields() {
    static const std::map<std::string, PropertiesEditor::Field> each{
        { "translation.x", { "Translation", "X", 0.01F } },
        { "translation.y", { "Translation", "Y", 0.01F } },
        { "translation.z", { "Translation", "Z", 0.01F } },
        { "rotation.x", { "Rotation", "X", 0.5F } },
        { "rotation.y", { "Rotation", "Y", 0.5F } },
        { "rotation.z", { "Rotation", "Z", 0.5F } },
        { "rotation", { "Rotation", "Angle", 0.5F } },
        { "scale.x", { "Scale", "X", 0.01F } },
        { "scale.y", { "Scale", "Y", 0.01F } },
        { "scale.z", { "Scale", "Z", 0.01F } },
        { "shear.x", { "Shear", "X", 0.5F } },
        { "shear.y", { "Shear", "Y", 0.5F } },
        { "lens.fov", { "Lens", "Field of View", 0.1F } },
        { "lens.extent", { "Lens", "Extent", 0.01F } },
        { "lens.near", { "Lens", "Near", 0.01F } },
        { "lens.far", { "Lens", "Far", 1.0F } },
        { "emission.intensity", { "Emission", "Intensity", 0.05F } },
        { "emission.red", { "Emission", "Red", 0.005F } },
        { "emission.green", { "Emission", "Green", 0.005F } },
        { "emission.blue", { "Emission", "Blue", 0.005F } },
        { "emission.cone", { "Emission", "Cone", 0.005F } },
        { "emission.delta", { "Emission", "Soft Edge", 0.005F } },
    };
    return each;
}

/**
 **/
bool PropertiesEditor::valid(const scene::item::Item& item, const command::Edit::Values& values) {
    return scene::valid(item, values.pose) && (item.kind() != scene::item::Item::Kind::Curve || values.style.valid());
}

/**
 **/
void PropertiesEditor::draw(const Drawn& drawn) {
    draw(drawn.ui, drawn.editor->id, drawn.region);
}

/**
 **/
void PropertiesEditor::forget(std::size_t editor) {
    folded_.erase(editor);
    sections_.forget(editor);
    rig_.forget(editor);
    stack_.forget(editor);
    constraints_.forget(editor);
}

};  // namespace v3d::editor::control
