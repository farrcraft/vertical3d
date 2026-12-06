/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <pxr/base/tf/token.h>
#include <pxr/imaging/hd/dataSource.h>
#include <pxr/pxr.h>

#include <glm/mat4x4.hpp>

namespace v3d::moya::hydra::prim {

/** What places a geometry prim, and whether it is rendered. **/
struct Placing {
    glm::mat4 transform { 1.0F };
    bool doubleSided { false };
    bool visible { true };
    /** Its purpose, as USD names it, `default` when it gives none. **/
    PXR_NS::TfToken purpose;
    /** Whether an instancer places it, rather than the prim itself. **/
    bool instanced { false };

    bool operator==(const Placing & other) const = default;

    /**
     * The placing a prim's xform, visibility, purpose and instancing schemas give. It is
     * double-sided only when its reader says so.
     **/
    static Placing read(const PXR_NS::HdContainerDataSourceHandle & prim);
};

};  // namespace v3d::moya::hydra::prim
