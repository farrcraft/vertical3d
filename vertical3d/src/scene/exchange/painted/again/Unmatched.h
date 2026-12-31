/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstddef>
#include <vector>

namespace v3d::editor::scene::exchange::painted::again {

/**
 * The layers and the parts that have not been matched yet, by their indices.
 **/
struct Unmatched final {
    std::vector<std::size_t> layers{};
    std::vector<std::size_t> parts{};
};

};  // namespace v3d::editor::scene::exchange::painted::again
