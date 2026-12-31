/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Meter.h"

#include <api/log/Logger.h>
#include <api/render/realtime/frame/Frame.h>
#include <api/render/realtime/frame/Pass.h>
#include <api/render/realtime/frame/RenderTarget.h>
#include <api/render/realtime/renderer/FullScreen.h>
#include <api/render/realtime/renderer/Services.h>
#include <api/render/realtime/renderer/internal/MeterLayout.h>
#include <api/render/realtime/resource/Handle.h>
#include <api/render/realtime/vulkan/pipeline/Sampler.h>
#include <api/render/realtime/vulkan/pipeline/Texture.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <iterator>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include <boost/make_shared.hpp>

namespace v3d::render::realtime::renderer {

namespace {

const uint32_t measureShader[] =
#include "shaders/meter_measure.frag.inc"
;  // NOLINT(whitespace/semicolon)

const uint32_t averageShader[] =
#include "shaders/meter_average.frag.inc"
;  // NOLINT(whitespace/semicolon)

const uint32_t followShader[] =
#include "shaders/meter_follow.frag.inc"
;  // NOLINT(whitespace/semicolon)

/**
 * A sum and its share, as whole floats, so that no size of scene loses the average to rounding.
 * Every device can draw into both formats and fetch a texel of each.
 **/
const VkFormat totalFormat = VK_FORMAT_R32G32_SFLOAT;
const VkFormat exposureFormat = VK_FORMAT_R32_SFLOAT;

};  // namespace

/**
 **/
Meter::Meter(const Services& services, const boost::shared_ptr<frame::RenderTarget>& scene, const std::string& name) :
    services_(services),
    scene_(scene),
    name_(name) {
    const uint32_t frames = services_.ring->framesInFlight();
    if (frames < 2) {
        throw std::runtime_error("An exposure that follows a scene needs two frames in flight or more");
    }

    // every read is of one texel, which no filter may touch
    vulkan::pipeline::Sampler::Spec point;
    point.filter = VK_FILTER_NEAREST;
    point.mipmap = VK_SAMPLER_MIPMAP_MODE_NEAREST;
    nearest_ = boost::make_shared<vulkan::pipeline::Sampler>(services_.device, point);

    measure_ = boost::make_shared<FullScreen>(services_, FullScreen::Spec{.name = "meter measure",
        .fragment = std::vector<uint32_t>(std::begin(measureShader), std::end(measureShader)), .colour = totalFormat});
    average_ = boost::make_shared<FullScreen>(services_, FullScreen::Spec{.name = "meter average",
        .fragment = std::vector<uint32_t>(std::begin(averageShader), std::end(averageShader)), .colour = totalFormat});
    follow_ = boost::make_shared<FullScreen>(services_, FullScreen::Spec{.name = "meter follow",
        .fragment = std::vector<uint32_t>(std::begin(followShader), std::end(followShader)), .sources = 2, .colour = exposureFormat,
        .push = sizeof(Push)});
    exposure_ = boost::make_shared<frame::RenderTarget>(services_.device, services_.ring,
        frame::RenderTarget::Spec{.width = 1, .height = 1, .colour = exposureFormat, .images = frames});
    try {
        for (uint32_t slot = 0; slot < frames; slot++) {
            held_.push_back(nearest(*exposure_, slot));
        }
        chain_ = chain();
    } catch (...) {
        // no destructor runs for a constructor that throws
        release();
        throw;
    }
}

/**
 **/
Meter::~Meter() {
    // a destructor must not throw. A release only retires objects through the ring, which
    // throws only when out of memory. They then stay registered until the context is destroyed
    try {
        release();
    } catch (const std::exception& error) {
        services_.logger->get()->error("Could not release the exposure meter of {}: {}", name_, error.what());
    }
}

/**
 **/
void Meter::release() const {
    release(chain_);
    for (const resource::TextureHandle& held : held_) {
        services_.textures->release(held);
    }
}

/**
 **/
void Meter::release(const Chain& chain) const {
    for (const resource::MaterialHandle& follows : chain.follows) {
        follow_->release(follows);
    }
    for (std::size_t level = 0; level < chain.sources.size(); level++) {
        (level == 0 ? measure_ : average_)->release(chain.sources[level]);
    }
    for (const resource::TextureHandle& texture : chain.textures) {
        services_.textures->release(texture);
    }
}

/**
 **/
resource::TextureHandle Meter::nearest(const frame::RenderTarget& target, uint32_t slot) const {
    vulkan::pipeline::Texture texture = target.texture(slot);
    texture.sampler = nearest_;
    return services_.textures->unslotted(texture);
}

/**
 **/
Meter::Chain Meter::chain() const {
    const uint32_t side = internal::METER_SIDE;
    Chain made;
    try {
        VkExtent2D extent = scene_->extent();
        made.textures.push_back(nearest(*scene_, 0));
        do {
            // rounded up, so the texels past the last whole square are measured too
            extent.width = (extent.width + side - 1) / side;
            extent.height = (extent.height + side - 1) / side;
            made.sources.push_back((made.targets.empty() ? measure_ : average_)->source({made.textures.back()}));
            made.targets.push_back(boost::make_shared<frame::RenderTarget>(services_.device, services_.ring,
                frame::RenderTarget::Spec{.width = extent.width, .height = extent.height, .colour = totalFormat}));
            made.textures.push_back(nearest(*made.targets.back(), 0));
        } while (extent.width > 1 || extent.height > 1);
        for (const resource::TextureHandle& held : held_) {
            made.follows.push_back(follow_->source({made.textures.back(), held}));
        }
    } catch (...) {
        release(made);
        throw;
    }
    return made;
}

/**
 **/
void Meter::resize() {
    // built before the old one is let go, so a chain that cannot be made leaves the old in use
    Chain made = chain();
    release(chain_);
    chain_ = std::move(made);
    resized_ = true;
}

/**
 **/
void Meter::check(const Follow& follow, float offset) {
    const std::array<float, 6> given = { follow.elapsed, follow.brighten, follow.darken, follow.lowest, follow.highest, offset };
    const bool finite = std::ranges::all_of(given, [](float number) { return std::isfinite(number); });
    if (!finite) {
        throw std::invalid_argument("An exposure that follows a scene was given a number that is not finite");
    }
    if (follow.elapsed < 0.0F || follow.brighten < 0.0F || follow.darken < 0.0F) {
        throw std::invalid_argument("An exposure that follows a scene was given a time or a rate below 0");
    }
    if (follow.lowest > follow.highest) {
        throw std::invalid_argument("An exposure that follows a scene was given a lowest exposure above its highest");
    }
}

/**
 **/
float Meter::share(float rate, float elapsed) noexcept {
    // what is left of the way shrinks by the same factor in each equal time, so two half steps
    // go as far as one whole step
    return -std::expm1(-rate * elapsed);
}

/**
 **/
Meter::Moved Meter::moved(const Follow& follow) {
    const uint64_t recording = services_.ring->recording();
    Moved moved{.elapsed = follow.elapsed, .cut = follow.cut};
    if (recording_ == recording) {
        // the last frame never reached the device, and this one is drawn in its place
        moved.elapsed += moved_.elapsed;
        moved.cut = moved.cut || moved_.cut;
    } else if (!recording_ || recording != *recording_ + 1) {
        // the frame before holds no exposure of this scene
        moved.cut = true;
    }
    recording_ = recording;
    moved_ = moved;
    return moved;
}

/**
 **/
std::string Meter::pass(std::size_t level) const {
    return name_ + " meter " + std::to_string(level);
}

/**
 **/
std::string Meter::pass() const {
    return name_ + " exposure";
}

/**
 **/
void Meter::submit(frame::Frame* frame, const Follow& follow, float offset) {
    check(follow, offset);
    if (resized_) {
        // a pass keeps the targets it was told it reads, and there may be fewer passes now
        remove(frame);
        resized_ = false;
    }
    levels_ = chain_.targets.size();

    for (std::size_t level = 0; level < levels_; level++) {
        const boost::shared_ptr<frame::Pass> measured = frame->pass(pass(level));
        measured->target(chain_.targets[level]);
        measured->reads(level == 0 ? scene_ : chain_.targets[level - 1]);
        (level == 0 ? measure_ : average_)->submit(chain_.sources[level], measured.get());
    }

    const Moved since = moved(follow);
    const Push push{.offset = offset, .lowest = follow.lowest, .highest = follow.highest,
        .rising = since.cut ? 1.0F : share(follow.brighten, since.elapsed),
        .falling = since.cut ? 1.0F : share(follow.darken, since.elapsed)};
    const boost::shared_ptr<frame::Pass> moving = frame->pass(pass());
    moving->target(exposure_);
    moving->reads(chain_.targets.back());
    follow_->submit(chain_.follows[exposure_->previous()], moving.get(), std::as_bytes(std::span(&push, 1)));
}

/**
 **/
void Meter::remove(frame::Frame* frame) const {
    for (std::size_t level = 0; level < levels_; level++) {
        frame->remove(pass(level));
    }
    frame->remove(pass());
}

/**
 **/
const boost::shared_ptr<frame::RenderTarget>& Meter::exposure() const noexcept {
    return exposure_;
}

};  // namespace v3d::render::realtime::renderer
