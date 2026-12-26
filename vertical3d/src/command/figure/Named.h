/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <string>

namespace v3d::editor::command::figure {

/**
 * An attachment, by the names of its slot and of the attachment.
 **/
struct Named final {
    std::string slot;
    std::string region;
};

};  // namespace v3d::editor::command::figure
