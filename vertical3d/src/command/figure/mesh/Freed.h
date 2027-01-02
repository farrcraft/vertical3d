/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/Index.h>

#include <string>
#include <vector>

namespace v3d::editor::command::figure::mesh {

/**
 * Points of a mesh that no weld holds.
 **/
struct Freed final {
    std::vector<v3d::brep::Index> points{};     /**< in the order they were given **/
    std::string said{};                         /**< a sentence that counts those left out and names what weighs them, or nothing **/
};

};  // namespace v3d::editor::command::figure::mesh
