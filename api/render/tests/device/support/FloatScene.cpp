/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "FloatScene.h"

#include <api/image/Image.h>
#include <api/render/realtime/frame/Frame.h>
#include <api/render/realtime/frame/Pass.h>
#include <api/render/realtime/frame/RenderTarget.h>
#include <api/render/realtime/renderer/FullScreen.h>
#include <api/render/realtime/renderer/Grade.h>
#include <api/render/realtime/resource/Handle.h>
#include <api/render/realtime/resource/Textures.h>
#include <api/render/realtime/vulkan/memory/TextureFactory.h>
#include <api/render/tests/device/support/Headless.h>

#include <cstdint>
#include <iterator>
#include <vector>

#include <boost/make_shared.hpp>

using v3d::render::realtime::frame::Frame;
using v3d::render::realtime::frame::Pass;
using v3d::render::realtime::frame::RenderTarget;
using v3d::render::realtime::renderer::FullScreen;
using v3d::render::realtime::renderer::Grade;
using v3d::render::realtime::resource::MaterialHandle;
using v3d::render::realtime::resource::TextureHandle;
using v3d::render::realtime::vulkan::memory::TextureFactory;

namespace v3d::test {

namespace {

const VkFormat sceneFormat = VK_FORMAT_R16G16B16A16_SFLOAT;

const uint32_t copyShader[] =
#include "shaders/copy.frag.inc"
;  // NOLINT(whitespace/semicolon) - the initialiser it terminates is the include above

FullScreen::Spec copying() {
    FullScreen::Spec spec;
    spec.name = "float scene";
    spec.fragment.assign(std::begin(copyShader), std::end(copyShader));
    spec.colour = sceneFormat;
    return spec;
}

TextureHandle upload(const Headless& headless, const std::vector<float>& light, const VkExtent2D& size) {
    const TextureFactory::Texels texels{.data = light.data(), .width = size.width, .height = size.height};
    return headless.context->textures()->texture(texels).value();
}

};  // namespace

/**
 **/
FloatScene::FloatScene(Headless* headless, const std::vector<float>& light, uint32_t width, uint32_t height) :
headless_(headless),
target_(boost::make_shared<RenderTarget>(*headless->context, RenderTarget::Spec{.width = width, .height = height, .colour = sceneFormat})),
copy_(headless->context->services(), copying()),
light_(upload(*headless, light, VkExtent2D{width, height})),
source_(copy_.source({light_})) {
}

/**
 **/
FloatScene::~FloatScene() {
    copy_.release(source_);
    headless_->context->textures()->release(light_);
}

/**
 **/
const boost::shared_ptr<RenderTarget>& FloatScene::target() const noexcept {
    return target_;
}

/**
 **/
void FloatScene::draw(Frame* frame) const {
    const boost::shared_ptr<Pass> drawn = frame->pass("scene");
    drawn->target(target_);
    copy_.submit(source_, drawn.get());
}

/**
 **/
boost::shared_ptr<image::Image> FloatScene::graded(const Grade& grade,
    const MaterialHandle& source, const Shown& shown) {
    const boost::shared_ptr<RenderTarget> output = boost::make_shared<RenderTarget>(
        *headless_->context, RenderTarget::Spec{.width = target_->extent().width,
            .height = target_->extent().height, .colour = shown.format});

    Frame frame;
    draw(&frame);
    const boost::shared_ptr<Pass> post = frame.pass("grade");
    post->target(output);
    post->reads(target_);
    grade.submit(source, post.get(), shown.exposure);
    return headless_->picture(frame, *output, shown.path);
}

};  // namespace v3d::test
