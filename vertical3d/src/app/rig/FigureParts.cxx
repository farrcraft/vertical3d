/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "FigureParts.h"

#include <api/type/Failure.h>
#include <vertical3d/src/command/figure/Change.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/scene/Figures.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/Slot.h>
#include <vertical3d/src/scene/item/flat/SlotSet.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/script/Arguments.h>
#include <vertical3d/src/selection/ChosenSlots.h>

#include <algorithm>
#include <cstdint>
#include <expected>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::app::rig {

namespace {

/**
 * The figure every selected item is, or is a joint of, or an empty pointer.
 **/
boost::shared_ptr<scene::item::flat::Figure> selectedFigure(const scene::Scene& scene) {
    boost::shared_ptr<scene::item::flat::Figure> found;
    for (const boost::shared_ptr<scene::item::Item>& item : scene.selection()) {
        const boost::shared_ptr<scene::item::flat::Figure> figure = scene::figureWith(scene, item);
        if (!figure || (found && found != figure)) {
            return {};
        }
        found = figure;
    }
    return found;
}

/**
 * The name of a figure's chosen slot, of its only one, or of the only one on the joint that is
 * selected alone. It is empty when there is none of these, and when several are chosen.
 **/
std::string onlySlot(const scene::Scene& scene, const scene::item::flat::Figure& figure, const selection::ChosenSlots& chosen) {
    const std::vector<scene::item::flat::Slot>& slots = figure.setup().slots;
    const std::vector<selection::ChosenSlots::Chosen> held = chosen.of(scene, figure);
    if (!held.empty()) {
        return held.size() == 1 ? figure.setup().slot(held.front().slot)->name : std::string();
    }
    if (slots.size() == 1) {
        return slots.front().name;
    }
    const scene::Items selected = scene.selection();
    const std::int64_t joint = selected.size() == 1 ? selected.front()->documentId() : 0;
    return std::ranges::count(slots, joint, &scene::item::flat::Slot::joint) == 1 ? std::ranges::find(slots, joint, &scene::item::flat::Slot::joint)->name
        : std::string();
}

/**
 * Add a slot to those of its figure.
 **/
void add(const boost::shared_ptr<scene::item::flat::Figure>& figure, std::int64_t slot, std::vector<scene::item::flat::SlotSet>* sets) {
    const auto held = std::ranges::find(*sets, figure, &scene::item::flat::SlotSet::figure);
    if (held == sets->end()) {
        sets->push_back({ .figure = figure, .slots = { slot } });
    } else {
        held->slots.insert(slot);
    }
}

/**
 * The failure of a command that was given a slot's text no slot has.
 **/
std::unexpected<v3d::type::Failure> noSlot(const std::string& what, const std::string& text) {
    return v3d::type::fail(what + ": there is no slot called " + text + ", which is a figure's name, a slash and the slot's");
}

};  // namespace

/**
 **/
std::expected<boost::shared_ptr<scene::item::flat::Joint>, v3d::type::Failure> jointNamed(const document::Document& document,
    script::Arguments* arguments, const std::string& what) {
    const scene::Scene& scene = *document.scene();
    // a figure stands for its joint when it has one at its top
    const auto jointOf = [&scene](const boost::shared_ptr<scene::item::Item>& item) {
        if (scene::item::as<scene::item::flat::Figure>(item)) {
            const scene::Items beneath = scene.children(item->id());
            const auto flat = [](const boost::shared_ptr<scene::item::Item>& each) { return each->kind() == scene::item::Item::Kind::Joint2D; };
            const auto first = std::ranges::find_if(beneath, flat);
            return std::ranges::count_if(beneath, flat) == 1 ? scene::item::as<scene::item::flat::Joint>(*first) : nullptr;
        }
        return scene::figureWith(scene, item) ? scene::item::as<scene::item::flat::Joint>(item) : nullptr;
    };
    const std::string named = arguments->text("joint", [&]() {
        const scene::Items selected = scene.selection();
        const boost::shared_ptr<scene::item::flat::Joint> joint = selected.size() == 1 ? jointOf(selected.front()) : nullptr;
        return joint ? joint->name() : std::string();
    });
    if (named.empty()) {
        return v3d::type::fail(what + ": name one joint of a figure, or select it alone");
    }
    const boost::shared_ptr<scene::item::Item> item = scene.named(named);
    if (!item) {
        return v3d::type::fail(what + ": there is no item called " + named);
    }
    boost::shared_ptr<scene::item::flat::Joint> joint = jointOf(item);
    if (!joint) {
        return v3d::type::fail(what + ": " + named + " is not a joint of a figure, or a figure with one joint at its top");
    }
    return joint;
}

/**
 **/
Subjected figureNamed(const document::Document& document, script::Arguments* arguments, const std::string& what) {
    const scene::Scene& scene = *document.scene();
    const std::string named = arguments->text("figure", [&scene]() {
        const boost::shared_ptr<scene::item::flat::Figure> selected = selectedFigure(scene);
        return selected ? selected->name() : std::string();
    });
    if (named.empty()) {
        return v3d::type::fail(what + ": name a figure, or select it or its joints alone");
    }
    const boost::shared_ptr<scene::item::flat::Figure> figure = scene::figureWith(scene, scene.named(named));
    if (!figure) {
        return v3d::type::fail(what + ": there is no figure called " + named);
    }
    return command::figure::Change::Subject{ .scene = document.scene(), .figure = figure, .skin = textOf(arguments, "skin") };
}

/**
 **/
Subjected slotNamed(const document::Document& document, const selection::ChosenSlots& chosen, script::Arguments* arguments, const std::string& what) {
    return figureNamed(document, arguments, what).and_then([&](command::figure::Change::Subject subject) -> Subjected {
        const scene::item::flat::Figure& figure = *subject.figure;
        const auto only = [&]() { return onlySlot(*subject.scene, figure, chosen); };
        if (!arguments->has("slot") && only().empty()) {
            return v3d::type::fail(what + ": " + figure.name() + " has " + (figure.setup().slots.empty() ? "no slot" : "several slots, so name one"));
        }
        subject.slot = arguments->text("slot", only);
        return subject;
    });
}

/**
 **/
Subjected regionNamed(const document::Document& document, const selection::ChosenSlots& chosen, script::Arguments* arguments, const std::string& what) {
    return slotNamed(document, chosen, arguments, what).and_then([&](command::figure::Change::Subject subject) -> Subjected {
        subject.region = arguments->text("region", [&subject, &chosen]() {
            const auto& [slots, attachments, skins, worn] = subject.figure->setup();
            const auto slot = std::ranges::find(slots, subject.slot, &scene::item::flat::Slot::name);
            if (slot != slots.end()) {
                const std::vector<selection::ChosenSlots::Chosen> held = chosen.of(*subject.scene, *subject.figure);
                const auto with = std::ranges::find(held, slot->id, &selection::ChosenSlots::Chosen::slot);
                if (with != held.end() && with->attachment != 0) {
                    return subject.figure->setup().attachment(with->attachment)->name;
                }
            }
            if (slot == slots.end() || !slot->shows.empty()) {
                return slot == slots.end() ? std::string() : slot->shows;
            }
            const auto own = [&slot](const scene::item::flat::Attachment& each) { return each.slot == slot->id; };
            return std::ranges::count_if(attachments, own) == 1 ? std::ranges::find_if(attachments, own)->name : std::string();
        });
        if (subject.region.empty()) {
            return v3d::type::fail(what + ": the slot " + subject.slot + " is not there, or shows no region, so name one");
        }
        return subject;
    });
}

/**
 **/
std::expected<bool, v3d::type::Failure> actsOnFigure(const document::Document& document, const selection::ChosenSlots& chosen,
    const script::Arguments& arguments, const std::string& what) {
    const scene::Scene& scene = *document.scene();
    const auto any = [&arguments](const std::vector<std::string>& names) {
        return std::ranges::any_of(names, [&arguments](const std::string& name) { return arguments.has(name); });
    };
    const bool item = any({ "item", "parts" });
    const bool part = any({ "figure", "slot", "region", "points", "skin" });
    if (item && part) {
        return v3d::type::fail(what + ": a mesh item is named, and so is a mesh of a figure. Name one");
    }
    if (item || part) {
        return part;
    }
    const std::vector<boost::shared_ptr<scene::item::Mesh>> selected = scene.selected<scene::item::Mesh>();
    const bool slot = !chosenSlots(scene, chosen).empty();
    if (slot && !selected.empty()) {
        return v3d::type::fail(what + ": the mesh " + selected.front()->name() + " and a slot of a figure are both selected. Name the item or the figure");
    }
    const scene::Items items = scene.selection();
    return slot || (selected.empty() && !items.empty() && scene::figureWith(scene, items.front()));
}

/**
 **/
std::vector<std::string> slotTexts(const std::vector<scene::item::flat::SlotSet>& slots) {
    std::vector<std::string> texts;
    for (const scene::item::flat::SlotSet& each : slots) {
        for (const scene::item::flat::Slot& slot : each.figure->setup().slots) {
            if (each.slots.contains(slot.id)) {
                texts.push_back(each.figure->name() + "/" + slot.name);
            }
        }
    }
    return texts;
}

/**
 **/
std::expected<std::vector<scene::item::flat::SlotSet>, v3d::type::Failure> slotsNamed(const scene::Scene& scene, const std::vector<std::string>& texts,
    const std::string& what) {
    std::vector<scene::item::flat::SlotSet> found;
    for (const std::string& text : texts) {
        // both names may hold a slash, so the whole of each slot's text is compared
        bool there = false;
        for (const boost::shared_ptr<scene::item::flat::Figure>& figure : scene::figuresOf(scene)) {
            for (const scene::item::flat::Slot& slot : figure->setup().slots) {
                if (!there && figure->name() + "/" + slot.name == text) {
                    add(figure, slot.id, &found);
                    there = true;
                }
            }
        }
        if (!there) {
            return noSlot(what, text);
        }
    }
    return found;
}

/**
 **/
std::vector<scene::item::flat::SlotSet> chosenSlots(const scene::Scene& scene, const selection::ChosenSlots& chosen) {
    std::vector<scene::item::flat::SlotSet> found;
    for (const boost::shared_ptr<scene::item::flat::Figure>& figure : scene::figuresOf(scene)) {
        for (const selection::ChosenSlots::Chosen& each : chosen.of(scene, *figure)) {
            add(figure, each.slot, &found);
        }
    }
    return found;
}

/**
 **/
std::string textOf(script::Arguments* arguments, const std::string& name) {
    return arguments->has(name) ? arguments->text(name, []() { return std::string(); }) : std::string();
}

/**
 **/
std::vector<std::string> textsOf(script::Arguments* arguments, const std::string& name) {
    return arguments->has(name) ? arguments->names(name, []() { return std::vector<std::string>(); }) : std::vector<std::string>();
}

/**
 **/
std::optional<glm::vec2> pairOf(const script::Arguments& arguments, std::string_view name) {
    const std::vector<float> given = arguments.numbers(name);
    return given.size() == 2 ? std::optional(glm::vec2(given[0], given[1])) : std::nullopt;
}

/**
 **/
std::optional<glm::vec4> colourOf(const script::Arguments& arguments, std::string_view name) {
    const std::vector<float> given = arguments.numbers(name);
    if (given.size() < 3) {
        return std::nullopt;
    }
    return glm::vec4(given[0], given[1], given[2], given.size() == 4 ? given[3] : 1.0F);
}

};  // namespace v3d::editor::app::rig
