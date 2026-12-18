/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <pxr/base/tf/token.h>
#include <pxr/imaging/hd/renderIndex.h>
#include <pxr/imaging/hd/renderPass.h>
#include <pxr/imaging/hd/renderPassState.h>
#include <pxr/imaging/hd/rprimCollection.h>
#include <pxr/pxr.h>

#include <vector>

#include "Renderer.h"

namespace v3d::moya::hydra {

class RenderDelegate;

/**
 * A render pass that starts the delegate's render and returns at once. A host calls Execute()
 * until the pass has converged.
 *
 * **The framing is the options'.** The display window gives the resolution, and the data window,
 * within it, the crop window, so that a buffer is the data window's size. A host that gives no
 * framing renders its viewport whole.
 *
 * **The beauty is written to each buffer bound to `color`**, and the channel each other AOV
 * reads to its buffer, clip-space depths for `depth`. A buffer of an AOV that reads no channel is
 * left as it was allocated, and is converged at once.
 *
 * **It has converged once the render has ended** with every sample the scene takes, or every pixel
 * stopped.
 **/
class RenderPass final : public PXR_NS::HdRenderPass {
 public:
    RenderPass(PXR_NS::HdRenderIndex * index, const PXR_NS::HdRprimCollection & collection, RenderDelegate & delegate);

    bool IsConverged() const override;

 protected:
    void _Execute(  // NOLINT(bugprone-reserved-identifier) - Hydra names the method
        const PXR_NS::HdRenderPassStateSharedPtr & renderPassState, const PXR_NS::TfTokenVector & renderTags) override;

 private:
    RenderDelegate & delegate_;
    // the buffers last bound, so that a pass that binds the same ones binds nothing
    std::vector<Renderer::Binding> bound_;
};

};  // namespace v3d::moya::hydra
