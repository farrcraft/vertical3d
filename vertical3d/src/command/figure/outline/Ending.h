/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <optional>
#include <string>

namespace v3d::editor::command::figure::outline {

/**
 * What a clip is to be. What is left out stays as it is.
 **/
struct Ending final {
    std::optional<std::string> slot{};  /**< the name of its end slot, or empty to clip to the front **/
    std::optional<bool> outside{};      /**< whether it shows the parts outside it and not inside **/
};

};  // namespace v3d::editor::command::figure::outline
