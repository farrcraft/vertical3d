/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "ConstraintRows.h"

#include <api/ui/Image.h>
#include <api/ui/Immediate.h>
#include <vertical3d/src/command/constraint/Change.h>
#include <vertical3d/src/command/constraint/Make.h>
#include <vertical3d/src/control/deform/Parts.h>
#include <vertical3d/src/control/deform/Pick.h>
#include <vertical3d/src/control/Outliner.h>
#include <vertical3d/src/document/Counted.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/scene/constraint/Constraint.h>
#include <vertical3d/src/scene/constraint/Kind.h>
#include <vertical3d/src/scene/constraint/List.h>
#include <vertical3d/src/scene/constraint/Order.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <iterator>
#include <optional>
#include <ranges>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::control::constraint {

namespace {

using command::constraint::Change;
using command::constraint::Follow;
using scene::item::Item;

/**
 * The colour a constraint's icon is tinted.
 **/
constexpr glm::vec4 TINT{ 0.447F, 0.757F, 0.643F, 1.0F };

/**
 * The item of a document id, or an empty pointer.
 **/
boost::shared_ptr<Item> itemOf(const scene::Scene& scene, std::int64_t id) {
    const auto found = std::ranges::find_if(scene.items(), [id](const boost::shared_ptr<Item>& each) { return each->documentId() == id; });
    return found == scene.items().end() ? nullptr : *found;
}

/**
 * What a list calls an item of a document id.
 **/
std::string called(const scene::Scene& scene, std::int64_t id) {
    const boost::shared_ptr<Item> found = itemOf(scene, id);
    return found ? Outliner::label(*found) : "an item that is gone";
}

/**
 * The items that some others can follow: every one that is not a 2D joint, is none of the others
 * and is beneath none of them.
 **/
scene::Items followable(const scene::Scene& scene, const std::vector<std::int64_t>& posed) {
    const auto moves = [&posed](const boost::shared_ptr<Item>& each) { return std::ranges::contains(posed, each->documentId()); };
    scene::Items found;
    for (const boost::shared_ptr<Item>& each : scene.items()) {
        if (each->kind() != Item::Kind::Joint2D && !moves(each) && std::ranges::none_of(scene.ancestors(each->id()), moves)) {
            found.push_back(each);
        }
    }
    return found;
}

std::vector<std::string> labels(const scene::Items& items) {
    std::vector<std::string> names;
    std::ranges::transform(items, std::back_inserter(names), [](const boost::shared_ptr<Item>& each) { return Outliner::label(*each); });
    return names;
}

/**
 * The joints above an item, the nearest first.
 **/
scene::Items jointsAbove(const scene::Scene& scene, const Item& item) {
    scene::Items found = scene.ancestors(item.id());
    std::erase_if(found, [](const boost::shared_ptr<Item>& each) { return each->kind() != Item::Kind::Joint; });
    return found;
}

/**
 * Draw the list of what a constraint can follow, with None first.
 *
 * @param current the document id of what it follows, or 0
 * @return the document id of what is chosen, or 0 for None, on the frame it is chosen
 **/
std::optional<std::int64_t> follow(v3d::ui::Immediate* ui, const std::string& label, const scene::Items& offered, std::int64_t current) {
    std::vector<std::string> names{ "None" };
    std::ranges::copy(labels(offered), std::back_inserter(names));
    const auto at = std::ranges::find(offered, current, [](const boost::shared_ptr<Item>& each) { return each->documentId(); });
    // an item that is gone is none of those listed
    const std::size_t chosen = current == 0 ? 0 : static_cast<std::size_t>(std::distance(offered.begin(), at)) + 1;
    return deform::pick(ui, label, names, chosen).transform([&offered](std::size_t picked) { return picked == 0 ? 0 : offered[picked - 1]->documentId(); });
}

/**
 * A setting's name without the axis it ends in, which the three of one group share.
 **/
std::string groupOf(const std::string& setting) {
    const bool axis = setting.ends_with(".x") || setting.ends_with(".y") || setting.ends_with(".z");
    return axis ? setting.substr(0, setting.size() - 2) : setting;
}

};  // namespace

/**
 **/
ConstraintRows::ConstraintRows(const deform::Parts& parts) :
    parts_(parts) {
}

/**
 **/
void ConstraintRows::icons(const Icons& resolve) {
    icons_ = resolve;
}

/**
 **/
std::string ConstraintRows::iconOf(const scene::constraint::Kind& kind) {
    return "icon:constraint-" + kind.name();
}

/**
 **/
std::set<std::int64_t> ConstraintRows::holders(const scene::Scene& scene, const Item& item) {
    std::set<std::int64_t> found;
    const scene::constraint::List list = scene.constraints();
    for (const Constraint& each : list.constraints()) {
        const std::int64_t id = item.documentId();
        if (each.target == id || each.pole == id || std::ranges::contains(each.items, id)) {
            found.insert(each.items.front());
        }
    }
    return found;
}

/**
 **/
void ConstraintRows::draw(v3d::ui::Immediate* ui, std::size_t editor, const boost::shared_ptr<Item>& item, const Numbers& numbers) {
    State& state = states_[editor];
    // a copy, since a change made on the way down gives the scene another list
    const scene::constraint::List list = parts_.document->scene()->constraints();
    const std::vector<Constraint>& each = list.constraints();
    const auto gone = [&list](std::int64_t id) { return list.at(id) == nullptr; };
    std::erase_if(state.names, [&gone](const auto& held) { return gone(held.first); });
    std::erase_if(state.flipped, gone);
    const std::int64_t id = item->documentId();
    std::vector<std::size_t> posing;
    std::vector<std::size_t> following;
    for (std::size_t place = 0; place < each.size(); place++) {
        if (std::ranges::contains(each[place].items, id)) {
            posing.push_back(place);
        } else if (each[place].target == id || each[place].pole == id) {
            following.push_back(place);
        }
    }
    if (!posing.empty() || !following.empty()) {
        const scene::constraint::Order order(*parts_.document->scene());
        for (const bool poses : { true, false }) {
            const std::vector<std::size_t>& places = poses ? posing : following;
            if (!poses && !places.empty()) {
                ui->text("Followed By");
            }
            for (const std::size_t place : places) {
                ui->pushId("constraint " + std::to_string(each[place].id));
                row(ui, { .constraint = each[place], .poses = poses, .place = place, .count = each.size(), .order = order }, numbers, &state);
                ui->popId();
            }
        }
    }
    add(ui, item, &state);
}

/**
 **/
void ConstraintRows::row(v3d::ui::Immediate* ui, const Placed& placed, const Numbers& numbers, State* state) const {
    const Constraint& constraint = placed.constraint;
    const Subject subject{ .scene = parts_.document->scene(), .constraint = constraint.name };
    const auto image = [this](const std::string& source) { return icons_ ? icons_(source) : v3d::ui::Image(); };
    const bool was = placed.poses != state->flipped.contains(constraint.id);
    bool open = was;
    bool switched = false;
    if (ui->treeRow(constraint.name, { .depth = 0, .open = &open, .icon = image(iconOf(*constraint.kind)), .iconTint = TINT, .dimmed = !constraint.on,
        .end = image(constraint.on ? "icon:eye" : "icon:eye-closed"), .endClicked = &switched })) {
        open = !open;
    }
    if (open != was && state->flipped.erase(constraint.id) == 0) {
        state->flipped.insert(constraint.id);
    }
    if (switched) {
        change([&]() { return Change::enable(subject, !constraint.on); });
    }
    if (!open) {
        return;
    }
    if (const std::optional<std::string> named = state->names[constraint.id].draw(ui, "Name", { .id = "name", .name = constraint.name })) {
        change([&]() { return Change::rename(subject, *named); });
        // what is drawn under the old name has no constraint to change
        return;
    }
    place(ui, placed);
    if (joins(ui, subject, constraint)) {
        // another item may hold the numbers now
        return;
    }
    settings(ui, constraint, numbers);
    buttons(ui, subject, placed);
}

/**
 **/
void ConstraintRows::place(v3d::ui::Immediate* ui, const Placed& placed) const {
    const scene::Scene& scene = *parts_.document->scene();
    if (!placed.poses) {
        std::string posed;
        for (const std::int64_t each : placed.constraint.items) {
            posed += (posed.empty() ? "Poses " : ", ") + called(scene, each);
        }
        ui->textWrapped(posed);
    }
    ui->textDisabled("Solved " + std::to_string(placed.place + 1) + " of " + std::to_string(placed.count));
    bool late = false;
    const scene::constraint::List list = scene.constraints();
    for (const scene::constraint::Order::Late& each : placed.order.late()) {
        const Constraint* const writer = each.reader == placed.constraint.id ? list.at(each.writer) : nullptr;
        if (writer != nullptr) {
            ui->textWrapped("Solved too early, since " + writer->name + " poses " + called(scene, each.item) + " after it");
            late = true;
        }
    }
    if (late && ui->smallButton("Put in Order")) {
        change([this]() { return Change::order(parts_.document->scene()); });
    }
}

/**
 **/
bool ConstraintRows::joins(v3d::ui::Immediate* ui, const Subject& subject, const Constraint& constraint) const {
    if (constraint.kind->chains() && chain(ui, subject, constraint)) {
        return true;
    }
    const scene::Items offered = followable(*subject.scene, constraint.items);
    Constraint wanted = constraint;
    if (const std::optional<std::int64_t> picked = follow(ui, "Target", offered, constraint.target)) {
        wanted.target = *picked;
    }
    if (constraint.kind->poled()) {
        if (const std::optional<std::int64_t> picked = follow(ui, "Pole", offered, constraint.pole)) {
            wanted.pole = *picked;
        }
    }
    const bool changes = wanted.target != constraint.target || wanted.pole != constraint.pole;
    if (changes) {
        change([&]() { return Change::set(subject, wanted); });
    }
    return changes;
}

/**
 **/
bool ConstraintRows::chain(v3d::ui::Immediate* ui, const Subject& subject, const Constraint& constraint) const {
    const boost::shared_ptr<Item> last = itemOf(*subject.scene, constraint.items.back());
    scene::Items joints = jointsAbove(*subject.scene, *last);
    joints.insert(joints.begin(), last);
    const auto start = std::ranges::find(joints, constraint.items.front(), [](const boost::shared_ptr<Item>& each) { return each->documentId(); });
    const std::optional<std::size_t> picked = deform::pick(ui, "From", labels(joints), static_cast<std::size_t>(std::distance(joints.begin(), start)));
    if (!picked) {
        return false;
    }
    Constraint wanted = constraint;
    wanted.items.clear();
    for (const boost::shared_ptr<Item>& each : joints | std::views::take(*picked + 1) | std::views::reverse) {
        wanted.items.push_back(each->documentId());
    }
    change([&]() { return Change::set(subject, wanted); });
    return true;
}

/**
 **/
void ConstraintRows::settings(v3d::ui::Immediate* ui, const Constraint& constraint, const Numbers& numbers) const {
    const scene::Scene& scene = *parts_.document->scene();
    const boost::shared_ptr<Item> holder = itemOf(scene, constraint.items.front());
    const scene::Curves curves = scene.curves(holder->id());
    const std::vector<scene::constraint::Kind::Setting>& each = constraint.kind->settings();
    for (std::size_t at = 0; at < each.size();) {
        const std::string group = groupOf(each[at].name);
        std::vector<std::string> paths;
        std::size_t keys = 0;
        for (; at < each.size() && groupOf(each[at].name) == group; at++) {
            paths.push_back(scene::constraint::List::path(constraint.id, each[at].name));
            const auto driven = curves.find(paths.back());
            keys += driven == curves.end() ? 0 : driven->second.keys().size();
        }
        numbers(holder, paths);
        if (keys > 0) {
            ui->textDisabled(document::counted(keys, "key", "keys"));
        }
    }
}

/**
 **/
void ConstraintRows::buttons(v3d::ui::Immediate* ui, const Subject& subject, const Placed& placed) const {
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
        change([&]() { return Change::reorder(subject, earlier ? placed.place - 1 : placed.place + 1); });
    } else if (gone) {
        change([&]() { return Change::remove(subject); });
    }
}

/**
 **/
void ConstraintRows::add(v3d::ui::Immediate* ui, const boost::shared_ptr<Item>& item, State* state) const {
    const boost::shared_ptr<scene::Scene>& scene = parts_.document->scene();
    ui->text("Add");
    ui->pushId("add");
    ui->checkbox("Snap to Target", &state->snap);
    for (const auto& [label, kind] : { std::pair{ "IK to", Follow::Ik }, std::pair{ "Aim at", Follow::Aim }, std::pair{ "Parent to", Follow::Parent },
        std::pair{ "Point to", Follow::Point } }) {
        scene::Items posed{ item };
        if (kind == Follow::Ik) {
            if (item->kind() != Item::Kind::Joint) {
                continue;
            }
            const scene::Items above = jointsAbove(*scene, *item);
            if (!above.empty()) {
                posed.insert(posed.begin(), above.front());
            }
        }
        std::vector<std::int64_t> ids;
        std::ranges::transform(posed, std::back_inserter(ids), [](const boost::shared_ptr<Item>& each) { return each->documentId(); });
        const scene::Items offered = followable(*scene, ids);
        if (const std::optional<std::size_t> picked = deform::pick(ui, label, labels(offered), offered.size())) {
            parts_.settle();
            parts_.report(parts_.document->constrain(
                command::constraint::make(scene, { .follow = kind, .items = posed, .target = offered[*picked], .snap = state->snap })));
        }
    }
    ui->popId();
}

/**
 **/
void ConstraintRows::change(const std::function<Change::Made()>& make) const {
    parts_.settle();
    parts_.report(parts_.document->constrain(make()));
}

/**
 **/
void ConstraintRows::forget(std::size_t editor) {
    states_.erase(editor);
}

};  // namespace v3d::editor::control::constraint
