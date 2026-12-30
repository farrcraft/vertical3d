/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include "Figure.h"

#include <cstdint>
#include <set>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::scene::item::flat {

/**
 * Some slots of one figure, by their ids.
 **/
struct SlotSet final {
    boost::shared_ptr<Figure> figure;
    std::set<std::int64_t> slots{};
};

};  // namespace v3d::editor::scene::item::flat
