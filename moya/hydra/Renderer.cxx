/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Renderer.h"

#include <api/colour/Transform.h>
#include <api/log/Logger.h>
#include <api/type/Failure.h>
#include <moya/libmoya/device/Choosing.h>
#include <moya/libmoya/device/Device.h>
#include <moya/libmoya/device/Devices.h>
#include <moya/libmoya/film/Snapshot.h>
#include <moya/libmoya/integrate/Picture.h>
#include <moya/libmoya/integrate/Pictures.h>
#include <moya/libmoya/integrate/Render.h>
#include <moya/libmoya/integrate/Session.h>
#include <moya/libmoya/output/Output.h>
#include <moya/libmoya/output/Outputs.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Kinds.h>
#include <moya/libmoya/scene/Schema.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/view/Hits.h>

#include <algorithm>
#include <cstdint>
#include <exception>
#include <expected>
#include <limits>
#include <mutex>
#include <optional>
#include <stop_token>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "RenderBuffer.h"

#include <boost/filesystem.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::moya::hydra {

namespace {

/** The least seconds between two pictures of an interactive render, which may be denoised. **/
constexpr double kPreviewInterval = 1.0;

};  // namespace

Renderer::Renderer(scene::Scene & scene, const boost::shared_ptr<v3d::log::Logger> & logger) : scene_(scene), logger_(logger) {
}

Renderer::~Renderer() {
    stopping_.store(true);
    worker_ = std::jthread();
}

void Renderer::run() {
    if (!worker_.joinable()) {
        worker_ = std::jthread([this](const std::stop_token & token) { loop(token); });
    }
}

void Renderer::edited() {
    const std::scoped_lock lock(mutex_);
    edits_++;
    // a render that failed has no thread to take the edit, and stays converged
    if (!failure_.empty()) {
        return;
    }
    converged_ = false;
    done_ = 0.0;
    converge(false);
    if (session_ != nullptr) {
        session_->edited();
    }
    woken_.notify_all();
}

void Renderer::bind(const std::vector<Binding> & bindings) {
    const std::scoped_lock lock(mutex_);
    buffers_ = bindings;
    converge(converged_);
    rebound_ = true;
    woken_.notify_all();
}

void Renderer::unbind(const RenderBuffer * buffer) {
    const std::scoped_lock lock(writing_, mutex_);
    std::erase_if(buffers_, [buffer](const Binding & binding) { return binding.buffer == buffer; });
}

void Renderer::interactive(bool on) {
    const std::scoped_lock lock(mutex_);
    if (interactive_ != on) {
        interactive_ = on;
        reshow_ = true;
        woken_.notify_all();
    }
}

void Renderer::make(const Making & making) {
    const std::scoped_lock lock(mutex_);
    if (making_ == making) {
        return;
    }
    making_ = making;
    remake_ = true;
    // the next session renders from nothing, so the render has not converged, unless it failed and
    // has no thread to make one
    if (failure_.empty()) {
        converged_ = false;
        done_ = 0.0;
        converge(false);
    }
    // a pass in progress is dropped, as an edit drops it
    if (session_ != nullptr) {
        session_->edited();
    }
    woken_.notify_all();
}

std::expected<void, v3d::type::Failure> Renderer::hits(const std::string & file) {
    if (running()) {
        return v3d::type::fail("the hit view is traced only before the render starts");
    }
    Making making;
    {
        const std::scoped_lock lock(mutex_);
        making = making_;
    }
    // before the render's thread starts, the delegate's caller owns the scene
    scene_.apply();
    device::Device & device = chosen(making, kindOf());
    const std::expected<film::Snapshot, v3d::type::Failure> traced = view::hits(device, scene_, logger_);
    if (!traced) {
        return std::unexpected(traced.error());
    }
    return view::writeHits(file, *traced);
}

Renderer::Stats Renderer::stats() const {
    const std::scoped_lock lock(mutex_);
    return stats_;
}

void Renderer::deliver(const std::string & file, const std::string & fallback) {
    const std::scoped_lock lock(mutex_);
    // a render that failed has no thread to write the outputs, and stays converged
    if (!failure_.empty()) {
        return;
    }
    delivery_ = std::make_pair(file, fallback);
    unwritten_.clear();
    converged_ = false;
    converge(false);
    woken_.notify_all();
}

std::string Renderer::unwritten() const {
    const std::scoped_lock lock(mutex_);
    return unwritten_;
}

bool Renderer::running() const {
    return worker_.joinable();
}

bool Renderer::converged() const {
    const std::scoped_lock lock(mutex_);
    return converged_;
}

double Renderer::done() const {
    const std::scoped_lock lock(mutex_);
    return done_;
}

std::string Renderer::failure() const {
    const std::scoped_lock lock(mutex_);
    return failure_;
}

bool Renderer::pause() {
    const std::scoped_lock lock(mutex_);
    paused_ = true;
    stopping_.store(true);
    return true;
}

bool Renderer::resume() {
    const std::scoped_lock lock(mutex_);
    if (!paused_) {
        return false;
    }
    paused_ = false;
    if (!stopped_) {
        stopping_.store(false);
        resumed_ = true;
        woken_.notify_all();
    }
    return true;
}

bool Renderer::paused() const {
    const std::scoped_lock lock(mutex_);
    return paused_;
}

bool Renderer::stop(bool blocking) {
    std::unique_lock lock(mutex_);
    stopped_ = true;
    stopping_.store(true);
    if (blocking && worker_.joinable()) {
        woken_.wait(lock, [this] { return idle_ || !failure_.empty(); });
    }
    return true;
}

bool Renderer::stopped() const {
    const std::scoped_lock lock(mutex_);
    return stopped_;
}

void Renderer::restart() {
    const std::scoped_lock lock(mutex_);
    stopped_ = false;
    if (!paused_) {
        stopping_.store(false);
    }
}

void Renderer::converge(bool converged) {
    for (const Binding & binding : buffers_) {
        binding.buffer->converge(converged);
    }
}

void Renderer::failed(const std::string & reason) {
    // the render's thread has no caller to throw to, so a failure ends the render and is logged
    logger_->get()->error("the render failed - {}", reason);
    const std::scoped_lock lock(mutex_);
    failure_ = reason;
    converged_ = true;
    converge(true);
    woken_.notify_all();
}

void Renderer::loop(const std::stop_token & token) {
    try {
        const std::string display = colours_.defaultDisplay();
        const std::expected<v3d::colour::Transform, v3d::type::Failure> shown = colours_.display(display, colours_.defaultView(display));
        if (!shown) {
            failed(shown.error().describe());
            return;
        }
        bool first = true;
        bool again = true;
        while (again && !token.stop_requested()) {
            const std::expected<bool, v3d::type::Failure> ran = session(first, *shown, token);
            if (!ran) {
                failed(ran.error().describe());
                return;
            }
            first = false;
            again = *ran;
        }
    } catch (const std::exception & error) {
        failed(error.what());
    }
}

std::expected<bool, v3d::type::Failure> Renderer::session(bool first, const v3d::colour::Transform & display, const std::stop_token & token) {
    Making making;
    {
        const std::scoped_lock lock(mutex_);
        making = making_;
        remake_ = false;
    }
    // the render's thread owns the scene, so it applies what was committed before it reads the
    // device the options name
    scene_.apply();
    linear_.reset();
    if (!making.space.empty()) {
        std::expected<v3d::colour::Transform, v3d::type::Failure> converted = colours_.outputIn(making.space);
        if (converted) {
            linear_ = std::move(*converted);
        } else {
            logger_->get()->warn("could not convert the beauty buffer, leaving it in ACEScg - {}", converted.error().describe());
        }
    }
    const device::Kind kind = kindOf();
    device::Device & device = chosen(making, kind);
    const integrate::Checkpoints checkpoints { .path = making.checkpoint, .interval = making.interval, .resume = making.resume && first,
        .stop = [this](std::uint32_t) { return stopping_.load(); } };
    integrate::Session session(device, scene_, logger_, colours_, checkpoints);
    {
        const std::scoped_lock lock(mutex_);
        session_ = &session;
    }
    std::expected<bool, v3d::type::Failure> ran;
    try {
        ran = passes(session, kind, display, token);
    } catch (const std::exception & error) {
        ran = std::unexpected(v3d::type::Failure { .reason = error.what() });
    }
    const std::scoped_lock lock(mutex_);
    session_ = nullptr;
    return ran;
}

device::Device & Renderer::chosen(const Making & making, device::Kind kind) {
    if (!devices_ || making.gpu != choosing_) {
        // the GPU a host names takes the place of the machine's choice
        device::Choosing choosing = device::Choosing::machine();
        if (!making.gpu.empty()) {
            choosing.gpu = making.gpu;
        }
        devices_.reset();
        devices_.emplace(std::move(choosing));
        choosing_ = making.gpu;
    }
    device::Device & device = devices_->chosen(kind);
    std::string unopened;
    if (const std::optional<v3d::type::Failure> why = devices_->unopened(); kind == device::Kind::Gpu && why) {
        unopened = why->describe();
    }
    const std::scoped_lock lock(mutex_);
    if (!unopened.empty() && stats_.unopened != unopened) {
        logger_->get()->warn("no GPU could be opened, so the CPU renders - {}", unopened);
    }
    if (stats_.device != device.name()) {
        logger_->get()->info("rendering on {}", device.name());
    }
    stats_.device = device.name();
    stats_.unopened = unopened;
    stats_.built.reset();
    return device;
}

device::Kind Renderer::kindOf() const {
    return device::kindNamed(scene::option(scene_, "device").stringArray().front()).value_or(device::Kind::Cpu);
}

std::expected<bool, v3d::type::Failure> Renderer::passes(integrate::Session & session, device::Kind kind, const v3d::colour::Transform & display,
    const std::stop_token & token) {
    // whether the session makes coarse pictures, which it does not until it is first asked to
    bool showing = false;
    while (!token.stop_requested()) {
        std::uint64_t seen = 0;
        bool resumed = false;
        bool interactive = false;
        bool reshow = false;
        {
            const std::scoped_lock lock(mutex_);
            if (remake_) {
                return true;
            }
            seen = edits_;
            resumed = std::exchange(resumed_, false);
            reshow = std::exchange(reshow_, false);
            interactive = interactive_;
            rebound_ = false;
        }
        // a version that names another device is rendered by a session on that device
        scene_.apply();
        if (kindOf() != kind) {
            return true;
        }
        // a session cannot stop making pictures once it makes them, so one that is no longer
        // interactive makes no coarse ones
        if (interactive ? !showing || reshow : showing && reshow) {
            if (const std::expected<void, v3d::type::Failure> made = session.show(picturesOf(interactive)); !made) {
                return std::unexpected(made.error());
            }
            showing = true;
        }
        if (resumed) {
            session.resume();
        }
        const std::expected<bool, v3d::type::Failure> more = session.advance();
        if (!more) {
            return std::unexpected(more.error());
        }
        {
            const std::scoped_lock lock(mutex_);
            stats_.built = session.lastBuild();
        }
        write(session, display);
        if (*more) {
            continue;
        }

        writeOutputs(session);
        if (settle(seen, token)) {
            write(session, display);
        }
    }
    return false;
}

bool Renderer::settle(std::uint64_t seen, const std::stop_token & token) {
    std::unique_lock lock(mutex_);
    // an edit committed since the pass began is applied by the next, and outputs asked for since
    // writeOutputs() looked are written after the next, unless the render was paused or stopped
    const auto delivering = [this] { return delivery_.has_value() && !stopping_.load(); };
    if (edits_ != seen || remake_ || delivering()) {
        return false;
    }
    if (!stopping_.load()) {
        converged_ = true;
        done_ = 100.0;
        converge(true);
    }
    idle_ = true;
    woken_.notify_all();
    woken_.wait(lock, token, [this, seen, &delivering] { return edits_ != seen || resumed_ || reshow_ || rebound_ || remake_ || delivering(); });
    idle_ = false;
    return std::exchange(rebound_, false) && edits_ == seen;
}

integrate::Pictures Renderer::picturesOf(bool interactive) {
    // the full passes write the buffers from the film, so a batch's pictures are made as rarely
    // as the session allows, and an interactive render's for their denoised colour
    integrate::Pictures pictures;
    pictures.interval = interactive ? kPreviewInterval : std::numeric_limits<double>::max();
    pictures.denoised = interactive;
    if (!interactive) {
        pictures.coarsest = 0;
    }
    pictures.shown = [this](const integrate::Picture & picture) { shown(picture); };
    return pictures;
}

void Renderer::write(const integrate::Session & session, const v3d::colour::Transform & display) {
    const film::Snapshot snapshot = session.picture();
    // the scene is read on the render's thread alone, which is this one
    const std::uint32_t total = std::max(integrate::passesOf(scene_), 1U);
    const RenderBuffer::Clip clip = clipOf();
    const bool colour = previewed_ != session.version();
    const std::scoped_lock writing(writing_);
    for (const Binding & binding : bound()) {
        switch (binding.holds) {
            case Binding::Holds::Beauty:
                binding.buffer->beauty(snapshot, display, linear_ ? &*linear_ : nullptr, colour);
                break;
            case Binding::Holds::Channel:
                binding.buffer->channel(snapshot, binding.channel, std::nullopt);
                break;
            case Binding::Holds::Depth:
                binding.buffer->channel(snapshot, binding.channel, clip);
                break;
        }
    }
    const std::scoped_lock lock(mutex_);
    if (!converged_) {
        done_ = std::min(100.0, 100.0 * static_cast<double>(session.passes()) / static_cast<double>(total));
    }
}

void Renderer::writeOutputs(const integrate::Session & session) {
    std::optional<std::pair<std::string, std::string>> delivery;
    {
        const std::scoped_lock lock(mutex_);
        // a pass the checkpoints' stop ended leaves the film short of its samples
        if (stopping_.load()) {
            return;
        }
        delivery = std::exchange(delivery_, std::nullopt);
    }
    if (!delivery) {
        return;
    }
    std::string unwritten;
    const film::Snapshot snapshot = session.picture();
    // the scene is read on the render's thread alone, which is this one
    std::vector<output::Output> files;
    for (const output::Output & output : output::outputsWritten(scene_, delivery->first, delivery->second)) {
        if (const std::expected<void, v3d::type::Failure> written = output::write(output, snapshot, colours_, logger_); !written) {
            logger_->get()->error("an output could not be written - {}", written.error().describe());
            unwritten = written.error().describe();
        } else if (output.format != output::Format::Framebuffer) {
            warnReplaced(files, output);
            files.push_back(output);
        }
    }
    const std::scoped_lock lock(mutex_);
    unwritten_ = unwritten;
}

void Renderer::warnReplaced(const std::vector<output::Output> & before, const output::Output & output) {
    const auto shares = [&output](const output::Output & other) {
        boost::system::error_code ignored;
        return boost::filesystem::equivalent(other.file, output.file, ignored);
    };
    // the last of those that wrote the file is the one replaced
    const auto found = std::find_if(before.rbegin(), before.rend(), shares);
    if (found != before.rend() && replaced_.emplace(found->name, output.name).second) {
        logger_->get()->warn("the render product {} has replaced the file of the render product {}, {}", output.name, found->name, output.file);
    }
}

std::vector<Renderer::Binding> Renderer::bound() const {
    const std::scoped_lock lock(mutex_);
    return buffers_;
}

RenderBuffer::Clip Renderer::clipOf() const {
    const scene::Schema & schema = scene_.schema();
    RenderBuffer::Clip clip { .perspective = true, .hither = schema.fallback("camera", "near").floatArray().front(), .yon = schema.fallback("camera", "far").floatArray().front() };
    const std::vector<scene::Handle> options = scene_.objects("options");
    const std::optional<scene::Handle> camera = options.empty() ? std::nullopt : scene_.target(options.front(), "camera");
    if (camera) {
        clip.perspective = scene_.value(*camera, "projection").stringArray().front() == "perspective";
        clip.hither = scene_.value(*camera, "near").floatArray().front();
        clip.yon = scene_.value(*camera, "far").floatArray().front();
    }
    return clip;
}

void Renderer::shown(const integrate::Picture & picture) {
    const bool coarse = picture.block > 1U;
    if (!coarse && picture.denoised.empty()) {
        return;
    }
    if (!coarse) {
        previewed_ = picture.version;
    }
    const std::scoped_lock writing(writing_);
    for (const Binding & binding : bound()) {
        if (binding.holds != Binding::Holds::Beauty) {
            continue;
        }
        if (coarse) {
            binding.buffer->coarse(picture);
        } else {
            binding.buffer->denoised(picture);
        }
    }
}

};  // namespace v3d::moya::hydra
