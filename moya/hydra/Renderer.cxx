/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Renderer.h"

#include <api/log/Logger.h>
#include <api/type/Failure.h>
#include <moya/libmoya/colour/Transform.h>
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
#include <moya/libmoya/scene/Schema.h>
#include <moya/libmoya/scene/Scene.h>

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
        device::Devices devices;
        device::Device & device = devices.chosen(device::Kind::Cpu);
        const std::string display = colours_.defaultDisplay();
        const std::expected<colour::Transform, v3d::type::Failure> shown = colours_.display(display, colours_.defaultView(display));
        if (!shown) {
            failed(shown.error().describe());
            return;
        }
        integrate::Checkpoints checkpoints;
        checkpoints.stop = [this](std::uint32_t) { return stopping_.load(); };
        integrate::Session session(device, scene_, logger_, colours_, checkpoints);
        {
            const std::scoped_lock lock(mutex_);
            session_ = &session;
        }
        std::expected<void, v3d::type::Failure> ran;
        try {
            ran = passes(session, *shown, token);
        } catch (const std::exception & error) {
            ran = std::unexpected(v3d::type::Failure { .reason = error.what() });
        }
        {
            const std::scoped_lock lock(mutex_);
            session_ = nullptr;
        }
        if (!ran) {
            failed(ran.error().describe());
        }
    } catch (const std::exception & error) {
        failed(error.what());
    }
}

std::expected<void, v3d::type::Failure> Renderer::passes(integrate::Session & session, const colour::Transform & display, const std::stop_token & token) {
    // whether the session makes coarse pictures, which it does not until it is first asked to
    bool showing = false;
    while (!token.stop_requested()) {
        std::uint64_t seen = 0;
        bool resumed = false;
        bool interactive = false;
        bool reshow = false;
        {
            const std::scoped_lock lock(mutex_);
            seen = edits_;
            resumed = std::exchange(resumed_, false);
            reshow = std::exchange(reshow_, false);
            interactive = interactive_;
            rebound_ = false;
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
        write(session, display);
        if (*more) {
            continue;
        }

        writeOutputs(session);
        if (settle(seen, token)) {
            write(session, display);
        }
    }
    return {};
}

bool Renderer::settle(std::uint64_t seen, const std::stop_token & token) {
    std::unique_lock lock(mutex_);
    // an edit committed since the pass began is applied by the next, and outputs asked for since
    // writeOutputs() looked are written after the next, unless the render was paused or stopped
    const auto delivering = [this] { return delivery_.has_value() && !stopping_.load(); };
    if (edits_ != seen || delivering()) {
        return false;
    }
    if (!stopping_.load()) {
        converged_ = true;
        done_ = 100.0;
        converge(true);
    }
    idle_ = true;
    woken_.notify_all();
    woken_.wait(lock, token, [this, seen, &delivering] { return edits_ != seen || resumed_ || reshow_ || rebound_ || delivering(); });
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

void Renderer::write(const integrate::Session & session, const colour::Transform & display) {
    const film::Snapshot snapshot = session.picture();
    // the scene is read on the render's thread alone, which is this one
    const std::uint32_t total = std::max(integrate::passesOf(scene_), 1U);
    const RenderBuffer::Clip clip = clipOf();
    const bool colour = previewed_ != session.version();
    const std::scoped_lock writing(writing_);
    for (const Binding & binding : bound()) {
        switch (binding.holds) {
            case Binding::Holds::Beauty:
                binding.buffer->beauty(snapshot, display, colour);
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
    for (const output::Output & output : output::outputsWritten(scene_, delivery->first, delivery->second)) {
        if (const std::expected<void, v3d::type::Failure> written = output::write(output, snapshot, colours_, logger_); !written) {
            logger_->get()->error("an output could not be written - {}", written.error().describe());
            unwritten = written.error().describe();
        }
    }
    const std::scoped_lock lock(mutex_);
    unwritten_ = unwritten;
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
