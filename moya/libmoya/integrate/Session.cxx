/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/integrate/Session.h>

#include <api/log/Logger.h>
#include <api/rib/Sampling.h>
#include <api/type/Failure.h>
#include <moya/libmoya/accel/Assembler.h>
#include <moya/libmoya/accel/Assembly.h>
#include <moya/libmoya/accel/Box.h>
#include <moya/libmoya/accel/Sweep.h>
#include <moya/libmoya/camera/Camera.h>
#include <moya/libmoya/colour/Config.h>
#include <moya/libmoya/colour/Transform.h>
#include <moya/libmoya/colour/RgbTables.h>
#include <moya/libmoya/denoise/Denoise.h>
#include <moya/libmoya/denoise/Denoiser.h>
#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/device/cpu/Module.h>
#include <moya/libmoya/device/cpu/ProfileParams.h>
#include <moya/libmoya/film/Channel.h>
#include <moya/libmoya/film/Film.h>
#include <moya/libmoya/film/Filter.h>
#include <moya/libmoya/film/Snapshot.h>
#include <moya/libmoya/film/State.h>
#include <moya/libmoya/geometry/Prototypes.h>
#include <moya/libmoya/geometry/Surfaces.h>
#include <moya/libmoya/integrate/Built.h>
#include <moya/libmoya/integrate/Picture.h>
#include <moya/libmoya/integrate/Pictures.h>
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
#include <moya/libmoya/integrate/internal/State.h>
#include <moya/libmoya/integrate/internal/Tallies.h>
#include <moya/libmoya/integrate/internal/TrailSteps.h>
#include <moya/libmoya/kernel/camera/Camera.h>
#include <moya/libmoya/kernel/film/Pixels.h>
#include <moya/libmoya/kernel/integrate/PathInputs.h>
#include <moya/libmoya/kernel/sample/ZSobol.h>
#include <moya/libmoya/light/Lights.h>
#include <moya/libmoya/light/Shading.h>
#include <moya/libmoya/material/Albedos.h>
#include <moya/libmoya/output/Checkpoint.h>
#include <moya/libmoya/output/Output.h>
#include <moya/libmoya/output/Outputs.h>
#include <moya/libmoya/output/Png.h>
#include <moya/libmoya/scene/Change.h>
#include <moya/libmoya/scene/Kinds.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/texture/Options.h>
#include <moya/libmoya/texture/Textures.h>
#include <moya/libmoya/view/Tracing.h>
#include <moya/libmoya/volume/Volumes.h>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <expected>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>

#include <glm/geometric.hpp>
#include <glm/common.hpp>
#include <glm/vec2.hpp>

namespace v3d::moya::integrate {

namespace {

/** What a session throws when it reads a structure it has not built. **/
constexpr const char * kUnbuilt = "a render session read a structure before it built one";

/** Makes the pixel filter the scene's options name, of the width they give. **/
void filterInto(std::optional<film::Filter> & out, device::CpuDevice & device, const scene::Scene & scene) {
    rib::Filter kind = rib::Filter::Gaussian;
    rib::filterNamed(scene::option(scene, "filter").stringArray().front(), &kind);
    const std::vector<float> & width = scene::option(scene, "filterWidth").floatArray();
    out.reset();
    out.emplace(device, kind, glm::vec2 { width[0], width[1] });
}

/** Whether any of a scene's outputs is a deep file. **/
bool deepened(const scene::Scene & scene) {
    const std::vector<output::Output> outputs = output::outputsOf(scene);
    return std::any_of(outputs.begin(), outputs.end(), [](const output::Output & each) { return each.format == output::Format::DeepExr; });
}

/**
 * The whole passes a film holds: its samples over the samples of a pass. A session that makes
 * pictures runs passes of fewer samples first. They count once they add up to a whole pass, so
 * the count is the one a checkpoint holds and a resume restores.
 **/
std::uint32_t wholeOf(const internal::State & state) {
    if (!state.sampler) {
        return 0U;
    }
    return state.first / std::min(kSamplesPerPass, state.sampler->samplesPerPixel());
}

/**
 * Restores a film and what it keeps from a checkpoint, and gives the passes it held, or why the
 * checkpoint cannot be resumed from.
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the path, then the fingerprint
std::expected<std::uint32_t, v3d::type::Failure> resumed(const std::string & path, const std::vector<film::Channel> & channels, std::uint64_t print,
    film::Film & picture, internal::Kept & kept) {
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

/**
 * A film's state for a checkpoint, with every pixel's coverage and deep list, and the passes of
 * kSamplesPerPass its samples make.
 **/
film::State stateOf(const film::Film & picture, const internal::Kept & kept, std::uint32_t passes) {
    film::State out = picture.state();
    out.passes = passes;
    kept.coverage.into(out);
    kept.deep.into(out);
    return out;
}

/** The radius of a sphere about the box that bounds the world over the shutter, or zero. **/
float reach(const accel::LinearBox & bounds) {
    accel::Box all = bounds.start;
    all.grow(bounds.end);
    return all.empty() ? 0.0F : 0.5F * glm::length(all.upper - all.lower);
}

/**
 * The integrator's parameters for a pass of a session's film: the session's scene, camera,
 * sampler and records, and the samples from first, count of them, in runs of run. It throws
 * std::logic_error for a session that has not built them.
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the first sample, its count, then the run
device::cpu::PathParams pathsOf(const internal::State & state, const kernel::film::Pixels & pixels, std::uint32_t first, std::uint32_t count, std::uint32_t run) {
    if (!state.filter || !state.sampler || !state.surfaces || !state.volumes || !state.lights || !state.firstHits || !state.trail || !state.lightPaths ||
        !state.records || !state.tracing || !state.textures) {
        throw std::logic_error(kUnbuilt);
    }
    return device::cpu::PathParams { kernel::integrate::PathInputs { .pixels = pixels,
                                         .filter = state.filter->view(),
                                         .camera = state.camera,
                                         .sampler = *state.sampler,
                                         .surfaces = state.surfaces->view(),
                                         .volumes = state.volumes->view(),
                                         .lights = state.lights->view(),
                                         .table = colour::acescgTable(),
                                         .albedos = material::ggxAlbedos(),
                                         .settings = state.settings,
                                         .first = first,
                                         .count = count,
                                         .run = run,
                                         .firstHits = state.firstHits->view(),
                                         .features = state.firstHits->features(),
                                         .trail = state.trail->view(),
                                         .expressions = state.lightPaths->view(),
                                         .covered = state.records->view() },
        state.tracing->hierarchy(), state.textures->view() };
}

};  // namespace

Session::Session(device::CpuDevice & device, scene::Scene & scene, const boost::shared_ptr<log::Logger> & logger, const colour::Config & config,
    const Checkpoints & checkpoints) :
    Session(device, scene, nullptr, logger, config, checkpoints, nullptr, nullptr) {
    edits_ = &scene;
}

Session::Session(device::CpuDevice & device, const scene::Scene & scene, const geometry::Prototypes * prototypes,
    const boost::shared_ptr<log::Logger> & logger, const colour::Config & config, const Checkpoints & checkpoints, Profile * profile, Trails * trails) :
    device_(device), scene_(scene), logger_(logger), config_(config), checkpoints_(checkpoints), profile_(profile), trails_(trails),
    state_(std::make_unique<internal::State>()) {
    if (prototypes != nullptr) {
        state_->given.emplace(*prototypes);
    } else {
        state_->assembler.emplace(device, logger);
    }
}

Session::~Session() {
    try {
        // a destructor cannot return or throw, so why the thread stopped is only reported
        if (const std::expected<void, v3d::type::Failure> stopped = stop(); !stopped && logger_) {
            logger_->get()->error("a render session ended on a failure: {}", stopped.error().describe());
        }
    } catch (const std::exception & error) {
        if (logger_) {
            logger_->get()->error("a render session ended on an error: {}", error.what());
        }
    }
}

std::uint64_t Session::version() const {
    return state_->version;
}

std::uint32_t Session::passes() const {
    return wholeOf(*state_);
}

bool Session::madeFilm() const {
    return state_->madeFilm;
}

const Built & Session::lastBuild() const {
    return state_->lastBuild;
}

void Session::edited() {
    state_->edited.store(true);
    const std::scoped_lock lock(state_->mutex);
    state_->told = true;
    state_->woken.notify_all();
}

const geometry::Prototypes & Session::prototypes() const {
    return state_->assembler ? state_->assembler->prototypes() : *state_->given;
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
    buildScene(&record, lap);
    if (const std::expected<void, v3d::type::Failure> film = buildFilm(); !film) {
        return film;
    }
    record.film = lap();
    if (!state_->lights || !state_->volumes) {
        throw std::logic_error(kUnbuilt);
    }
    if (state_->assembler) {
        record.geometries = state_->assembler->builtGeometries().size();
        record.groups = state_->assembler->builtGroups().size();
        record.compiled = state_->assembler->compiledMaterials().size();
    }
    record.madeLights = state_->lights->madeLights().size();
    record.tree = state_->lights->builtTree();
    record.laidOut = state_->volumes->laidOut();
    record.madeFilm = state_->madeFilm;
    state_->lastBuild = record;
    return {};
}

void Session::buildScene(Built * record, const std::function<double()> & lap) {
    if (state_->assembler) {
        state_->assembler->update(scene_);
    } else if (!state_->assembly) {
        state_->assembly.emplace(accel::assemble(device_, *state_->given));
    }
    const geometry::Prototypes & made = prototypes();
    const accel::Assembly & assembly = state_->assembler ? state_->assembler->assembly() : *state_->assembly;
    state_->tracing.reset();
    state_->tracing.emplace(device_, made, assembly);
    record->geometry = lap();
    // the surfaces are made from the prototypes alone, so a version whose edits touched only
    // cameras, and gathered no geometry, group or material anew, keeps them
    const std::vector<scene::Change> changed = state_->built ? scene_.changes(state_->version) : std::vector<scene::Change> {};
    const auto only = [&](const char * kind) {
        const std::optional<std::uint32_t> index = scene_.schema().find(kind);
        return state_->built && index && std::all_of(changed.begin(), changed.end(), [&](const scene::Change & each) { return each.handle.kind == *index; });
    };
    const bool gatheredNothing = !state_->assembler ||
        (state_->assembler->builtGeometries().empty() && state_->assembler->builtGroups().empty() && state_->assembler->compiledMaterials().empty());
    record->madeSurfaces = !state_->surfaces || !gatheredNothing || (state_->assembler && !only("camera"));
    if (record->madeSurfaces) {
        state_->surfaces.reset();
        state_->surfaces.emplace(device_, made, config_);
        for (const std::string & note : state_->surfaces->notes()) {
            if (logger_) {
                logger_->get()->warn("{}", note);
            }
        }
    }
    record->surfaces = lap();
    if (state_->volumes) {
        state_->volumes->update(device_, made);
    } else {
        state_->volumes.emplace(device_, made);
    }
    record->volumes = lap();
    const texture::Options options = texture::optionsOf(scene_);
    if (state_->textures && state_->textures->options() == options) {
        state_->textures->update(device_, made.images);
    } else {
        state_->textures.reset();
        state_->textures.emplace(device_, made.images, options, config_, logger_);
    }
    record->textures = lap();
    const light::Shading shading { .surfaces = state_->surfaces->view(), .textures = state_->textures->view(), .volumes = state_->volumes->view() };
    if (!state_->lights) {
        state_->lights.emplace(device_, config_, logger_);
    }
    state_->lights->update(scene_, made, shading, reach(assembly.bounds));
    record->lights = lap();
    // the pixel filter is made from the options alone
    const std::optional<std::uint32_t> optionsKind = scene_.schema().find("options");
    record->madeFilter = !state_->filter || !state_->built || !optionsKind ||
        std::any_of(changed.begin(), changed.end(), [&](const scene::Change & each) { return each.handle.kind == *optionsKind; });
    if (record->madeFilter) {
        filterInto(state_->filter, device_, scene_);
    }
    record->filter = lap();
}

std::expected<void, v3d::type::Failure> Session::buildFilm() {
    if (!state_->lights) {
        throw std::logic_error(kUnbuilt);
    }
    const geometry::Prototypes & made = prototypes();
    state_->camera = camera::fromScene(scene_);
    state_->image = glm::uvec2 { static_cast<std::uint32_t>(state_->camera.resolution.x), static_cast<std::uint32_t>(state_->camera.resolution.y) };
    state_->window = internal::windowOf(scene::option(scene_, "crop").floatArray(), state_->image, logger_);
    // the film holds the window's pixels alone
    const glm::uvec2 resolution = state_->window.size;
    state_->frame = internal::count(scene_, "frame");
    state_->sampler.emplace(std::max(internal::count(scene_, "samples"), 1U), state_->image, 0, state_->frame, state_->window.origin);
    state_->settings = settingsOf(scene_);
    state_->threshold = scene::option(scene_, "noiseThreshold").floatArray().front();
    state_->least = internal::count(scene_, "minSamples");
    const std::vector<film::Channel> channels = output::filmChannelsOf(scene_);

    // what reads the film goes before it does
    state_->firstHits.reset();
    state_->lightPaths.reset();
    state_->madeFilm = !state_->film || state_->film->resolution() != resolution || state_->film->channels() != channels;
    if (state_->madeFilm) {
        state_->film.reset();
        state_->film.emplace(device_, resolution, channels);
    } else {
        state_->film->clear();
    }
    state_->outputs = output::channelsOf(scene_);
    state_->firstHits.emplace(device_, state_->outputs, *state_->film, made.primvarNames, logger_);
    state_->lightPaths.emplace(device_, state_->outputs, *state_->film, state_->lights->labels(), logger_);
    state_->kept.reset();
    state_->kept.emplace(internal::Kept { .coverage = internal::Coverage(resolution, state_->outputs, scene_, made),
        .deep = internal::Deep(resolution, deepened(scene_), scene::option(scene_, "deepTolerance").floatArray().front(), scene_, made) });
    state_->records.reset();
    state_->records.emplace(device_, resolution, kSamplesPerPass, !state_->kept->coverage.none() || !state_->kept->deep.none());
    state_->tallies.reset();
    if (profile_ != nullptr && profile_->counted) {
        state_->tallies.emplace(device_, resolution);
    }
    state_->trail.reset();
    state_->trail.emplace(device_, resolution, trails_ != nullptr);

    state_->print = checkpoints_.path.empty() ? 0U : fingerprint(scene_, channels);
    std::uint32_t held = 0U;
    if (!state_->built && checkpoints_.resume) {
        const std::expected<std::uint32_t, v3d::type::Failure> restored = resumed(checkpoints_.path, channels, state_->print, *state_->film, *state_->kept);
        if (!restored) {
            return std::unexpected(restored.error());
        }
        held = *restored;
    }
    state_->written = held;
    state_->last = std::chrono::steady_clock::now();
    state_->first = static_cast<std::uint32_t>(std::min<std::uint64_t>(std::uint64_t { held } * kSamplesPerPass, state_->sampler->samplesPerPixel()));
    state_->ended = false;
    // the first coarse pass's blocks are the least power of two that makes the film coarse enough
    state_->block = 1U;
    const std::uint32_t longer = std::max(resolution.x, resolution.y);
    while (state_->pictures && state_->pictures->coarsest != 0U && (longer + state_->block - 1U) / state_->block > state_->pictures->coarsest) {
        state_->block *= 2U;
    }
    state_->fresh = true;
    state_->unseen = held != 0U;
    state_->settled = false;
    state_->version = scene_.version();
    state_->built = true;
    if (edits_ != nullptr) {
        edits_->forget(state_->version);
    }
    return {};
}

bool Session::stopping() {
    if (state_->edited.load() || state_->quitting.load()) {
        return true;
    }
    if (!checkpoints_.stop) {
        return false;
    }
    const std::scoped_lock lock(state_->asking);
    state_->asked = state_->asked || checkpoints_.stop(wholeOf(*state_));
    return state_->asked;
}

std::expected<bool, v3d::type::Failure> Session::advance() {
    if (const std::expected<void, v3d::type::Failure> refreshed = refresh(); !refreshed) {
        return std::unexpected(refreshed.error());
    }
    if (!state_->sampler || !state_->film || !state_->kept || !state_->records) {
        throw std::logic_error(kUnbuilt);
    }
    film::Film & film = *state_->film;
    internal::Kept & kept = *state_->kept;
    const internal::Records & records = *state_->records;
    if (state_->ended) {
        return false;
    }
    const std::uint32_t total = state_->sampler->samplesPerPixel();
    const std::uint32_t run = std::min(kSamplesPerPass, total);
    // a pass only adds samples that the noise check after the pass before it left sampling, and
    // the check runs once the film holds whole passes. A resumed render repeats the check the
    // render it continues made before this pass
    if (state_->first >= total || (checkpoints_.stop && checkpoints_.stop(wholeOf(*state_))) ||
        (state_->first != 0 && state_->first % run == 0 && state_->threshold > 0.0F && state_->first >= state_->least && film.converge(state_->threshold) == 0U)) {
        if (const std::expected<void, v3d::type::Failure> closed = close(); !closed) {
            return std::unexpected(closed.error());
        }
        return false;
    }

    // an edit, a stop of the thread and the checkpoints' stop are asked before each tile
    state_->asked = false;
    std::function<bool()> during;
    if (checkpoints_.stop || edits_ != nullptr) {
        during = [this] { return stopping(); };
    }
    if (state_->block > 1U) {
        const std::expected<bool, v3d::type::Failure> ran = coarse(during);
        if (!ran) {
            return std::unexpected(ran.error());
        }
        if (!*ran) {
            return dropped();
        }
        state_->block /= 2U;
        return true;
    }

    // a session that makes pictures doubles the samples the film holds with each pass, until it
    // holds a whole pass
    const std::uint32_t samples = std::min(state_->pictures && state_->first < run ? std::max(state_->first, 1U) : run, total - state_->first);
    const std::chrono::steady_clock::time_point began = std::chrono::steady_clock::now();
    const std::expected<bool, v3d::type::Failure> ran = sample(samples, run, during);
    if (!ran) {
        return std::unexpected(ran.error());
    }
    if (!*ran) {
        return dropped();
    }
    kept.add(records.taken(samples), samples);
    state_->first += samples;
    state_->unseen = true;
    const std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();
    state_->passing += std::chrono::duration<double>(now - began).count();
    if (const std::expected<void, v3d::type::Failure> wrote = due(now); !wrote) {
        return std::unexpected(wrote.error());
    }
    pictured(state_->fresh || state_->first >= total, state_->first >= total);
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

std::expected<void, v3d::type::Failure> Session::due(std::chrono::steady_clock::time_point now) {
    if (!state_->sampler || !state_->film || !state_->kept) {
        throw std::logic_error(kUnbuilt);
    }
    const std::uint32_t run = std::min(kSamplesPerPass, state_->sampler->samplesPerPixel());
    if (checkpoints_.path.empty() || state_->first % run != 0 || std::chrono::duration<double>(now - state_->last).count() < checkpoints_.interval) {
        return {};
    }
    if (const std::expected<void, v3d::type::Failure> wrote = output::writeCheckpoint(checkpoints_.path, stateOf(*state_->film, *state_->kept, wholeOf(*state_)), state_->print);
        !wrote) {
        return wrote;
    }
    state_->written = wholeOf(*state_);
    state_->last = now;
    return {};
}

std::expected<void, v3d::type::Failure> Session::close() {
    state_->ended = true;
    if (const std::expected<void, v3d::type::Failure> wrote = written(); !wrote) {
        return wrote;
    }
    // the version ends on a picture of every sample, denoised as a batch render is
    if (state_->first != 0U && (state_->unseen || (state_->denoiser && !state_->settled))) {
        pictured(true, true);
    }
    return {};
}

std::expected<bool, v3d::type::Failure> Session::sample(std::uint32_t samples, std::uint32_t run, const std::function<bool()> & during) {
    if (!state_->film) {
        throw std::logic_error(kUnbuilt);
    }
    const std::expected<device::cpu::Module, v3d::type::Failure> loaded = device_.module();
    if (!loaded) {
        return std::unexpected(loaded.error());
    }
    const device::cpu::Module & module = *loaded;
    const auto launch = [&](const kernel::film::Pixels & pixels) {
        const device::cpu::PathParams params = pathsOf(*state_, pixels, state_->first, samples, run);
        if (state_->tallies) {
            return device_.launch(state_->window.size.x, state_->window.size.y, device::cpu::ProfileParams { .paths = params, .tallies = state_->tallies->view() },
                module.profiled, during);
        }
        return device_.launch(state_->window.size.x, state_->window.size.y, params, module.paths, during);
    };
    // a session that cannot stop keeps no copy of the film to go back to
    if (!during) {
        state_->film->pass([&](const kernel::film::Pixels & pixels) { launch(pixels); });
        return true;
    }
    return state_->film->attempt(launch);
}

std::expected<bool, v3d::type::Failure> Session::coarse(const std::function<bool()> & during) {
    if (!state_->lights || !state_->sampler || !state_->display) {
        throw std::logic_error(kUnbuilt);
    }
    // the blocks the window covers, of a grid that starts at the image's top left
    const std::uint32_t block = state_->block;
    const glm::uvec2 low = state_->window.origin / block;
    const glm::uvec2 high = (state_->window.origin + state_->window.size + (block - 1U)) / block;
    const glm::uvec2 size = high - low;
    film::Film film(device_, size, {});
    const internal::FirstHits hits(device_, {}, film, prototypes().primvarNames, logger_);
    const internal::LightPaths paths(device_, {}, film, state_->lights->labels(), logger_);
    const internal::Records records(device_, size, 1, false);
    const internal::TrailSteps trail(device_, size, false);
    const std::expected<device::cpu::Module, v3d::type::Failure> loaded = device_.module();
    if (!loaded) {
        return std::unexpected(loaded.error());
    }
    const device::cpu::Module & module = *loaded;
    kernel::camera::Camera camera = state_->camera;
    camera.resolution /= static_cast<float>(block);
    const kernel::sample::ZSobol sampler(1, (state_->image + (block - 1U)) / block, 0, state_->frame, low);
    bool ran = true;
    film.pass([&](const kernel::film::Pixels & pixels) {
        device::cpu::PathParams params = pathsOf(*state_, pixels, 0, 1, 1);
        params.camera = camera;
        params.sampler = sampler;
        params.firstHits = hits.view();
        params.features = hits.features();
        params.trail = trail.view();
        params.expressions = paths.view();
        params.covered = records.view();
        ran = device_.launch(size.x, size.y, params, module.paths, during);
    });
    if (!ran) {
        return false;
    }

    // each pixel of the picture takes the colour of the block it is in
    const std::vector<std::uint8_t> blocks = output::displayed(film.snapshot(), *state_->display);
    Picture out { .version = state_->version,
        .samples = 1,
        .total = state_->sampler->samplesPerPixel(),
        .block = block,
        .resolution = state_->window.size,
        .image = state_->image,
        .origin = state_->window.origin };
    out.rgb.resize(static_cast<std::size_t>(state_->window.size.x) * state_->window.size.y * 3U);
    for (std::uint32_t y = 0; y < state_->window.size.y; ++y) {
        const std::size_t row = ((state_->window.origin.y + y) / block) - low.y;
        for (std::uint32_t x = 0; x < state_->window.size.x; ++x) {
            const std::size_t from = ((row * size.x) + ((state_->window.origin.x + x) / block) - low.x) * 3U;
            const std::size_t to = ((static_cast<std::size_t>(y) * state_->window.size.x) + x) * 3U;
            std::copy_n(blocks.begin() + static_cast<std::ptrdiff_t>(from), 3, out.rgb.begin() + static_cast<std::ptrdiff_t>(to));
        }
    }
    shown(out);
    return true;
}

void Session::pictured(bool forced, bool last) {
    if (!state_->pictures || (!forced && std::chrono::duration<double>(std::chrono::steady_clock::now() - state_->pictured).count() < state_->pictures->interval)) {
        return;
    }
    if (!state_->film || !state_->sampler || !state_->display) {
        throw std::logic_error(kUnbuilt);
    }
    const film::Snapshot snapshot = state_->film->snapshot();
    Picture out { .version = state_->version,
        .samples = state_->first,
        .total = state_->sampler->samplesPerPixel(),
        .block = 1,
        .resolution = state_->window.size,
        .image = state_->image,
        .origin = state_->window.origin,
        .rgb = output::displayed(snapshot, *state_->display) };
    if (state_->denoiser && (last || state_->first >= state_->pictures->denoiseFrom)) {
        const film::Snapshot denoised { .resolution = snapshot.resolution, .stride = 3, .values = state_->denoiser->beauty(snapshot, state_->outputs, !last) };
        out.denoised = output::displayed(denoised, *state_->display);
    }
    if (state_->pictures->guides) {
        const std::optional<std::uint32_t> albedo = output::guideOf(snapshot, state_->outputs, "albedo");
        const std::optional<std::uint32_t> normal = output::guideOf(snapshot, state_->outputs, "denoisingNormal");
        if (albedo && normal) {
            out.albedo = output::displayed(snapshot, *albedo, *state_->display);
            out.normal = output::directions(snapshot, *normal);
        }
    }
    state_->unseen = false;
    state_->settled = last;
    shown(out);
}

void Session::shown(const Picture & picture) {
    if (!state_->pictures) {
        throw std::logic_error(kUnbuilt);
    }
    state_->fresh = false;
    if (state_->pictures->shown) {
        state_->pictures->shown(picture);
    }
    state_->pictured = std::chrono::steady_clock::now();
}

std::expected<void, v3d::type::Failure> Session::show(const Pictures & pictures) {
    const std::string display = pictures.display.empty() ? config_.defaultDisplay() : pictures.display;
    const std::expected<colour::Transform, v3d::type::Failure> shown = config_.display(display, pictures.view.empty() ? config_.defaultView(display) : pictures.view);
    if (!shown) {
        return std::unexpected(shown.error());
    }
    state_->display.emplace(*shown);
    state_->pictures = pictures;
    state_->denoiser.reset();
    if (pictures.denoised) {
        state_->denoiser.emplace(logger_);
    }
    return {};
}

void Session::again() {
    if (!state_->pictures || state_->first == 0U) {
        return;
    }
    pictured(true, state_->ended);
}

void Session::resume() {
    state_->ended = false;
}

std::expected<void, v3d::type::Failure> Session::written() {
    if (!state_->sampler || !state_->film || !state_->kept) {
        throw std::logic_error(kUnbuilt);
    }
    const std::uint32_t run = std::min(kSamplesPerPass, state_->sampler->samplesPerPixel());
    if (!checkpoints_.path.empty() && state_->written != wholeOf(*state_) && state_->first % run == 0) {
        const film::State state = stateOf(*state_->film, *state_->kept, wholeOf(*state_));
        if (const std::expected<void, v3d::type::Failure> wrote = output::writeCheckpoint(checkpoints_.path, state, state_->print); !wrote) {
            return wrote;
        }
        state_->written = wholeOf(*state_);
    }
    return {};
}

void Session::finish() {
    if (!state_->kept || !state_->trail || !state_->lights || !state_->textures) {
        throw std::logic_error(kUnbuilt);
    }
    if (profile_ != nullptr) {
        profile_->seconds = state_->passing;
        profile_->coverage = state_->kept->coverageSeconds;
        profile_->deep = state_->kept->deepSeconds;
        if (state_->tallies) {
            state_->tallies->into(*profile_);
        }
    }
    if (trails_ != nullptr) {
        state_->trail->into(*trails_, state_->lights->labels());
    }
    state_->textures->report();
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
    finish();
    return picture();
}

film::Snapshot Session::picture() const {
    if (!state_->built || !state_->film || !state_->kept) {
        throw std::logic_error("a render session's picture before its first advance");
    }
    film::Snapshot out = state_->film->snapshot();
    state_->kept->coverage.into(out);
    state_->kept->deep.into(out);
    denoise::denoise(out, state_->outputs, output::denoisesBeauty(scene_), logger_);
    out.origin = state_->window.origin;
    out.image = state_->image;
    return out;
}

void Session::start() {
    const std::scoped_lock lock(state_->mutex);
    if (state_->running) {
        return;
    }
    state_->running = true;
    state_->quit = false;
    state_->idle = false;
    state_->failed = nullptr;
    state_->refused.reset();
    state_->thread = std::thread([this] {
        for (;;) {
            {
                const std::scoped_lock held(state_->mutex);
                if (state_->quit) {
                    return;
                }
                state_->told = false;
            }
            std::expected<bool, v3d::type::Failure> more = false;
            try {
                more = advance();
            } catch (...) {
                const std::scoped_lock held(state_->mutex);
                state_->failed = std::current_exception();
                state_->idle = true;
                state_->woken.notify_all();
                return;
            }
            if (!more) {
                const std::scoped_lock held(state_->mutex);
                state_->refused = more.error();
                state_->idle = true;
                state_->woken.notify_all();
                return;
            }
            if (!*more) {
                std::unique_lock held(state_->mutex);
                state_->idle = true;
                state_->woken.notify_all();
                state_->woken.wait(held, [this] { return state_->quit || state_->told; });
                state_->idle = false;
            }
        }
    });
}

std::expected<void, v3d::type::Failure> Session::wait() {
    std::unique_lock lock(state_->mutex);
    state_->woken.wait(lock, [this] { return !state_->running || state_->failed || state_->refused || (state_->idle && !state_->told); });
    if (state_->failed) {
        std::rethrow_exception(state_->failed);
    }
    if (state_->refused) {
        return std::unexpected(*state_->refused);
    }
    return {};
}

std::expected<void, v3d::type::Failure> Session::stop() {
    {
        const std::scoped_lock lock(state_->mutex);
        if (!state_->running) {
            return {};
        }
        state_->quit = true;
        state_->woken.notify_all();
    }
    state_->quitting.store(true);
    state_->thread.join();
    state_->quitting.store(false);
    std::exception_ptr failed;
    std::optional<v3d::type::Failure> refused;
    {
        const std::scoped_lock lock(state_->mutex);
        state_->running = false;
        state_->quit = false;
        state_->idle = false;
        failed = state_->failed;
        state_->failed = nullptr;
        refused.swap(state_->refused);
        state_->woken.notify_all();
    }
    if (failed) {
        std::rethrow_exception(failed);
    }
    if (refused) {
        return std::unexpected(*refused);
    }
    return {};
}

};  // namespace v3d::moya::integrate
