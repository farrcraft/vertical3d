/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <pxr/pxr.h>
#include <pxr/usd/sdf/assetPath.h>

#include <string>

#include <boost/filesystem/path.hpp>

namespace v3d::moya::hydra::prim {

/** A data source's value, or a fallback when the prim gives none. **/
template <typename T, typename Source>
T valueOf(const Source & source, const T & fallback) {
    return source ? static_cast<T>(source->GetTypedValue(0.0F)) : fallback;
}

/**
 * The file an asset names: its resolved path, its directories separated by slashes on every
 * platform, or the path as written when it resolves to none.
 **/
inline std::string fileOf(const PXR_NS::SdfAssetPath & asset) {
    return asset.GetResolvedPath().empty() ? asset.GetAssetPath() : boost::filesystem::path(asset.GetResolvedPath()).generic_string();
}

};  // namespace v3d::moya::hydra::prim
