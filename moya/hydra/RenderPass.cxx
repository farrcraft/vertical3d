/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "RenderPass.h"

#include <api/type/Checked.h>
#include <pxr/base/gf/range2f.h>
#include <pxr/base/gf/rect2i.h>
#include <pxr/base/gf/vec4f.h>
#include <pxr/imaging/cameraUtil/framing.h>
#include <pxr/imaging/hd/aov.h>
#include <pxr/imaging/hd/renderIndex.h>
#include <pxr/imaging/hd/renderPassState.h>
#include <pxr/imaging/hd/tokens.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <vector>

#include "RenderBuffer.h"
#include "RenderDelegate.h"
#include "Renderer.h"
#include "Walk.h"

#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

namespace v3d::moya::hydra {

namespace {

/** A width and a height in pixels, each rounded, or zero for one that is not a count of pixels. **/
glm::ivec2 pixels(float width, float height) {
    const v3d::type::Range<std::int32_t> range { .minimum = 1, .maximum = std::numeric_limits<std::int32_t>::max() };
    return glm::ivec2 { v3d::type::toInteger(std::round(width), range).value_or(0), v3d::type::toInteger(std::round(height), range).value_or(0) };
}

};  // namespace

RenderPass::RenderPass(PXR_NS::HdRenderIndex * index, const PXR_NS::HdRprimCollection & collection, RenderDelegate & delegate) :
    PXR_NS::HdRenderPass(index, collection), delegate_(delegate) {
}

bool RenderPass::IsConverged() const {
    return delegate_.renderer().converged();
}

void RenderPass::_Execute(const PXR_NS::HdRenderPassStateSharedPtr & renderPassState, const PXR_NS::TfTokenVector & /*renderTags*/) {
    // the crop window is RI's, the share of the resolution from the left and from the top
    Walk::Framing framed { .policy = renderPassState->GetOverrideWindowPolicy() };
    if (const PXR_NS::CameraUtilFraming & framing = renderPassState->GetFraming(); framing.IsValid()) {
        const PXR_NS::GfVec2f min = framing.displayWindow.GetMin();
        const PXR_NS::GfVec2f size = framing.displayWindow.GetSize();
        framed.resolution = pixels(size[0], size[1]);
        const PXR_NS::GfRect2i & data = framing.dataWindow;
        const auto share = [](float at, float extent) { return std::clamp(at / extent, 0.0F, 1.0F); };
        framed.crop = glm::vec4 { share(static_cast<float>(data.GetMinX()) - min[0], size[0]), share(static_cast<float>(data.GetMaxX() + 1) - min[0], size[0]),
            share(static_cast<float>(data.GetMinY()) - min[1], size[1]), share(static_cast<float>(data.GetMaxY() + 1) - min[1], size[1]) };
        if (framing.pixelAspectRatio > 0.0F) {
            framed.pixelAspect = framing.pixelAspectRatio;
        }
    } else {
        const PXR_NS::GfVec4f & viewport = renderPassState->GetViewport();
        framed.resolution = pixels(viewport[2], viewport[3]);
    }
    if (framed.resolution.x > 0 && framed.resolution.y > 0) {
        delegate_.frame(framed);
    }
    if (delegate_.described()) {
        return;
    }

    std::vector<RenderBuffer *> buffers;
    for (const PXR_NS::HdRenderPassAovBinding & binding : renderPassState->GetAovBindings()) {
        PXR_NS::HdRenderBuffer * given = binding.renderBuffer;
        if (given == nullptr) {
            given = dynamic_cast<PXR_NS::HdRenderBuffer *>(GetRenderIndex()->GetBprim(PXR_NS::HdPrimTypeTokens->renderBuffer, binding.renderBufferId));
        }
        auto * buffer = dynamic_cast<RenderBuffer *>(given);
        if (buffer == nullptr) {
            continue;
        }
        if (binding.aovName == PXR_NS::HdAovTokens->color) {
            buffers.push_back(buffer);
        } else {
            buffer->converge(true);
        }
    }
    if (buffers != bound_) {
        bound_ = buffers;
        delegate_.renderer().bind(buffers);
    }
    delegate_.renderer().run();
}

};  // namespace v3d::moya::hydra
