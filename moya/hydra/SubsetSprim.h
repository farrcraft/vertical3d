/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <pxr/imaging/hd/renderDelegate.h>
#include <pxr/imaging/hd/sceneDelegate.h>
#include <pxr/imaging/hd/sprim.h>
#include <pxr/imaging/hd/types.h>
#include <pxr/pxr.h>
#include <pxr/usd/sdf/path.h>

namespace v3d::moya::hydra {

/**
 * A geometry subset as Hydra's Sprim, which holds nothing. Without one the render index marks the
 * subset's mesh dirty as an Rprim, and posts an error, since the delegate makes no Rprims.
 **/
class SubsetSprim final : public PXR_NS::HdSprim {
 public:
    explicit SubsetSprim(const PXR_NS::SdfPath & id);

    void Sync(PXR_NS::HdSceneDelegate * sceneDelegate, PXR_NS::HdRenderParam * renderParam, PXR_NS::HdDirtyBits * dirtyBits) override;
    PXR_NS::HdDirtyBits GetInitialDirtyBitsMask() const override;
};

};  // namespace v3d::moya::hydra
