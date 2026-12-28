/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <string>

namespace v3d::editor::command::figure {

/**
 * An attachment, by the names of its slot, of the attachment and of a skin that holds it.
 **/
struct Named final {
    std::string slot;
    std::string region;
    std::string skin{};     /**< or empty for the one the figure shows, and then any other **/
};

};  // namespace v3d::editor::command::figure
