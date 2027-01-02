/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "ToneTable.h"

#include <api/render/realtime/frame/Frame.h>
#include <api/render/realtime/frame/Pass.h>
#include <api/render/realtime/frame/Recorder.h>
#include <api/render/realtime/frame/RenderTarget.h>
#include <api/render/realtime/renderer/FullScreen.h>
#include <api/render/realtime/renderer/Services.h>
#include <api/render/realtime/renderer/internal/ToneLayout.h>
#include <api/render/realtime/resource/Handle.h>
#include <api/render/realtime/vulkan/memory/TextureFactory.h>

#include <cstdint>
#include <iterator>

#include <boost/make_shared.hpp>

namespace v3d::render::realtime::renderer {

namespace {

/**
 * The transform, evaluated at each of the table's entries.
 **/
const uint32_t fillShader[] =
#include "shaders/tone_fill.frag.inc"
;  // NOLINT(whitespace/semicolon)

/**
 * Half floats, because the light between two entries has to stay close to the transform's in the
 * dark. Every device can draw into this format and filter it.
 **/
const VkFormat tableFormat = VK_FORMAT_R16G16B16A16_SFLOAT;

const uint32_t side = internal::TONE_SIZE;
const uint32_t columns = internal::TONE_COLUMNS;

};  // namespace

/**
 **/
ToneTable::ToneTable(const Services& services) :
    services_(services) {
}

/**
 **/
resource::TextureHandle ToneTable::texture() {
    if (!texture_.valid()) {
        texture_ = fill();
    }
    return texture_;
}

/**
 **/
resource::TextureHandle ToneTable::fill() const {
    const boost::shared_ptr<frame::RenderTarget> slices = boost::make_shared<frame::RenderTarget>(services_.device, services_.ring,
        frame::RenderTarget::Spec{.width = side * columns, .height = side * (side / columns), .colour = tableFormat});

    FullScreen::Spec spec;
    spec.name = "tone table";
    spec.fragment.assign(std::begin(fillShader), std::end(fillShader));
    spec.colour = tableFormat;
    FullScreen filler(services_, spec);
    // the fill reads nothing, and a full-screen pass is given at least one image
    const resource::MaterialHandle nothing = filler.source({services_.textures->white()});

    frame::Frame drawn;
    const boost::shared_ptr<frame::Pass> pass = drawn.pass("tone table");
    pass->target(slices);
    filler.submit(nothing, pass.get());
    try {
        services_.uploader->submit([this, &drawn](VkCommandBuffer commands) {
            frame::Recorder::record(commands, drawn, frame::Recorder::Target(), *services_.resources, nullptr);
        });
    } catch (...) {
        filler.release(nothing);
        throw;
    }
    // released through the ring, as the pipeline and the flat picture are, so all three outlive
    // the fill
    filler.release(nothing);

    const vulkan::memory::TextureFactory factory(services_.device, services_.uploader);
    return services_.textures->unslotted(factory.volume(slices->texture().image, VkExtent3D{side, side, side}));
}

};  // namespace v3d::render::realtime::renderer
