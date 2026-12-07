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
#include <pxr/imaging/hd/camera.h>
#include <pxr/imaging/hd/renderIndex.h>
#include <pxr/imaging/hd/renderPassState.h>
#include <pxr/imaging/hd/tokens.h>
#include <pxr/imaging/hd/types.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <string>
#include <utility>
#include <vector>

#include "Products.h"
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
    if (const PXR_NS::HdCamera * camera = renderPassState->GetCamera()) {
        framed.camera = camera->GetId();
    }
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
    if (delegate_.described() || delegate_.traced()) {
        return;
    }

    // the channels the AOVs read are made before the buffers are bound to them
    std::vector<std::pair<RenderBuffer *, PXR_NS::TfToken>> given;
    std::vector<Products::Bound> aovs;
    for (const PXR_NS::HdRenderPassAovBinding & binding : renderPassState->GetAovBindings()) {
        PXR_NS::HdRenderBuffer * found = binding.renderBuffer;
        if (found == nullptr) {
            found = dynamic_cast<PXR_NS::HdRenderBuffer *>(GetRenderIndex()->GetBprim(PXR_NS::HdPrimTypeTokens->renderBuffer, binding.renderBufferId));
        }
        auto * buffer = dynamic_cast<RenderBuffer *>(found);
        if (buffer == nullptr) {
            continue;
        }
        given.emplace_back(buffer, binding.aovName);
        if (binding.aovName != PXR_NS::HdAovTokens->color) {
            aovs.push_back(Products::Bound { .name = binding.aovName.GetString(), .components = static_cast<std::uint32_t>(PXR_NS::HdGetComponentCount(buffer->GetFormat())) });
        }
    }
    delegate_.bind(aovs);

    std::vector<Renderer::Binding> bindings;
    for (const auto & [buffer, aov] : given) {
        if (aov == PXR_NS::HdAovTokens->color) {
            bindings.push_back(Renderer::Binding { .buffer = buffer, .holds = Renderer::Binding::Holds::Beauty, .channel = {} });
            continue;
        }
        std::string channel = delegate_.read(aov.GetString());
        if (channel.empty()) {
            buffer->converge(true);
            continue;
        }
        const Renderer::Binding::Holds holds = aov == PXR_NS::HdAovTokens->depth ? Renderer::Binding::Holds::Depth : Renderer::Binding::Holds::Channel;
        bindings.push_back(Renderer::Binding { .buffer = buffer, .holds = holds, .channel = std::move(channel) });
    }
    if (bindings != bound_) {
        bound_ = bindings;
        delegate_.renderer().bind(bindings);
    }
    delegate_.renderer().run();
}

};  // namespace v3d::moya::hydra
