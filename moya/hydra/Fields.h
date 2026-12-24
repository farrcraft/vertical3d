/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/Value.h>
#include <pxr/imaging/hd/dataSource.h>
#include <pxr/pxr.h>
#include <pxr/usd/sdf/path.h>

#include <map>
#include <optional>
#include <string>

#include "Setter.h"

namespace v3d::moya::hydra {

/** The OpenVDB field prims the walk reads, each an `openVDBAsset` of its path. **/
class Fields final {
 public:
    Fields(scene::Scene & scene, Setter & setter);

    /** Writes a field prim's object. Whether it edited. **/
    bool read(const PXR_NS::SdfPath & path, const PXR_NS::HdContainerDataSourceHandle & prim);

    /** Removes the object of a path, if it holds one. Whether it did. **/
    bool remove(const PXR_NS::SdfPath & path);

    /** Removes the object of every field under a path. Whether it removed any. **/
    bool removeUnder(const PXR_NS::SdfPath & path);

    /** The object of a field prim, or nothing when it holds none of that path. **/
    std::optional<scene::Handle> find(const PXR_NS::SdfPath & path) const;

 private:
    /** A field prim's object, and the parameters last set there. **/
    struct Held {
        scene::Handle handle;
        std::map<std::string, scene::Value> set;
    };

    scene::Scene & scene_;
    Setter & setter_;
    std::map<PXR_NS::SdfPath, Held> fields_;
};

};  // namespace v3d::moya::hydra
