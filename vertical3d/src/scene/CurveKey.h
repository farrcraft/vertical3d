/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <string>

namespace v3d::editor::scene {

/**
 * One key of one curve: the key an item's curve for one property has on one frame.
 **/
struct CurveKey final {
    unsigned int item = 0;  /**< the item's id in the scene **/
    std::string path;       /**< the property the curve drives **/
    float frame = 0.0F;

    bool operator==(const CurveKey& other) const = default;
};

};  // namespace v3d::editor::scene
