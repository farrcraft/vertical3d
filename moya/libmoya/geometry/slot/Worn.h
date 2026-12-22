/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/surface/Material.h>

#include <cstdint>
#include <vector>

namespace v3d::moya::geometry::slot {

/**
 * A material some faces of a geometry take, by its place among the prototypes' materials, and the
 * slots of those faces, in order. The slots are empty where every face takes the material.
 **/
struct Worn {
    std::uint32_t material { kernel::surface::kNoMaterial };
    std::vector<std::uint32_t> slots;
};

};  // namespace v3d::moya::geometry::slot
