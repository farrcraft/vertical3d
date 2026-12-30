/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Order.h"

#include <api/type/Failure.h>
#include <vertical3d/src/command/figure/Change.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Slot.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <iterator>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace v3d::editor::command::figure::order {

namespace {

namespace flat = scene::item::flat;

/**
 * Move each of some slots one place toward the end of a range, but not past another of them.
 **/
template <typename Iterator>
void step(const Iterator& first, const Iterator& last, const std::set<std::int64_t>& slots) {
    if (first == last) {
        return;
    }
    // from the end backward, so a slot that moves makes room for the one behind it
    for (Iterator at = std::prev(last); at != first; --at) {
        const Iterator behind = std::prev(at);
        if (slots.contains(*behind) && !slots.contains(*at)) {
            std::iter_swap(behind, at);
        }
    }
}

};  // namespace

/**
 **/
Order moved(const Order& order, const std::set<std::int64_t>& slots, Toward toward) {
    Order made = order;
    switch (toward) {
        case Toward::Forward:
            step(made.begin(), made.end(), slots);
            break;
        case Toward::Backward:
            step(made.rbegin(), made.rend(), slots);
            break;
        case Toward::Front:
            made = gathered(order, slots, order.size());
            break;
        case Toward::Back:
            made = gathered(order, slots, 0);
            break;
    }
    return made;
}

/**
 **/
Order gathered(const Order& order, const std::set<std::int64_t>& slots, std::size_t place) {
    Order made;
    Order together;
    for (const std::int64_t slot : order) {
        (slots.contains(slot) ? together : made).push_back(slot);
    }
    const std::size_t at = std::min(place, made.size());
    made.insert(made.begin() + static_cast<std::ptrdiff_t>(at), together.begin(), together.end());
    return made;
}

/**
 **/
Order orderOf(const flat::Figure& figure) {
    Order order;
    order.reserve(figure.setup().slots.size());
    for (const flat::Slot& slot : figure.setup().slots) {
        order.push_back(slot.id);
    }
    return order;
}

/**
 **/
Change::Made setOrder(const Change::Subject& subject, const Order& order, const std::set<std::int64_t>& slots) {
    return Change::make(subject, {}, "draw order", [&](Change::Draft* draft) -> std::expected<void, v3d::type::Failure> {
        std::vector<flat::Slot> ordered;
        std::string names;
        for (const std::int64_t id : order) {
            const flat::Slot* const slot = draft->setup.slot(id);
            if (slot == nullptr || std::ranges::find(ordered, id, &flat::Slot::id) != ordered.end()) {
                break;
            }
            ordered.push_back(*slot);
            if (slots.contains(id)) {
                names += (names.empty() ? "" : ", ") + slot->name;
            }
        }
        if (ordered.size() != order.size() || ordered.size() != draft->setup.slots.size()) {
            return v3d::type::fail("the order has to hold each slot of " + subject.figure->name() + " once");
        }
        draft->setup.slots = std::move(ordered);
        draft->said = "moved " + names + " in the draw order of " + subject.figure->name();
        return {};
    });
}

/**
 **/
Change::Made moveSlots(const Change::Subject& subject, const std::set<std::int64_t>& slots, Toward toward) {
    const auto has = [&subject](std::int64_t id) { return subject.figure->setup().slot(id) != nullptr; };
    if (!subject.figure || std::ranges::none_of(slots, has)) {
        return v3d::type::fail("draw order: a slot of a figure is given");
    }
    return setOrder(subject, moved(orderOf(*subject.figure), slots, toward), slots);
}

};  // namespace v3d::editor::command::figure::order
