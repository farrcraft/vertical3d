/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/integrate/Session.h>

#include <api/type/Failure.h>
#include <moya/libmoya/channel/Channels.h>
#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/device/Device.h>
#include <moya/libmoya/film/Snapshot.h>
#include <moya/libmoya/geometry/Prototypes.h>
#include <moya/libmoya/integrate/Built.h>
#include <moya/libmoya/integrate/Pictures.h>
#include <moya/libmoya/integrate/Profile.h>
#include <moya/libmoya/integrate/Render.h>
#include <moya/libmoya/integrate/Trails.h>
#include <moya/libmoya/integrate/internal/structures/Gathered.h>
#include <moya/libmoya/integrate/internal/structures/Given.h>
#include <moya/libmoya/integrate/internal/Picturing.h>
#include <moya/libmoya/integrate/internal/structures/Source.h>
#include <moya/libmoya/integrate/internal/Sampling.h>
#include <moya/libmoya/integrate/internal/State.h>
#include <moya/libmoya/integrate/internal/structures/Builder.h>
#include <moya/libmoya/scene/Scene.h>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <expected>
#include <functional>
#include <memory>
#include <mutex>
#include <stdexcept>

#include <boost/shared_ptr.hpp>

namespace v3d::moya::integrate {

namespace {

/** The prototypes given, or, when there are none, those an assembler gathers at each version. **/
std::unique_ptr<internal::structures::Source> sourceOf(device::CpuDevice & host, const geometry::Prototypes * prototypes, const v3d::colour::Config & config,
    const boost::shared_ptr<log::Logger> & logger) {
    if (prototypes != nullptr) {
        return std::make_unique<internal::structures::Given>(host, *prototypes);
    }
    return std::make_unique<internal::structures::Gathered>(host, config, logger);
}

};  // namespace

Session::Session(device::Device & device, scene::Scene & scene, const boost::shared_ptr<log::Logger> & logger, const v3d::colour::Config & config,
    const Checkpoints & checkpoints) :
    Session(device, scene, nullptr, logger, config, checkpoints, nullptr, nullptr) {
    edits_ = &scene;
    device.building(device::Device::Building::Updating);
}

Session::Session(device::Device & device, const scene::Scene & scene, const geometry::Prototypes * prototypes,
    const boost::shared_ptr<log::Logger> & logger, const v3d::colour::Config & config, const Checkpoints & checkpoints, Profile * profile, Trails * trails) :
    scene_(scene), logger_(logger), checkpoints_(checkpoints),
    state_(std::make_unique<internal::State>(device, config, logger, checkpoints, profile, trails, sourceOf(device.host(), prototypes, config, logger))) {
    device.building(device::Device::Building::Tracing);
}

Session::~Session() = default;

std::uint64_t Session::version() const {
    return state_->version;
}

std::uint32_t Session::passes() const {
    return state_->sampling.passes();
}

bool Session::madeFilm() const {
    return state_->sampling.madeFilm();
}

const Built & Session::lastBuild() const {
    return state_->lastBuild;
}

void Session::edited() {
    state_->edited.store(true);
}

std::expected<void, v3d::type::Failure> Session::refresh() {
    if (edits_ != nullptr) {
        // an edit said after this is applied by the next refresh, and drops the next pass
        state_->edited.store(false);
        edits_->apply();
    }
    if (!state_->built || scene_.version() != state_->version) {
        return build();
    }
    return {};
}

std::expected<void, v3d::type::Failure> Session::build() {
    Built record;
    auto mark = std::chrono::steady_clock::now();
    // the seconds since the last lap, or since the build began
    const auto lap = [&mark] {
        const auto now = std::chrono::steady_clock::now();
        const double out = std::chrono::duration<double>(now - mark).count();
        mark = now;
        return out;
    };
    state_->builder.build(scene_, state_->built, state_->version, record, lap);
    // only the first build resumes from the checkpoint
    const std::expected<std::uint32_t, v3d::type::Failure> held = state_->sampling.build(scene_, state_->builder, !state_->built);
    if (!held) {
        return std::unexpected(held.error());
    }
    record.film = lap();
    state_->builder.counted(record);
    record.madeFilm = state_->sampling.madeFilm();
    state_->lastBuild = record;
    state_->ended = false;
    state_->picturing.began(state_->sampling.window().size, *held != 0U);
    state_->version = scene_.version();
    state_->built = true;
    if (edits_ != nullptr) {
        edits_->forget(state_->version);
    }
    return {};
}

bool Session::stopping() {
    if (state_->edited.load()) {
        return true;
    }
    if (!checkpoints_.stop) {
        return false;
    }
    const std::scoped_lock lock(state_->asking);
    state_->asked = state_->asked || checkpoints_.stop(state_->sampling.passes());
    return state_->asked;
}

std::expected<bool, v3d::type::Failure> Session::advance() {
    if (const std::expected<void, v3d::type::Failure> refreshed = refresh(); !refreshed) {
        return std::unexpected(refreshed.error());
    }
    if (state_->ended) {
        return false;
    }
    internal::Sampling & sampling = state_->sampling;
    internal::Picturing & picturing = state_->picturing;
    // a pass only adds samples that the noise check after the pass before it left sampling, and
    // the check runs once the film holds whole passes. A resumed render repeats the check the
    // render it continues made before this pass
    if (sampling.full() || (checkpoints_.stop && checkpoints_.stop(sampling.passes())) || sampling.converged()) {
        if (const std::expected<void, v3d::type::Failure> closed = close(); !closed) {
            return std::unexpected(closed.error());
        }
        return false;
    }

    // an edit and the checkpoints' stop are asked before each tile
    state_->asked = false;
    std::function<bool()> during;
    if (checkpoints_.stop || edits_ != nullptr) {
        during = [this] { return stopping(); };
    }
    if (picturing.coarse()) {
        const std::expected<bool, v3d::type::Failure> ran = picturing.coarsen(state_->builder, sampling, state_->version, during);
        if (!ran) {
            return std::unexpected(ran.error());
        }
        return *ran ? std::expected<bool, v3d::type::Failure>(true) : dropped();
    }

    // a session that makes pictures doubles the samples the film holds with each pass, until it
    // holds a whole pass. A pass ends at the guiding field's next update
    const std::uint32_t run = sampling.run();
    const std::uint32_t first = sampling.first();
    const std::uint32_t samples = sampling.before(std::min(picturing.showing() && first < run ? std::max(first, 1U) : run, sampling.total() - first));
    const std::expected<bool, v3d::type::Failure> ran = sampling.sample(state_->builder, samples, run, during);
    if (!ran) {
        return std::unexpected(ran.error());
    }
    if (!*ran) {
        return dropped();
    }
    picturing.sampled();
    if (const std::expected<void, v3d::type::Failure> wrote = sampling.due(std::chrono::steady_clock::now()); !wrote) {
        return std::unexpected(wrote.error());
    }
    picturing.picture(sampling, state_->version, picturing.fresh() || sampling.full(), sampling.full());
    return true;
}

std::expected<bool, v3d::type::Failure> Session::dropped() {
    if (state_->asked) {
        if (const std::expected<void, v3d::type::Failure> closed = close(); !closed) {
            return std::unexpected(closed.error());
        }
    }
    return !state_->asked;
}

std::expected<void, v3d::type::Failure> Session::close() {
    state_->ended = true;
    if (const std::expected<void, v3d::type::Failure> wrote = state_->sampling.written(); !wrote) {
        return wrote;
    }
    // the version ends on a picture of every sample, denoised as a batch render is
    if (state_->sampling.first() != 0U && state_->picturing.owing()) {
        state_->picturing.picture(state_->sampling, state_->version, true, true);
    }
    return {};
}

std::expected<void, v3d::type::Failure> Session::show(const Pictures & pictures) {
    return state_->picturing.show(pictures);
}

void Session::again() {
    if (!state_->picturing.showing() || state_->sampling.first() == 0U) {
        return;
    }
    state_->picturing.picture(state_->sampling, state_->version, true, state_->ended);
}

void Session::resume() {
    state_->ended = false;
}

Rendered Session::rendered() {
    for (;;) {
        const std::expected<bool, v3d::type::Failure> ran = advance();
        if (!ran) {
            return std::unexpected(ran.error());
        }
        if (!*ran) {
            break;
        }
    }
    state_->sampling.finish(state_->builder.labels());
    state_->builder.textures().report();
    return picture();
}

film::Snapshot Session::picture() const {
    if (!state_->built) {
        throw std::logic_error("a render session's picture before its first advance");
    }
    film::Snapshot out = state_->sampling.snapshot();
    state_->picturing.denoiser().into(out, state_->sampling.film(), state_->sampling.outputs(), channel::denoisesBeauty(scene_));
    return out;
}

};  // namespace v3d::moya::integrate
