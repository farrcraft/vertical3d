/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "SubsetSprim.h"

#include <pxr/imaging/hd/changeTracker.h>
#include <pxr/imaging/hd/renderDelegate.h>
#include <pxr/imaging/hd/sceneDelegate.h>
#include <pxr/imaging/hd/sprim.h>
#include <pxr/imaging/hd/types.h>
#include <pxr/usd/sdf/path.h>

namespace v3d::moya::hydra {

SubsetSprim::SubsetSprim(const PXR_NS::SdfPath & id) : PXR_NS::HdSprim(id) {
}

void SubsetSprim::Sync(PXR_NS::HdSceneDelegate * /*sceneDelegate*/, PXR_NS::HdRenderParam * /*renderParam*/, PXR_NS::HdDirtyBits * dirtyBits) {
    *dirtyBits = PXR_NS::HdChangeTracker::Clean;
}

PXR_NS::HdDirtyBits SubsetSprim::GetInitialDirtyBitsMask() const {
    return PXR_NS::HdChangeTracker::Clean;
}

};  // namespace v3d::moya::hydra
