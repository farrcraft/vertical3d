/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>
#include <moya/libmoya/colour/Transform.h>
#include <moya/libmoya/denoise/Denoiser.h>
#include <moya/libmoya/device/Device.h>
#include <moya/libmoya/device/Work.h>
#include <moya/libmoya/integrate/Picture.h>
#include <moya/libmoya/integrate/Pictures.h>
#include <moya/libmoya/integrate/internal/Sampling.h>
#include <moya/libmoya/integrate/internal/structures/Builder.h>

#include <chrono>
#include <cstdint>
#include <expected>
#include <functional>
#include <optional>

#include <boost/shared_ptr.hpp>

namespace v3d::log {
class Logger;
};  // namespace v3d::log

namespace v3d::moya::colour {
class Config;
};  // namespace v3d::moya::colour

namespace v3d::moya::integrate::internal {

/**
 * The pictures a render makes as it samples, once show() says how, and the denoiser of every
 * picture it gives. After each new version it renders coarse pictures first, which add nothing
 * to the film, each block half the side of the one before.
 **/
class Picturing final {
 public:
    Picturing(device::Device & device, const colour::Config & config, const boost::shared_ptr<log::Logger> & logger);

    /**
     * Makes pictures as Session::show() says.
     *
     * @return nothing, or why the configuration cannot show the display's view, which leaves the
     *         pictures as they were
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> show(const Pictures & pictures);

    /** Whether pictures are made. **/
    bool showing() const {
        return pictures_.has_value();
    }

    /**
     * Starts the pictures of a new version, whose film is of a resolution and holds samples
     * already when it was resumed.
     **/
    void began(const glm::uvec2 & resolution, bool held);

    /** Whether a coarse pass is next. **/
    bool coarse() const {
        return block_ > 1U;
    }

    /**
     * Runs the next coarse pass, into a film of its own, makes its picture, and halves the block
     * when it ran to its end.
     *
     * @return whether the pass ran to its end, or why the device cannot run it
     **/
    [[nodiscard]] std::expected<bool, v3d::type::Failure> coarsen(const structures::Builder & structures, const Sampling & sampling, std::uint64_t version,
        const std::function<bool()> & during);

    /** Says that a pass added samples no picture shows. **/
    void sampled() {
        unseen_ = true;
    }

    /**
     * Makes a picture of the film, when one is due or when forced. The last picture of a version
     * is denoised as a batch render denoises its beauty, and any other at OIDN's fast quality.
     **/
    void picture(const Sampling & sampling, std::uint64_t version, bool forced, bool last);

    /**
     * Whether a version that ends has a picture left to make: samples no picture shows, or a last
     * picture yet to be denoised.
     **/
    bool owing() const;

    /** Whether no picture shows the version yet. **/
    bool fresh() const {
        return fresh_;
    }

    /** The denoiser of the render's pictures, and of each picture() it gives. **/
    denoise::Denoiser & denoiser() {
        return denoiser_;
    }

 private:
    /** Hands a picture to the caller. **/
    void shown(const Picture & picture);

    device::Device & device_;
    boost::shared_ptr<device::Work> work_;
    const colour::Config & config_;
    boost::shared_ptr<log::Logger> logger_;
    denoise::Denoiser denoiser_;

    /** How pictures are made, and the transform to their display. **/
    std::optional<Pictures> pictures_{};
    std::optional<colour::Transform> display_{};

    /** When the last picture was made. **/
    std::chrono::steady_clock::time_point pictured_{};

    /** The side of the next coarse pass's blocks, or one once none is left. **/
    std::uint32_t block_ { 1 };

    /** Whether no picture shows this version yet. **/
    bool fresh_ { false };

    /** Whether the film holds samples that no picture shows. **/
    bool unseen_ { false };

    /** Whether the last picture is the last of its version. **/
    bool settled_ { false };
};

};  // namespace v3d::moya::integrate::internal
