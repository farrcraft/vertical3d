/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/scene/build/Parameters.h>
#include <pxr/imaging/hd/dataSource.h>
#include <pxr/pxr.h>

#include <string>
#include <vector>

#include "Shape.h"

namespace v3d::moya::hydra::prim {

/**
 * A volume prim, as the scene index's volume field binding, primvars, xform, visibility, purpose
 * and instancing schemas give it: one part, of moya's `volume`.
 *
 * **Its fields are its bindings.** Each binding names a field prim, and the name the volume's
 * material reads that field by, as `density`. The walk sets the volume's `fieldNames` and
 * `fields` from them, once it holds the field prims.
 **/
Shape volumeOf(const PXR_NS::HdContainerDataSourceHandle & prim);

/**
 * An OpenVDB field prim, as the scene index's volume field schema gives it: moya's
 * `openVDBAsset`.
 *
 * **Its file is its resolved path**, its directories separated by slashes, or the path as written
 * when it resolves to none. **Its grid is its `fieldName`**, the name of the grid in that file,
 * which is not the name a volume reads it by. A `fieldIndex` above zero, which chooses among
 * grids of the same name, is noted, since moya reads the first.
 **/
struct Field {
    scene::build::Parameters parameters;
    /** What was noted of the prim, as phrases about it. **/
    std::vector<std::string> notes;

    static Field read(const PXR_NS::HdContainerDataSourceHandle & prim);
};

};  // namespace v3d::moya::hydra::prim
