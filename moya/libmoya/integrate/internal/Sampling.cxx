/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/integrate/internal/Sampling.h>

#include <api/type/Failure.h>
#include <moya/libmoya/channel/Channels.h>
#include <moya/libmoya/camera/Camera.h>
#include <moya/libmoya/colour/RgbTables.h>
#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/device/cpu/Module.h>
#include <moya/libmoya/device/cpu/ProfileParams.h>
#include <moya/libmoya/film/Channel.h>
#include <moya/libmoya/film/Film.h>
#include <moya/libmoya/film/Snapshot.h>
#include <moya/libmoya/film/State.h>
#include <moya/libmoya/geometry/Prototypes.h>
#include <moya/libmoya/integrate/Profile.h>
#include <moya/libmoya/integrate/Render.h>
#include <moya/libmoya/integrate/Trails.h>
#include <moya/libmoya/integrate/internal/Coverage.h>
#include <moya/libmoya/integrate/internal/Crop.h>
#include <moya/libmoya/integrate/internal/Deep.h>
#include <moya/libmoya/integrate/internal/FirstHits.h>
#include <moya/libmoya/integrate/internal/Kept.h>
#include <moya/libmoya/integrate/internal/LightPaths.h>
#include <moya/libmoya/integrate/internal/Options.h>
#include <moya/libmoya/integrate/internal/Records.h>
#include <moya/libmoya/integrate/internal/structures/Builder.h>
#include <moya/libmoya/integrate/internal/Tallies.h>
#include <moya/libmoya/integrate/internal/TrailSteps.h>
#include <moya/libmoya/kernel/film/Pixels.h>
#include <moya/libmoya/kernel/integrate/PathInputs.h>
#include <moya/libmoya/material/Albedos.h>
#include <moya/libmoya/output/Checkpoint.h>
#include <moya/libmoya/output/Output.h>
#include <moya/libmoya/output/Outputs.h>
#include <moya/libmoya/scene/Kinds.h>
#include <moya/libmoya/scene/Scene.h>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <expected>
#include <functional>
#include <stdexcept>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>

#include <glm/vec2.hpp>

namespace v3d::moya::integrate::internal {

namespace {

/** What a render throws when it reads a film it has not made. **/
constexpr const char * kUnmade = "a render session read its film before it made one";

/** Whether any of a scene's outputs is a deep file. **/
bool deepened(const scene::Scene & scene) {
    const std::vector<output::Output> outputs = output::outputsOf(scene);
    return std::any_of(outputs.begin(), outputs.end(), [](const output::Output & each) { return each.format == output::Format::DeepExr; });
}

/**
 * Restores a film and what it keeps from a checkpoint, and gives the passes it held, or why the
 * checkpoint cannot be resumed from.
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the path, then the fingerprint
std::expected<std::uint32_t, v3d::type::Failure> resumed(const std::string & path, const std::vector<film::Channel> & channels, std::uint64_t print,
    film::Film & picture, Kept & kept) {
    const std::expected<film::State, v3d::type::Failure> read = output::readCheckpoint(path, channels, print);
    if (!read) {
        return std::unexpected(read.error());
    }
    const film::State & state = *read;
    for (const std::expected<void, v3d::type::Failure> & restored : { kept.coverage.restore(state), kept.deep.restore(state) }) {
        if (!restored) {
            return v3d::type::fail("cannot resume from " + path + ": " + restored.error().reason);
        }
    }
    picture.restore(state);
    return state.passes;
}

};  // namespace

Sampling::Sampling(device::CpuDevice & device, const boost::shared_ptr<log::Logger> & logger, const Checkpoints & checkpoints, Profile * profile,
    Trails * trails) :
    device_(device), logger_(logger), checkpoints_(checkpoints), profile_(profile), trails_(trails) {
}

std::expected<std::uint32_t, v3d::type::Failure> Sampling::build(const scene::Scene & scene, const structures::Builder & structures, bool resuming) {
    const geometry::Prototypes & made = structures.prototypes();
    camera_ = camera::fromScene(scene);
    image_ = glm::uvec2 { static_cast<std::uint32_t>(camera_.resolution.x), static_cast<std::uint32_t>(camera_.resolution.y) };
    window_ = windowOf(scene::option(scene, "crop").floatArray(), image_, logger_);
    // the film holds the window's pixels alone
    const glm::uvec2 resolution = window_.size;
    frame_ = count(scene, "frame");
    sampler_.emplace(std::max(count(scene, "samples"), 1U), image_, 0, frame_, window_.origin);
    settings_ = settingsOf(scene);
    threshold_ = scene::option(scene, "noiseThreshold").floatArray().front();
    least_ = count(scene, "minSamples");
    const std::vector<film::Channel> channels = channel::filmChannelsOf(scene);

    // what reads the film goes before it does
    firstHits_.reset();
    lightPaths_.reset();
    madeFilm_ = !film_ || film_->resolution() != resolution || film_->channels() != channels;
    if (madeFilm_) {
        film_.reset();
        film_.emplace(device_, resolution, channels);
    } else {
        film_->clear();
    }
    outputs_ = channel::channelsOf(scene);
    firstHits_.emplace(device_, outputs_, *film_, made.primvarNames, logger_);
    lightPaths_.emplace(device_, outputs_, *film_, structures.lights().labels(), logger_);
    kept_.reset();
    kept_.emplace(Kept { .coverage = Coverage(resolution, outputs_, scene, made),
        .deep = Deep(resolution, deepened(scene), scene::option(scene, "deepTolerance").floatArray().front(), scene, made) });
    records_.reset();
    records_.emplace(device_, resolution, kSamplesPerPass, !kept_->coverage.none() || !kept_->deep.none());
    tallies_.reset();
    if (profile_ != nullptr && profile_->counted) {
        tallies_.emplace(device_, resolution);
    }
    trail_.reset();
    trail_.emplace(device_, resolution, trails_ != nullptr);

    print_ = checkpoints_.path.empty() ? 0U : fingerprint(scene, channels);
    std::uint32_t held = 0U;
    if (resuming && checkpoints_.resume) {
        const std::expected<std::uint32_t, v3d::type::Failure> restored = resumed(checkpoints_.path, channels, print_, *film_, *kept_);
        if (!restored) {
            return std::unexpected(restored.error());
        }
        held = *restored;
    }
    written_ = held;
    last_ = std::chrono::steady_clock::now();
    first_ = static_cast<std::uint32_t>(std::min<std::uint64_t>(std::uint64_t { held } * kSamplesPerPass, sampler_->samplesPerPixel()));
    return held;
}

device::cpu::PathParams Sampling::paths(const structures::Builder & structures, const kernel::film::Pixels & pixels, std::uint32_t first, std::uint32_t count,
    std::uint32_t run) const {
    if (!sampler_ || !firstHits_ || !trail_ || !lightPaths_ || !records_) {
        throw std::logic_error(kUnmade);
    }
    return device::cpu::PathParams { kernel::integrate::PathInputs { .pixels = pixels,
                                         .filter = structures.filter().view(),
                                         .camera = camera_,
                                         .sampler = *sampler_,
                                         .surfaces = structures.surfaces().view(),
                                         .volumes = structures.volumes().view(),
                                         .lights = structures.lights().view(),
                                         .table = colour::acescgTable(),
                                         .albedos = material::ggxAlbedos(),
                                         .settings = settings_,
                                         .first = first,
                                         .count = count,
                                         .run = run,
                                         .firstHits = firstHits_->view(),
                                         .features = firstHits_->features(),
                                         .trail = trail_->view(),
                                         .expressions = lightPaths_->view(),
                                         .covered = records_->view() },
        structures.tracing().hierarchy(), structures.textures().view() };
}

std::expected<bool, v3d::type::Failure> Sampling::sample(const structures::Builder & structures, std::uint32_t samples, std::uint32_t run,
    const std::function<bool()> & during) {
    if (!film_ || !kept_ || !records_) {
        throw std::logic_error(kUnmade);
    }
    const std::expected<device::cpu::Module, v3d::type::Failure> loaded = device_.module();
    if (!loaded) {
        return std::unexpected(loaded.error());
    }
    const device::cpu::Module & module = *loaded;
    const auto launch = [&](const kernel::film::Pixels & pixels) {
        const device::cpu::PathParams params = paths(structures, pixels, first_, samples, run);
        if (tallies_) {
            return device_.launch(window_.size.x, window_.size.y, device::cpu::ProfileParams { .paths = params, .tallies = tallies_->view() },
                module.profiled, during);
        }
        return device_.launch(window_.size.x, window_.size.y, params, module.paths, during);
    };
    const std::chrono::steady_clock::time_point began = std::chrono::steady_clock::now();
    // a pass that cannot stop keeps no copy of the film to go back to
    if (!during) {
        film_->pass([&](const kernel::film::Pixels & pixels) { launch(pixels); });
    } else if (!film_->attempt(launch)) {
        return false;
    }
    kept_->add(records_->taken(samples), samples);
    first_ += samples;
    passing_ += std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count();
    return true;
}

bool Sampling::full() const {
    return first_ >= total();
}

bool Sampling::converged() {
    return first_ != 0 && first_ % run() == 0 && threshold_ > 0.0F && first_ >= least_ && film_ && film_->converge(threshold_) == 0U;
}

std::expected<void, v3d::type::Failure> Sampling::due(std::chrono::steady_clock::time_point now) {
    if (checkpoints_.path.empty() || first_ % run() != 0 || std::chrono::duration<double>(now - last_).count() < checkpoints_.interval) {
        return {};
    }
    if (const std::expected<void, v3d::type::Failure> wrote = output::writeCheckpoint(checkpoints_.path, stateOf(), print_); !wrote) {
        return wrote;
    }
    written_ = passes();
    last_ = now;
    return {};
}

std::expected<void, v3d::type::Failure> Sampling::written() {
    if (!checkpoints_.path.empty() && written_ != passes() && first_ % run() == 0) {
        if (const std::expected<void, v3d::type::Failure> wrote = output::writeCheckpoint(checkpoints_.path, stateOf(), print_); !wrote) {
            return wrote;
        }
        written_ = passes();
    }
    return {};
}

film::State Sampling::stateOf() const {
    if (!film_ || !kept_) {
        throw std::logic_error(kUnmade);
    }
    film::State out = film_->state();
    out.passes = passes();
    kept_->coverage.into(out);
    kept_->deep.into(out);
    return out;
}

film::Snapshot Sampling::snapshot() const {
    if (!film_ || !kept_) {
        throw std::logic_error(kUnmade);
    }
    film::Snapshot out = film_->snapshot();
    kept_->coverage.into(out);
    kept_->deep.into(out);
    out.origin = window_.origin;
    out.image = image_;
    return out;
}

void Sampling::finish(const std::vector<std::string> & labels) const {
    if (!kept_ || !trail_) {
        throw std::logic_error(kUnmade);
    }
    if (profile_ != nullptr) {
        profile_->seconds = passing_;
        profile_->coverage = kept_->coverageSeconds;
        profile_->deep = kept_->deepSeconds;
        if (tallies_) {
            tallies_->into(*profile_);
        }
    }
    if (trails_ != nullptr) {
        trail_->into(*trails_, labels);
    }
}

std::uint32_t Sampling::passes() const {
    return sampler_ ? first_ / run() : 0U;
}

std::uint32_t Sampling::total() const {
    return sampler_ ? sampler_->samplesPerPixel() : 0U;
}

std::uint32_t Sampling::run() const {
    return std::min(kSamplesPerPass, std::max(total(), 1U));
}

const film::Film & Sampling::film() const {
    if (!film_) {
        throw std::logic_error(kUnmade);
    }
    return *film_;
}

};  // namespace v3d::moya::integrate::internal
