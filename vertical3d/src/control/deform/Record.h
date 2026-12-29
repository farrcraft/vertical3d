/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>
#include <string>

namespace v3d::editor::control::deform {

/**
 * A deformer as a row of a panel shows it.
 **/
struct Record final {
    std::int64_t id = 0;    /**< the deformer's id **/
    std::string name;
    std::string icon;       /**< the source of its kind's icon **/
    bool on = true;         /**< whether it moves the mesh **/
};

};  // namespace v3d::editor::control::deform
