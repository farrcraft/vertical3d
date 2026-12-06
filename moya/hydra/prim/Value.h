/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

namespace v3d::moya::hydra::prim {

/** A data source's value, or a fallback when the prim gives none. **/
template <typename T, typename Source>
T valueOf(const Source & source, const T & fallback) {
    return source ? static_cast<T>(source->GetTypedValue(0.0F)) : fallback;
}

};  // namespace v3d::moya::hydra::prim
