/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "Kind.h"

#include <boost/shared_ptr.hpp>

namespace v3d::editor::scene::constraint {

/**
 * One constraint of a scene: items that it poses by another item.
 *
 * It names every item by its document id. A target or a pole that the scene does not have leaves it
 * idle, and it poses again when an undo puts that item back. One with no target is idle too.
 **/
struct Constraint final {
    std::int64_t id = 0;                    /**< unique within the document, and never reused in it **/
    std::string name;                       /**< unique within the scene's constraints **/
    boost::shared_ptr<const Kind> kind;
    bool on = true;                         /**< whether it poses anything **/
    Kind::Numbers numbers{};                /**< one for each of its kind's settings **/
    std::vector<std::int64_t> items{};      /**< what it poses. A chain's are in order from its start **/
    std::int64_t target = 0;                /**< what the items follow, or 0 for nothing **/
    std::int64_t pole = 0;                  /**< what a chain bends towards, or an item turns its top to. It is 0 for nothing **/

    bool operator==(const Constraint& other) const = default;
};

};  // namespace v3d::editor::scene::constraint
