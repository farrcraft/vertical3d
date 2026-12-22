/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Fields.h"

#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Scene.h>
#include <pxr/imaging/hd/dataSource.h>
#include <pxr/usd/sdf/path.h>

#include <optional>
#include <string>

#include "prim/Volume.h"
#include "Setter.h"

namespace v3d::moya::hydra {

Fields::Fields(scene::Scene & scene, Setter & setter) : scene_(scene), setter_(setter) {
}

bool Fields::read(const PXR_NS::SdfPath & path, const PXR_NS::HdContainerDataSourceHandle & prim) {
    const prim::Field field = prim::Field::read(prim);
    for (const std::string & note : field.notes) {
        setter_.warn("hdMoya: the field " + path.GetString() + " " + note);
    }
    auto [held, fresh] = fields_.try_emplace(path);
    if (fresh) {
        held->second.handle = scene_.create("openVDBAsset", path.GetString());
    }
    return setter_.reassign(held->second.handle, "openVDBAsset", held->second.set, field.parameters) || fresh;
}

bool Fields::remove(const PXR_NS::SdfPath & path) {
    const auto held = fields_.find(path);
    if (held == fields_.end()) {
        return false;
    }
    scene_.remove(held->second.handle);
    fields_.erase(held);
    return true;
}

bool Fields::removeUnder(const PXR_NS::SdfPath & path) {
    return std::erase_if(fields_, [this, &path](const auto & held) {
        const bool under = held.first.HasPrefix(path);
        if (under) {
            scene_.remove(held.second.handle);
        }
        return under;
    }) != 0;
}

std::optional<scene::Handle> Fields::find(const PXR_NS::SdfPath & path) const {
    const auto held = fields_.find(path);
    return held == fields_.end() ? std::nullopt : std::optional<scene::Handle>(held->second.handle);
}

};  // namespace v3d::moya::hydra
