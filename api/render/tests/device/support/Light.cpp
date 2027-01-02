/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Light.h"

#include <api/image/Image.h>
#include <api/render/realtime/frame/Frame.h>
#include <api/render/realtime/frame/Pass.h>
#include <api/render/realtime/frame/RenderTarget.h>
#include <api/render/realtime/renderer/FullScreen.h>
#include <api/render/realtime/resource/Handle.h>
#include <api/render/realtime/resource/Textures.h>
#include <api/render/tests/device/support/Headless.h>

#include <cstddef>
#include <cstdint>
#include <iterator>
#include <span>

#include <boost/make_shared.hpp>

using v3d::render::realtime::frame::Frame;
using v3d::render::realtime::frame::Pass;
using v3d::render::realtime::frame::RenderTarget;
using v3d::render::realtime::renderer::FullScreen;
using v3d::render::realtime::resource::MaterialHandle;
using v3d::render::realtime::resource::TextureHandle;

namespace v3d::test {

namespace {

const uint32_t scaledShader[] =
#include "shaders/scaled.frag.inc"
;  // NOLINT(whitespace/semicolon) - the initialiser it terminates is the include above

};  // namespace

/**
 **/
boost::shared_ptr<image::Image> readLight(Headless* headless, Frame* frame, const boost::shared_ptr<RenderTarget>& target,
    const Reading& reading) {
    FullScreen::Spec spec;
    spec.name = "read light";
    spec.fragment.assign(std::begin(scaledShader), std::end(scaledShader));
    spec.colour = reading.format;
    spec.push = sizeof(float);
    FullScreen reader(headless->context->services(), spec);
    const TextureHandle light = headless->context->textures()->texture(*target);
    const MaterialHandle source = reader.source({light});

    const boost::shared_ptr<RenderTarget> output = boost::make_shared<RenderTarget>(*headless->context,
        RenderTarget::Spec{.width = target->extent().width, .height = target->extent().height, .colour = reading.format});
    const boost::shared_ptr<Pass> pass = frame->pass("read light");
    pass->target(output);
    pass->reads(target);
    reader.submit(source, pass.get(), std::as_bytes(std::span(&reading.scale, 1)));
    const boost::shared_ptr<image::Image> picture = headless->picture(*frame, *output, reading.path);

    reader.release(source);
    headless->context->textures()->release(light);
    return picture;
}

};  // namespace v3d::test
