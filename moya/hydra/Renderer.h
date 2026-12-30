/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/colour/Config.h>
#include <api/colour/Transform.h>
#include <api/log/Logger.h>
#include <api/type/Failure.h>
#include <moya/libmoya/device/Device.h>
#include <moya/libmoya/device/Devices.h>
#include <moya/libmoya/integrate/Built.h>
#include <moya/libmoya/integrate/Picture.h>
#include <moya/libmoya/integrate/Pictures.h>
#include <moya/libmoya/integrate/Session.h>
#include <moya/libmoya/output/Output.h>
#include <moya/libmoya/scene/Scene.h>

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <expected>
#include <mutex>
#include <optional>
#include <set>
#include <stop_token>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "RenderBuffer.h"

#include <boost/shared_ptr.hpp>

namespace v3d::moya::hydra {

/**
 * Renders the delegate's scene through one session, on a thread of its own, into the render
 * buffers a pass binds.
 *
 * **The thread runs one pass after another**, and waits for an edit once the film holds every
 * sample. It owns the scene while it lives: it applies the commits and is the only thread that
 * reads the scene. An edit drops the pass in progress, and the next pass applies it.
 *
 * **Every pass writes the buffers** from the film, under each buffer's lock: the beauty, or the
 * channel a buffer's AOV reads. While the render is interactive, coarse pictures come first after
 * each edit, and fill the 8-bit buffers alone. Pictures then come at least a second apart, and
 * once one is denoised, its colour fills the 8-bit buffers of the beauty in place of the film's
 * until the next edit.
 *
 * **It pauses, resumes, stops and restarts.** A pause stops the pass in progress before the
 * device's next block of work, and a resume samples on from the passes the film holds. A stop does
 * the same, and only a restart, which the delegate makes with a new version of the scene, renders
 * again. A render ends when the film holds every sample, or every pixel has stopped.
 *
 * **The options' `device` names the device**, the CPU or the GPU. A GPU that does not open renders
 * on the CPU, and stats() says why. A session renders on one device for as long as it lives, so a
 * version that names another device, or a change to how sessions are made, ends the session. The
 * next renders the scene from nothing.
 **/
class Renderer final {
 public:
    /** A buffer bound, and what it is written with. **/
    struct Binding {
        /** The beauty, a channel as it is, or a channel of depths as clip-space depths. **/
        enum class Holds : std::uint8_t { Beauty, Channel, Depth };

        RenderBuffer * buffer { nullptr };
        Holds holds { Holds::Beauty };
        /** The channel it is written with, but for the beauty. **/
        std::string channel;

        bool operator==(const Binding & other) const = default;
    };

    /** How the render's sessions are made, as a host's settings give it. **/
    struct Making {
        /** The GPU chosen, as device::gpuNamed() reads it, or empty for the machine's choice. **/
        std::string gpu;
        /** The checkpoint written after each pass, or empty to write none. **/
        std::string checkpoint;
        /** The least seconds between two checkpoints. **/
        double interval { 0.0 };
        /** Whether the first session continues from the checkpoint, in place of starting. **/
        bool resume { false };
        /**
         * The linear space a float buffer's beauty is written in, by its Color Interop Forum ID or
         * its name, or empty for ACEScg, the film's.
         **/
        std::string space;

        bool operator==(const Making & other) const = default;
    };

    /** What the render reports of its device and its last build. **/
    struct Stats {
        /** The device the session renders on, or empty before one is made. **/
        std::string device;
        /** Why the GPU asked for did not open, or empty when it did or was not asked for. **/
        std::string unopened;
        /** What the session's last build rebuilt, once it has built. **/
        std::optional<integrate::Built> built;
    };

    /** A renderer of the scene, whose thread starts at the first run(). **/
    Renderer(scene::Scene & scene, const boost::shared_ptr<v3d::log::Logger> & logger);

    Renderer(const Renderer &) = delete;
    Renderer & operator=(const Renderer &) = delete;
    Renderer(Renderer &&) = delete;
    Renderer & operator=(Renderer &&) = delete;

    /** Stops the pass in progress and waits for the thread, which ends the session. **/
    ~Renderer();

    /** Starts the thread, unless it runs. **/
    void run();

    /** Says that a batch was committed, which the next pass applies. **/
    void edited();

    /**
     * The buffers written from the next pass. A buffer bound before and not now is no longer
     * written.
     **/
    void bind(const std::vector<Binding> & bindings);

    /** Stops writing a buffer, which waits for a write in progress. **/
    void unbind(const RenderBuffer * buffer);

    /** Whether coarse pictures are made after each edit, from the next pass. **/
    void interactive(bool on);

    /**
     * How the sessions are made. A change ends the session in progress, and the next pass makes
     * another. Only the first session resumes from the checkpoint.
     **/
    void make(const Making & making);

    /**
     * Writes the hit view of the scene to an EXR file, on the caller's thread, through the device
     * the options name. Only before the render's thread has started, which alone reads the scene
     * from then on.
     *
     * @return nothing, or why the hit view could not be traced or written
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> hits(const std::string & file);

    /** The device the render runs on, and what it last built. **/
    Stats stats() const;

    /**
     * Writes the scene's outputs once the version holds every sample, on the render's thread. The
     * render has not converged until they are written, and a render that holds every sample
     * already writes them at once. A pause or a stop writes nothing until the render goes on.
     *
     * @param file the file the first output is written to, or empty for the scene's own
     * @param fallback the file a scene with no output writes to when no file is given
     **/
    void deliver(const std::string & file, const std::string & fallback);

    /** Why the outputs last asked for could not be written, or empty when they were. **/
    std::string unwritten() const;

    /** Whether the render's thread has started, from which point it alone reads the scene. **/
    bool running() const;

    /** Whether the render has ended with every sample the scene takes. **/
    bool converged() const;

    /** The share of the version's passes the film holds, from 0 to 100. **/
    double done() const;

    /** Why the render cannot go on, or empty while it can. **/
    std::string failure() const;

    bool pause();
    bool resume();
    bool paused() const;

    /** Stops the render until a restart, and waits for the pass in progress when blocking. **/
    bool stop(bool blocking);
    bool stopped() const;

    /** Lets a stopped render go on, once the delegate has committed a new version. **/
    void restart();

 private:
    /** Makes one session after another and runs their passes until the thread is stopped. **/
    void loop(const std::stop_token & token);

    /**
     * Makes a session on the device the options name, and runs its passes until the thread is
     * stopped or the session has to be made again.
     *
     * @param first whether this is the render's first session, the only one that resumes
     * @return whether another session is needed, or why the session cannot go on
     **/
    [[nodiscard]] std::expected<bool, v3d::type::Failure> session(bool first, const v3d::colour::Transform & display, const std::stop_token & token);

    /**
     * Runs the session's passes until the thread is stopped, waiting whenever the render has
     * ended or stopped. Each pass first applies the scene, and a version whose options name
     * another kind of device than the session's ends the session.
     *
     * @return whether another session is needed, or why the session cannot go on
     **/
    [[nodiscard]] std::expected<bool, v3d::type::Failure> passes(integrate::Session & session, device::Kind kind, const v3d::colour::Transform & display,
        const std::stop_token & token);

    /**
     * The device that renders what asks for a kind, from devices that choose the GPU the making
     * names. The stats record it, and why a GPU asked for did not open.
     **/
    device::Device & chosen(const Making & making, device::Kind kind);

    /**
     * Waits, once the film holds every sample or the render was paused or stopped, for an edit, a
     * resume, a change of what the pictures show, or a buffer bound. A render that ended with every
     * sample is converged.
     *
     * @return whether a buffer was bound while no edit came, which the film is written to at once
     **/
    bool settle(std::uint64_t seen, const std::stop_token & token);

    /** The kind of device the applied scene's options name. **/
    device::Kind kindOf() const;

    /** How the session makes pictures: coarse ones first after each edit while interactive. **/
    integrate::Pictures picturesOf(bool interactive);

    /** Writes every bound buffer from the film, on the render's thread. **/
    void write(const integrate::Session & session, const v3d::colour::Transform & display);

    /** Writes the outputs deliver() asked for from the film, on the render's thread. **/
    void writeOutputs(const integrate::Session & session);

    /**
     * Logs that an output just written replaced the file of one of those written before it, if it
     * did, once for each two outputs. Two names of one file are one file.
     **/
    void warnReplaced(const std::vector<output::Output> & before, const output::Output & output);

    /** Writes a coarse picture into every bound buffer, on the render's thread. **/
    void shown(const integrate::Picture & picture);

    /** The buffers bound now. **/
    std::vector<Binding> bound() const;

    /** How the camera the options look through makes a depth clip-space depth. **/
    RenderBuffer::Clip clipOf() const;

    /** Marks every bound buffer converged or not. Called with the mutex held. **/
    void converge(bool converged);

    /** Ends the render with a reason, on the render's thread. **/
    void failed(const std::string & reason);

    scene::Scene & scene_;
    boost::shared_ptr<v3d::log::Logger> logger_;
    const v3d::colour::Config colours_;

    // held by the render's thread while it writes the buffers, so that a buffer is not unbound
    // during a write. It is taken before the mutex, and never while the mutex is held, since a
    // write waits for a host that has mapped a buffer
    std::mutex writing_;

    // what the render's thread and the delegate share
    mutable std::mutex mutex_;
    std::condition_variable_any woken_;
    std::vector<Binding> buffers_;
    std::uint64_t edits_ { 0 };
    bool interactive_ { true };
    bool reshow_ { false };
    bool resumed_ { false };
    bool paused_ { false };
    bool stopped_ { false };
    bool converged_ { false };
    double done_ { 0.0 };
    std::string failure_;
    Making making_;
    // whether making_ changed since the session was made, which ends it
    bool remake_ { false };
    Stats stats_;
    // the outputs deliver() asked for and the render's thread has not written: the first output's
    // file, or empty, and the fallback
    std::optional<std::pair<std::string, std::string>> delivery_;
    std::string unwritten_;
    // asked by the session before each pass and each block of work
    std::atomic<bool> stopping_ { false };

    // the conversion out of ACEScg the session's making names for a float buffer's beauty, which
    // the render's thread alone reads and writes
    std::optional<v3d::colour::Transform> linear_;
    // the version whose denoised picture fills the 8-bit buffers of the beauty, which the
    // render's thread alone reads and writes
    std::optional<std::uint64_t> previewed_;
    // the outputs whose replaced files were logged, each with the one that replaced it, which the
    // render's thread alone reads and writes
    std::set<std::pair<std::string, std::string>> replaced_;
    // whether a buffer was bound since the last write, which the render's thread writes at once
    bool rebound_ { false };
    // whether the render's thread waits for an edit, a resume or a buffer
    bool idle_ { false };
    // the session of the render's thread, which makes and ends it. It is null outside the thread
    integrate::Session * session_ { nullptr };
    // the devices, made by the first session or hit view, and the GPU they were made to choose.
    // Only the render's thread uses them once it has started, and only the caller's before
    std::optional<device::Devices> devices_;
    std::string choosing_;
    std::jthread worker_;
};

};  // namespace v3d::moya::hydra
