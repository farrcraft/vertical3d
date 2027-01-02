/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "ConstraintCommands.h"

#include <api/type/Failure.h>
#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/command/constraint/Change.h>
#include <vertical3d/src/command/constraint/Make.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/document/Outcome.h>
#include <vertical3d/src/scene/constraint/Constraint.h>
#include <vertical3d/src/scene/constraint/List.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/script/Arguments.h>
#include <vertical3d/src/script/Parameter.h>
#include <vertical3d/src/script/Text.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <iterator>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::app::constraint {

namespace {

using command::constraint::Follow;
using command::constraint::Wanted;
using script::Type;

constexpr const char* ADD = "add constraint: ";
constexpr const char* SET = "set constraint: ";

/**
 * A text argument, or an empty one when it was left out, which fills nothing.
 **/
std::string given(script::Arguments* arguments, const std::string& name) {
    return arguments->has(name) ? arguments->text(name, []() { return std::string(); }) : std::string();
}

/**
 * The names of the constraints that pose one of some items, in their order.
 **/
std::vector<std::string> posing(const scene::Scene& scene, const scene::Items& items) {
    std::vector<std::string> names;
    const scene::constraint::List list = scene.constraints();
    for (const scene::constraint::Constraint& each : list.constraints()) {
        const auto posed = [&each](const boost::shared_ptr<scene::item::Item>& item) { return std::ranges::contains(each.items, item->documentId()); };
        if (std::ranges::any_of(items, posed)) {
            names.push_back(each.name);
        }
    }
    return names;
}

/**
 * The document id of the item an argument names, or 0 for an empty name.
 **/
std::expected<std::int64_t, v3d::type::Failure> follow(const scene::Scene& scene, script::Arguments* arguments, const std::string& parameter) {
    const std::string name = given(arguments, parameter);
    if (name.empty()) {
        return 0;
    }
    const boost::shared_ptr<scene::item::Item> item = scene.named(name);
    if (!item) {
        return v3d::type::fail(SET + std::string("there is no item called ") + name);
    }
    return item->documentId();
}

};  // namespace

/**
 **/
ConstraintCommands::ConstraintCommands(const Parts& parts) :
    parts_(parts) {
}

/**
 **/
void ConstraintCommands::registerCommands(CommandTable* table) const {
    make(table, "constraint::ik", Follow::Ik);
    make(table, "constraint::aim", Follow::Aim);
    make(table, "constraint::parent", Follow::Parent);
    make(table, "constraint::point", Follow::Point);
    // a script cannot call a function named delete
    table->script("constraint::remove", { { "constraint", Type::Text } }, [this](script::Arguments* arguments) {
        return changed(arguments, "remove constraint",
            [this](const Subject& subject) { return parts_.document->constrain(command::constraint::Change::remove(subject)); });
    });
    table->script("constraint::rename", { { "constraint", Type::Text }, { "name", Type::Text } }, [this](script::Arguments* arguments) {
        return changed(arguments, "rename constraint", [this, arguments](const Subject& subject) {
            return parts_.document->constrain(command::constraint::Change::rename(subject, given(arguments, "name")));
        });
    });
    table->script("constraint::enable", { { "constraint", Type::Text }, { "on", Type::Boolean } }, [this](script::Arguments* arguments) {
        return changed(arguments, "enable constraint", [this, arguments](const Subject& subject) {
            const bool on = arguments->boolean("on", [&subject]() { return !subject.scene->constraints().named(subject.constraint)->on; });
            return parts_.document->constrain(command::constraint::Change::enable(subject, on));
        });
    });
    table->script("constraint::move", { { "constraint", Type::Text }, { "place", Type::Integer } }, [this](script::Arguments* arguments) {
        return changed(arguments, "reorder constraint", [this, arguments](const Subject& subject) -> document::Outcome {
            const int place = arguments->has("place") ? arguments->integer("place", []() { return 0; }) : -1;
            if (place < 0) {
                return v3d::type::fail("reorder constraint: a place is given, from 0 for the first to be solved");
            }
            return parts_.document->constrain(command::constraint::Change::reorder(subject, static_cast<std::size_t>(place)));
        });
    });
    table->script("constraint::order", [this]() {
        return parts_.reporter.report(parts_.document->constrain(command::constraint::Change::order(parts_.document->scene())));
    });
    table->script("constraint::set", { { "constraint", Type::Text }, { "setting", Type::Text }, { "value", Type::Number }, { "items", Type::Items },
        { "target", Type::Item }, { "pole", Type::Item } }, [this](script::Arguments* arguments) {
            return changed(arguments, "set constraint", [this, arguments](const Subject& subject) { return set(subject, arguments); });
        });
}

/**
 **/
void ConstraintCommands::make(CommandTable* table, const std::string& command, Follow follow) const {
    table->script(command, { { "items", Type::Items }, { "target", Type::Item }, { "snap", Type::Boolean }, { "name", Type::Text } },
        [this, follow](script::Arguments* arguments) {
            return parts_.reporter.report(wanted(arguments).and_then([this, follow](Wanted made) {
                made.follow = follow;
                return parts_.document->constrain(command::constraint::make(parts_.document->scene(), made));
            }));
        });
}

/**
 **/
std::expected<Wanted, v3d::type::Failure> ConstraintCommands::wanted(script::Arguments* arguments) const {
    const scene::Scene& scene = *parts_.document->scene();
    scene::Items selected = scene.selection();
    if (!arguments->has("target")) {
        if (arguments->has("items")) {
            return v3d::type::fail(ADD + std::string("the target is missing, so give what the items are to follow"));
        }
        if (selected.size() < 2) {
            return v3d::type::fail(ADD + (selected.empty() ? std::string("the items and the target are missing, so select or give them") :
                "only " + selected.front()->name() + " is selected, so select or give its target too"));
        }
    }
    Wanted made;
    const std::string target = arguments->text("target", [&selected]() { return selected.back()->name(); });
    made.target = scene.named(target);
    if (!made.target) {
        return v3d::type::fail(ADD + std::string("there is no item called ") + target);
    }
    std::erase(selected, made.target);
    if (!arguments->has("items") && selected.empty()) {
        return v3d::type::fail(ADD + std::string("the items are missing, so select or give what is to follow ") + target);
    }
    const std::vector<std::string> names = arguments->names("items", [&selected]() { return script::names(selected); });
    if (const std::optional<std::string> problem = script::resolve(scene, names, &made.items)) {
        return v3d::type::fail(ADD + *problem);
    }
    made.snap = arguments->boolean("snap", []() { return false; });
    made.name = given(arguments, "name");
    return made;
}

/**
 **/
Ran ConstraintCommands::changed(script::Arguments* arguments, const std::string& command, const Change& change) const {
    const boost::shared_ptr<scene::Scene>& scene = parts_.document->scene();
    const std::vector<std::string> names = posing(*scene, scene->selection());
    if (!arguments->has("constraint") && names.size() != 1) {
        return parts_.reporter.refuse(command + (names.empty() ? ": no constraint poses what is selected, so name one" :
            ": several constraints pose what is selected, so name one"));
    }
    const std::string named = arguments->text("constraint", [&names]() { return names.front(); });
    if (scene->constraints().named(named) == nullptr) {
        return parts_.reporter.refuse(command + ": the scene has no constraint called " + named);
    }
    return parts_.reporter.report(change({ .scene = scene, .constraint = named }));
}

/**
 **/
document::Outcome ConstraintCommands::set(const Subject& subject, script::Arguments* arguments) const {
    const bool numbered = arguments->has("setting") || arguments->has("value");
    const bool joined = arguments->has("items") || arguments->has("target") || arguments->has("pole");
    if (numbered && joined) {
        return v3d::type::fail(SET + std::string("a number and what the constraint joins are set one at a time"));
    }
    if (!numbered && !joined) {
        return v3d::type::fail(SET + std::string("a setting and a value are given, or other items, another target or another pole"));
    }
    return numbered ? number(*subject.scene->constraints().named(subject.constraint), arguments) : join(subject, arguments);
}

/**
 **/
document::Outcome ConstraintCommands::number(const scene::constraint::Constraint& constraint, script::Arguments* arguments) const {
    if (!arguments->has("setting") || !arguments->has("value")) {
        return v3d::type::fail(SET + std::string("a setting and a value are given"));
    }
    const std::string setting = given(arguments, "setting");
    if (!constraint.numbers.contains(setting)) {
        return v3d::type::fail(SET + constraint.name + " has no setting called " + setting);
    }
    const scene::Items& items = parts_.document->scene()->items();
    const auto holder = std::ranges::find(items, constraint.items.front(), [](const boost::shared_ptr<scene::item::Item>& each) { return each->documentId(); });
    const float value = static_cast<float>(arguments->number("value", []() { return 0.0; }));
    return parts_.document->set({ *holder }, scene::constraint::List::path(constraint.id, setting), value);
}

/**
 **/
document::Outcome ConstraintCommands::join(const Subject& subject, script::Arguments* arguments) const {
    const scene::Scene& scene = *subject.scene;
    scene::constraint::Constraint wanted = *scene.constraints().named(subject.constraint);
    if (arguments->has("items")) {
        scene::Items items;
        if (const std::optional<std::string> problem = script::resolve(scene, arguments->names("items", {}), &items)) {
            return v3d::type::fail(SET + *problem);
        }
        wanted.items.clear();
        std::ranges::transform(items, std::back_inserter(wanted.items), [](const boost::shared_ptr<scene::item::Item>& each) { return each->documentId(); });
    }
    for (const auto& [parameter, held] : { std::pair{ "target", &wanted.target }, std::pair{ "pole", &wanted.pole } }) {
        if (!arguments->has(parameter)) {
            continue;
        }
        const std::expected<std::int64_t, v3d::type::Failure> found = follow(scene, arguments, parameter);
        if (!found) {
            return std::unexpected(found.error());
        }
        *held = *found;
    }
    return parts_.document->constrain(command::constraint::Change::set(subject, wanted));
}

};  // namespace v3d::editor::app::constraint
