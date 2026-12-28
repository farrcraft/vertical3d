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
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/script/Arguments.h>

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
 * The name of a figure's only slot, or of the only one on the joint that is selected alone. It is
 * empty when there is neither.
 **/
std::string onlySlot(const scene::Scene& scene, const scene::item::flat::Figure& figure) {
    const std::vector<scene::item::flat::Slot>& slots = figure.setup().slots;
    if (slots.size() == 1) {
        return slots.front().name;
    }
    const scene::Items selected = scene.selection();
    const std::int64_t joint = selected.size() == 1 ? selected.front()->documentId() : 0;
    return std::ranges::count(slots, joint, &scene::item::flat::Slot::joint) == 1 ? std::ranges::find(slots, joint, &scene::item::flat::Slot::joint)->name
        : std::string();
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
Subjected slotNamed(const document::Document& document, script::Arguments* arguments, const std::string& what) {
    return figureNamed(document, arguments, what).and_then([&](command::figure::Change::Subject subject) -> Subjected {
        const scene::item::flat::Figure& figure = *subject.figure;
        const auto only = [&]() { return onlySlot(*subject.scene, figure); };
        if (!arguments->has("slot") && only().empty()) {
            return v3d::type::fail(what + ": " + figure.name() + " has " + (figure.setup().slots.empty() ? "no slot" : "several slots, so name one"));
        }
        subject.slot = arguments->text("slot", only);
        return subject;
    });
}

/**
 **/
Subjected regionNamed(const document::Document& document, script::Arguments* arguments, const std::string& what) {
    return slotNamed(document, arguments, what).and_then([&](command::figure::Change::Subject subject) -> Subjected {
        subject.region = arguments->text("region", [&subject]() {
            const auto& [slots, attachments, skins, worn] = subject.figure->setup();
            const auto slot = std::ranges::find(slots, subject.slot, &scene::item::flat::Slot::name);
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
