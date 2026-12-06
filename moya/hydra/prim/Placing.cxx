/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Placing.h"

#include <pxr/base/tf/token.h>
#include <pxr/base/vt/array.h>
#include <pxr/imaging/hd/dataSource.h>
#include <pxr/imaging/hd/instancedBySchema.h>
#include <pxr/imaging/hd/purposeSchema.h>
#include <pxr/imaging/hd/visibilitySchema.h>
#include <pxr/usd/sdf/path.h>

#include "Transform.h"
#include "Value.h"

namespace v3d::moya::hydra::prim {

Placing Placing::read(const PXR_NS::HdContainerDataSourceHandle & prim) {
    Placing placing;
    placing.transform = transformOf(prim);
    placing.visible = valueOf(PXR_NS::HdVisibilitySchema::GetFromParent(prim).GetVisibility(), true);
    placing.purpose = valueOf(PXR_NS::HdPurposeSchema::GetFromParent(prim).GetPurpose(), PXR_NS::TfToken("default"));
    const PXR_NS::VtArray<PXR_NS::SdfPath> instancers = valueOf(PXR_NS::HdInstancedBySchema::GetFromParent(prim).GetPaths(), PXR_NS::VtArray<PXR_NS::SdfPath>());
    placing.instanced = !instancers.empty();
    return placing;
}

};  // namespace v3d::moya::hydra::prim
