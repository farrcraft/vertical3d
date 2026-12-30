/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "OrderCommands.h"

#include <api/type/Failure.h>
#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/rig/FigureParts.h>
#include <vertical3d/src/command/figure/order/Order.h>
#include <vertical3d/src/scene/item/flat/Slot.h>
#include <vertical3d/src/scene/item/flat/SlotSet.h>
#include <vertical3d/src/script/Arguments.h>
#include <vertical3d/src/script/Parameter.h>

#include <algorithm>
#include <expected>
#include <string>
#include <tuple>
#include <vector>

namespace v3d::editor::app::rig {

namespace {

using Slots = std::vector<scene::item::flat::SlotSet>;

/**
 * The slots a command moves: those its "slots" name, or else the chosen ones, or else the one that
 * slotNamed() finds. The last two fill the parameter.
 **/
std::expected<Slots, v3d::type::Failure> taken(const OrderCommands::Parts& parts, script::Arguments* arguments) {
    const std::string what = "draw order";
    if (arguments->has("slots")) {
        return slotsNamed(*parts.document->scene(), textsOf(arguments, "slots"), what);
    }
    Slots slots = chosenSlots(*parts.document->scene(), *parts.slots);
    if (slots.empty()) {
        script::Arguments none;
        const Subjected subject = slotNamed(*parts.document, *parts.slots, &none, what);
        if (!subject) {
            return std::unexpected(subject.error());
        }
        const std::vector<scene::item::flat::Slot>& all = subject->figure->setup().slots;
        slots.push_back({ .figure = subject->figure, .slots = { std::ranges::find(all, subject->slot, &scene::item::flat::Slot::name)->id } });
    }
    std::ignore = arguments->names("slots", [&slots]() { return slotTexts(slots); });
    return slots;
}

};  // namespace

/**
 **/
OrderCommands::OrderCommands(const Parts& parts) :
    parts_(parts) {
}

/**
 **/
void OrderCommands::registerCommands(CommandTable* table) const {
    using command::figure::order::Toward;
    const auto command = [this, table](const std::string& name, Toward toward) {
        table->script(name, { { "slots", script::Type::Texts } }, [parts = parts_, toward](script::Arguments* arguments) {
            return parts.reporter.report(taken(parts, arguments).and_then([&](const Slots& slots) { return parts.document->drawOrder(slots, toward); }));
        });
    };
    command("slot::forward", Toward::Forward);
    command("slot::backward", Toward::Backward);
    command("slot::to_front", Toward::Front);
    command("slot::to_back", Toward::Back);
}

};  // namespace v3d::editor::app::rig
