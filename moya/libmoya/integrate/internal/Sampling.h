/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>
#include <moya/libmoya/device/Device.h>
#include <moya/libmoya/device/Work.h>
#include <moya/libmoya/film/Film.h>
#include <moya/libmoya/film/Snapshot.h>
#include <moya/libmoya/film/State.h>
#include <moya/libmoya/integrate/Profile.h>
#include <moya/libmoya/integrate/Render.h>
#include <moya/libmoya/integrate/Trails.h>
#include <moya/libmoya/integrate/internal/Crop.h>
#include <moya/libmoya/integrate/internal/FirstHits.h>
#include <moya/libmoya/integrate/internal/Guiding.h>
#include <moya/libmoya/integrate/internal/Kept.h>
#include <moya/libmoya/integrate/internal/LightPaths.h>
#include <moya/libmoya/integrate/internal/Records.h>
#include <moya/libmoya/integrate/internal/structures/Builder.h>
#include <moya/libmoya/integrate/internal/TrailSteps.h>
#include <moya/libmoya/kernel/camera/Camera.h>
#include <moya/libmoya/kernel/film/Pixels.h>
#include <moya/libmoya/kernel/integrate/PathInputs.h>
#include <moya/libmoya/kernel/integrate/Settings.h>
#include <moya/libmoya/kernel/sample/ZSobol.h>
#include <moya/libmoya/channel/Channel.h>
#include <moya/libmoya/scene/Scene.h>

#include <chrono>
#include <cstdint>
#include <expected>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>

#include <glm/vec2.hpp>

namespace v3d::log {
class Logger;
};  // namespace v3d::log

namespace v3d::moya::integrate::internal {

/**
 * A render's film and what it samples into it: the camera, the sampler and the window of a
 * version, the film and what reads it, and the checkpoint it writes and resumes from. A version
 * starts the film again, and the samples it holds are counted from the first.
 **/
class Sampling final {
 public:
    Sampling(device::Device & device, const boost::shared_ptr<log::Logger> & logger, const Checkpoints & checkpoints, Profile * profile, Trails * trails);

    /**
     * Makes the camera, the sampler and the film of the scene's version, or empties the film it
     * has. A film made when resuming is restored from the checkpoint. A guided render on a device
     * that is its own host gets a field that has learned nothing, or the checkpoint's.
     *
     * @return the whole passes the film holds, or why the checkpoint cannot be resumed from
     **/
    [[nodiscard]] std::expected<std::uint32_t, v3d::type::Failure> build(const scene::Scene & scene, const structures::Builder & structures, bool resuming);

    /**
     * Runs one pass of a number of samples into the film, from the first the film lacks, and
     * counts them once the pass ends. The paths train the guiding field while it trains, and it
     * is updated when the samples the film holds reach an update's. A pass that is dropped leaves
     * the field as it was before the pass.
     *
     * @return whether the pass ran to its end, which a pass that cannot stop always does, or why
     *         the device cannot run it
     **/
    [[nodiscard]] std::expected<bool, v3d::type::Failure> sample(const structures::Builder & structures, std::uint32_t samples, std::uint32_t run,
        const std::function<bool()> & during);

    /**
     * The integrator's parameters for a pass into pixels: the structures, the camera, the sampler
     * and the records, and the samples from first, count of them, in runs of run. They give no
     * guiding field.
     **/
    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the first sample, its count, the run
    kernel::integrate::PathInputs paths(const structures::Builder & structures, const kernel::film::Pixels & pixels, std::uint32_t first, std::uint32_t count,
        std::uint32_t run) const;

    /**
     * The most samples of count the next pass may take, so that it ends at the guiding field's
     * next update, or count when the field is not updated within them.
     **/
    std::uint32_t before(std::uint32_t count) const;

    /** Whether the film holds every sample the version takes. **/
    bool full() const;

    /**
     * Whether the noise check after the last whole pass stopped every pixel. The check runs once
     * the film holds whole passes, and as many samples as the options' least, while the options
     * give a noise threshold.
     **/
    bool converged();

    /**
     * Writes the checkpoint after a pass when the interval has passed since the last write, and
     * the film holds whole passes.
     *
     * @return nothing, or why the checkpoint could not be written
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> due(std::chrono::steady_clock::time_point now);

    /**
     * Writes the checkpoint when the passes since it was last written are not in it, and the film
     * holds whole passes.
     *
     * @return nothing, or why the checkpoint could not be written
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> written();

    /**
     * The film, with each Cryptomatte layer's ranks and manifest and its deep samples. Its passes
     * are the whole passes it holds.
     **/
    film::Snapshot snapshot() const;

    /** Fills the profile and the trails, the trails' events by the render's labels. **/
    void finish(const std::vector<std::string> & labels) const;

    /** The whole passes the film holds: its samples over the samples of a pass. **/
    std::uint32_t passes() const;

    /** The samples the film holds of the version, and the samples it takes in all. **/
    std::uint32_t first() const {
        return first_;
    }
    std::uint32_t total() const;

    /** The samples of a whole pass: kSamplesPerPass, or every sample when there are fewer. **/
    std::uint32_t run() const;

    /** Whether the last build made a new film, in place of emptying the one before. **/
    bool madeFilm() const {
        return madeFilm_;
    }

    /** What the version's camera, image and window are. **/
    const kernel::camera::Camera & camera() const {
        return camera_;
    }
    const glm::uvec2 & image() const {
        return image_;
    }
    const Window & window() const {
        return window_;
    }
    std::uint32_t frame() const {
        return frame_;
    }

    /** The channels the film was made from, the guides among them. **/
    const std::vector<channel::Channel> & outputs() const {
        return outputs_;
    }

    /** The film the last pass left. **/
    const film::Film & film() const;

 private:
    /** The film's state for a checkpoint, with every pixel's coverage and deep list. **/
    film::State stateOf() const;

    device::Device & device_;
    boost::shared_ptr<device::Work> work_;
    boost::shared_ptr<log::Logger> logger_;
    Checkpoints checkpoints_;
    Profile * profile_ { nullptr };
    Trails * trails_ { nullptr };

    kernel::camera::Camera camera_{};
    glm::uvec2 image_ { 0U };
    Window window_{};
    std::uint32_t frame_ { 0 };
    std::optional<kernel::sample::ZSobol> sampler_{};
    kernel::integrate::Settings settings_{};
    float threshold_ { 0.0F };
    std::uint32_t least_ { 0 };
    std::vector<channel::Channel> outputs_{};

    // what reads the film is declared after it, so that it is destroyed first
    std::optional<film::Film> film_{};
    std::optional<FirstHits> firstHits_{};
    std::optional<LightPaths> lightPaths_{};
    std::optional<Kept> kept_{};
    std::optional<Records> records_{};
    std::optional<TrailSteps> trail_{};
    std::optional<Guiding> guiding_{};

    std::uint32_t first_ { 0 };
    std::uint32_t written_ { 0 };
    std::uint64_t print_ { 0 };
    double passing_ { 0.0 };
    std::chrono::steady_clock::time_point last_{};
    bool madeFilm_ { false };
};

};  // namespace v3d::moya::integrate::internal
