/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <pxr/usd/usd/attribute.h>
#include <pxr/usd/usd/timeCode.h>

namespace v3d::interchange::usd::internal {

/**
 * An attribute's value at a time, or a fallback when it has none there.
 **/
template <typename T>
T valueOf(const pxr::UsdAttribute& attribute, pxr::UsdTimeCode time, const T& fallback) {
    T value = fallback;
    if (attribute && attribute.Get(&value, time)) {
        return value;
    }
    return fallback;
}

};  // namespace v3d::interchange::usd::internal
