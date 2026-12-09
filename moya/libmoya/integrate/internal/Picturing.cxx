/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/integrate/internal/Picturing.h>

#include <api/type/Failure.h>
#include <moya/libmoya/colour/Config.h>
#include <moya/libmoya/colour/Transform.h>
#include <moya/libmoya/device/Device.h>
#include <moya/libmoya/device/Work.h>
#include <moya/libmoya/film/Film.h>
#include <moya/libmoya/film/Snapshot.h>
#include <moya/libmoya/integrate/Picture.h>
#include <moya/libmoya/integrate/Pictures.h>
#include <moya/libmoya/integrate/internal/Crop.h>
#include <moya/libmoya/integrate/internal/FirstHits.h>
#include <moya/libmoya/integrate/internal/LightPaths.h>
#include <moya/libmoya/integrate/internal/Records.h>
#include <moya/libmoya/integrate/internal/Sampling.h>
#include <moya/libmoya/integrate/internal/structures/Builder.h>
#include <moya/libmoya/integrate/internal/TrailSteps.h>
#include <moya/libmoya/kernel/camera/Camera.h>
#include <moya/libmoya/kernel/film/Pixels.h>
#include <moya/libmoya/kernel/integrate/PathInputs.h>
#include <moya/libmoya/kernel/sample/ZSobol.h>
#include <moya/libmoya/channel/Channel.h>
#include <moya/libmoya/channel/Channels.h>
#include <moya/libmoya/output/Png.h>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>

#include <glm/vec2.hpp>

namespace v3d::moya::integrate::internal {

namespace {

/** What a render throws when it makes a picture before show(). **/
constexpr const char * kUnshown = "a render session made a picture before it was shown how";

};  // namespace

Picturing::Picturing(device::Device & device, const colour::Config & config, const boost::shared_ptr<log::Logger> & logger) :
    device_(device), work_(device.work()), config_(config), logger_(logger), denoiser_(device, work_, logger) {
}

std::expected<void, v3d::type::Failure> Picturing::show(const Pictures & pictures) {
    const std::string display = pictures.display.empty() ? config_.defaultDisplay() : pictures.display;
    const std::expected<colour::Transform, v3d::type::Failure> shown = config_.display(display, pictures.view.empty() ? config_.defaultView(display) : pictures.view);
    if (!shown) {
        return std::unexpected(shown.error());
    }
    display_.emplace(*shown);
    pictures_ = pictures;
    return {};
}

void Picturing::began(const glm::uvec2 & resolution, bool held) {
    // the first coarse pass's blocks are the least power of two that makes the film coarse enough
    block_ = 1U;
    const std::uint32_t longer = std::max(resolution.x, resolution.y);
    while (pictures_ && pictures_->coarsest != 0U && (longer + block_ - 1U) / block_ > pictures_->coarsest) {
        block_ *= 2U;
    }
    fresh_ = true;
    unseen_ = held;
    settled_ = false;
}

std::expected<bool, v3d::type::Failure> Picturing::coarsen(const structures::Builder & structures, const Sampling & sampling, std::uint64_t version,
    const std::function<bool()> & during) {
    if (!display_) {
        throw std::logic_error(kUnshown);
    }
    // the blocks the window covers, of a grid that starts at the image's top left
    const std::uint32_t block = block_;
    const Window & window = sampling.window();
    const glm::uvec2 low = window.origin / block;
    const glm::uvec2 high = (window.origin + window.size + (block - 1U)) / block;
    const glm::uvec2 size = high - low;
    film::Film film(device_, size, {});
    const FirstHits hits(device_, {}, film, structures.prototypes().primvarNames, logger_);
    const LightPaths paths(device_, {}, film, structures.lights().labels(), logger_);
    const Records records(device_, size, 1, false);
    const TrailSteps trail(device_, size, false);
    if (std::expected<void, v3d::type::Failure> ready = work_->ready(); !ready) {
        return std::unexpected(ready.error());
    }
    kernel::camera::Camera camera = sampling.camera();
    camera.resolution /= static_cast<float>(block);
    const kernel::sample::ZSobol sampler(1, (sampling.image() + (block - 1U)) / block, 0, sampling.frame(), low);
    bool ran = true;
    film.pass([&](const kernel::film::Pixels & pixels) {
        kernel::integrate::PathInputs params = sampling.paths(structures, pixels, 0, 1, 1);
        params.camera = camera;
        params.sampler = sampler;
        params.firstHits = hits.view();
        params.features = hits.features();
        params.trail = trail.view();
        params.expressions = paths.view();
        params.covered = records.view();
        ran = work_->paths(size, params, structures.tracing().traversal(), structures.textures(), structures.groups(), during);
    });
    if (!ran) {
        return false;
    }

    // each pixel of the picture takes the colour of the block it is in
    const std::vector<std::uint8_t> blocks = output::displayed(film.snapshot(), *display_);
    Picture out { .version = version,
        .samples = 1,
        .total = sampling.total(),
        .block = block,
        .resolution = window.size,
        .image = sampling.image(),
        .origin = window.origin };
    out.rgb.resize(static_cast<std::size_t>(window.size.x) * window.size.y * 3U);
    for (std::uint32_t y = 0; y < window.size.y; ++y) {
        const std::size_t row = ((window.origin.y + y) / block) - low.y;
        for (std::uint32_t x = 0; x < window.size.x; ++x) {
            const std::size_t from = ((row * size.x) + ((window.origin.x + x) / block) - low.x) * 3U;
            const std::size_t to = ((static_cast<std::size_t>(y) * window.size.x) + x) * 3U;
            std::copy_n(blocks.begin() + static_cast<std::ptrdiff_t>(from), 3, out.rgb.begin() + static_cast<std::ptrdiff_t>(to));
        }
    }
    shown(out);
    block_ /= 2U;
    return true;
}

void Picturing::picture(const Sampling & sampling, std::uint64_t version, bool forced, bool last) {
    if (!pictures_ || (!forced && std::chrono::duration<double>(std::chrono::steady_clock::now() - pictured_).count() < pictures_->interval)) {
        return;
    }
    if (!display_) {
        throw std::logic_error(kUnshown);
    }
    const film::Snapshot snapshot = sampling.film().snapshot();
    const std::vector<channel::Channel> & outputs = sampling.outputs();
    Picture out { .version = version,
        .samples = sampling.first(),
        .total = sampling.total(),
        .block = 1,
        .resolution = sampling.window().size,
        .image = sampling.image(),
        .origin = sampling.window().origin,
        .rgb = output::displayed(snapshot, *display_) };
    if (pictures_->denoised && (last || sampling.first() >= pictures_->denoiseFrom)) {
        const film::Snapshot denoised { .resolution = snapshot.resolution, .stride = 3, .values = denoiser_.beauty(snapshot, sampling.film(), outputs, !last) };
        out.denoised = output::displayed(denoised, *display_);
    }
    if (pictures_->guides) {
        const std::optional<std::uint32_t> albedo = channel::guideOf(snapshot, outputs, "albedo");
        const std::optional<std::uint32_t> normal = channel::guideOf(snapshot, outputs, "denoisingNormal");
        if (albedo && normal) {
            out.albedo = output::displayed(snapshot, *albedo, *display_);
            out.normal = output::directions(snapshot, *normal);
        }
    }
    unseen_ = false;
    settled_ = last;
    shown(out);
}

bool Picturing::owing() const {
    return unseen_ || (pictures_ && pictures_->denoised && !settled_);
}

void Picturing::shown(const Picture & picture) {
    if (!pictures_) {
        throw std::logic_error(kUnshown);
    }
    fresh_ = false;
    if (pictures_->shown) {
        pictures_->shown(picture);
    }
    pictured_ = std::chrono::steady_clock::now();
}

};  // namespace v3d::moya::integrate::internal
