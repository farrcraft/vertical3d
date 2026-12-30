/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <optional>

namespace v3d::editor::command::figure::outline {

/**
 * What a path is to be. What is left out stays as it is.
 **/
struct Following final {
    std::optional<bool> closed{};
    std::optional<bool> constantSpeed{};
};

};  // namespace v3d::editor::command::figure::outline
