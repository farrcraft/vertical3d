/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/command/figure/Change.h>

#include <cstddef>
#include <cstdint>
#include <set>
#include <vector>

/**
 * The changes to a figure's draw order.
 **/
namespace v3d::editor::command::figure::order {

/**
 * A draw order: the id of every slot of a figure once, the back first.
 **/
using Order = std::vector<std::int64_t>;

/**
 * Where slots go in a draw order. Forward and backward are by one place.
 **/
enum class Toward : std::uint8_t { Forward, Backward, Front, Back };

/**
 * An order with some of its slots moved. They keep their order among themselves.
 *
 * Forward and backward move each slot by one place, but not past another of them. Slots that are at
 * the end already therefore stay, and those behind them close up.
 *
 * @param slots the ids of the slots to move. An id the order does not hold is left out
 **/
Order moved(const Order& order, const std::set<std::int64_t>& slots, Toward toward);

/**
 * An order with some of its slots put together at one place.
 *
 * @param slots as moved() takes them
 * @param place the place of the rearmost of them once they have moved, 0 for the back. A place too
 *        near the front for all of them puts them at the front
 **/
Order gathered(const Order& order, const std::set<std::int64_t>& slots, std::size_t place);

/**
 * @return a figure's setup draw order
 **/
Order orderOf(const scene::item::flat::Figure& figure);

/**
 * Give a figure a setup draw order, as a change called "draw order".
 *
 * @param subject the figure, whose slot is not read
 * @param order it is refused unless it holds each slot of the figure once
 * @param slots the ids of the slots that move, which the message names
 **/
[[nodiscard]] Change::Made setOrder(const Change::Subject& subject, const Order& order, const std::set<std::int64_t>& slots);

/**
 * Move some slots of a figure in its setup draw order, as setOrder() does.
 * @param slots their ids, at least one of them the figure's
 **/
[[nodiscard]] Change::Made moveSlots(const Change::Subject& subject, const std::set<std::int64_t>& slots, Toward toward);

};  // namespace v3d::editor::command::figure::order
