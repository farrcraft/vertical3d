/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <string>
#include <vector>

#include "Picture.h"

namespace v3d::editor::command::figure {

/**
 * Where a linked mesh goes, and what it is called.
 **/
struct Linking final {
    std::string slot;                   /**< the name of a slot of the figure **/
    std::string name{};                 /**< or empty for the source's. A name the slot has in the skin takes a number **/
    std::string skin{};                 /**< the name of the skin it goes into, or empty for the default one **/
    std::vector<Picture> pictures{};    /**< what it shows, or none for what its source shows **/
};

};  // namespace v3d::editor::command::figure
