/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/colour/Config.h>
#include <api/type/Failure.h>
#include <moya/libmoya/device/Device.h>
#include <moya/libmoya/film/Snapshot.h>
#include <moya/libmoya/geometry/Prototypes.h>
#include <moya/libmoya/integrate/Built.h>
#include <moya/libmoya/integrate/Picture.h>
#include <moya/libmoya/integrate/Pictures.h>
#include <moya/libmoya/integrate/Profile.h>
#include <moya/libmoya/integrate/Render.h>
#include <moya/libmoya/integrate/Trails.h>
#include <moya/libmoya/scene/Scene.h>

#include <chrono>
#include <cstdint>
#include <expected>
#include <functional>
#include <memory>

#include <boost/shared_ptr.hpp>

namespace v3d::log {
class Logger;
};  // namespace v3d::log

namespace v3d::moya::integrate {

namespace internal {
struct State;
};  // namespace internal

/**
 * A render of a scene that takes the edits clients commit to it while it renders. It keeps every
 * structure it builds from one version of the scene to the next.
 *
 * **Between two passes, it applies what was committed.** advance() applies every batch committed
 * since the last, asks the scene what changed, and rebuilds only what the changes touched. The
 * hierarchies, the materials, the textures, the volumes and the lights are each kept where the
 * changes leave them as they were. Any new version starts the film again, at the first sample.
 * It tells the device to build for updating, where render() tells it to build for tracing.
 * A pass never sees half a batch, and a batch committed during a pass is not in its samples.
 *
 * **An edited session ends where a fresh render does.** A session that took edits, and sampled to
 * its end, gives the bytes in every channel that render() gives for the edited scene.
 *
 * **The scene's owner is the session.** It applies the scene and reads it, so while a session
 * lives nothing else applies or reads the scene. Clients edit and commit it from any thread. Once
 * the session has built past a version it forgets the scene's removals up to it.
 *
 * **It makes pictures as it samples**, once show() says how, so that an edit is seen within a
 * moment and the picture improves as samples arrive.
 *
 * **It runs on its caller's thread.** One thread calls everything but edited(), which any thread
 * may call, so a caller that renders on a thread of its own takes edits while it does.
 *
 * The checkpoint holds the version the session renders, counted from the edit that last started
 * the film. A session resumes from it only when it first builds. The device, the scene and the
 * configuration outlive the session.
 **/
class Session final {
 public:
    /** A session over a scene, which builds nothing until the first advance(). **/
    Session(device::Device & device, scene::Scene & scene, const boost::shared_ptr<log::Logger> & logger, const v3d::colour::Config & config,
        const Checkpoints & checkpoints = {});

    Session(const Session &) = delete;
    Session & operator=(const Session &) = delete;
    Session(Session &&) = delete;
    Session & operator=(Session &&) = delete;

    ~Session();

    /**
     * Says that a client committed a batch. A pass in progress stops before its next tile and is
     * dropped, and the next advance() applies the batch. A client that commits without saying so
     * has its batch applied once the pass in progress ends.
     **/
    void edited();

    /**
     * Applies what was committed, rebuilds what it changed, and runs one pass. A pass that an
     * edit or the checkpoints' stop dropped is not counted.
     *
     * @return whether a pass ran, which is false once the film holds every sample this version
     *         takes, every pixel has stopped, or the checkpoints' stop answered true. Or why the
     *         session cannot go on, as render() gives it, which leaves the film as it was
     **/
    [[nodiscard]] std::expected<bool, v3d::type::Failure> advance();

    /**
     * The film as the last pass left it, with each Cryptomatte layer's ranks and manifest, its
     * deep samples, and the denoised copies the scene asks for.
     **/
    film::Snapshot picture() const;

    /**
     * Makes pictures as the session samples, from the next advance(). After each new version it
     * renders coarse pictures first, which add nothing to the film, each block half the side of
     * the one before. Its passes then take one sample, one, two, four and eight, so that the film
     * holds twice the samples after each, and kSamplesPerPass after that. A picture follows a pass
     * once the interval has passed since the last. The first pass of a version and the pass that
     * fills the film always give one, and so does an end that leaves samples no picture shows.
     * A picture whose pixels hold the samples the pictures name is denoised too, at OIDN's fast
     * quality but for the last of a version, which is denoised as a batch render's beauty is.
     *
     * @return nothing, or why the configuration cannot show the display's view, which leaves the
     *         pictures as they were
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> show(const Pictures & pictures);

    /**
     * Makes the latest picture again, as show() now asks for, without a pass. A caller that
     * changes what its pictures show once sampling has ended has a picture of it this way. The
     * picture of a version that has ended is denoised as the last of a version is. Nothing is
     * made before show(), or before the first full pass of a version.
     **/
    void again();

    /**
     * Lets a version that the checkpoints' stop ended sample on, from the passes its film holds,
     * once the stop answers false again. The film it ends on is that of a version never stopped.
     * A version that holds every sample stays ended.
     **/
    void resume();

    /** The scene's version the session renders. **/
    std::uint64_t version() const;

    /** The passes the film holds, counted from the version that last started it. **/
    std::uint32_t passes() const;

    /** Whether the last build made a new film, in place of emptying the one before. **/
    bool madeFilm() const;

    /** What the last build rebuilt, and the seconds each structure took. **/
    const Built & lastBuild() const;

 private:
    friend Rendered render(device::Device & device, const scene::Scene & scene, const boost::shared_ptr<log::Logger> & logger,
        const v3d::colour::Config & config, const Checkpoints & checkpoints, Profile * profile, Trails * trails);
    friend Rendered render(device::Device & device, const scene::Scene & scene, const geometry::Prototypes & prototypes,
        const boost::shared_ptr<log::Logger> & logger, const v3d::colour::Config & config, const Checkpoints & checkpoints, Profile * profile,
        Trails * trails);

    /**
     * A session that takes no edits, over the prototypes given or, when there are none, those
     * gathered from the scene. It fills the profile and the trails, either of which may be null.
     **/
    Session(device::Device & device, const scene::Scene & scene, const geometry::Prototypes * prototypes, const boost::shared_ptr<log::Logger> & logger,
        const v3d::colour::Config & config, const Checkpoints & checkpoints, Profile * profile, Trails * trails);

    /**
     * Applies what was committed and, at a new version or the first, rebuilds.
     *
     * @return nothing, or why the build failed
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> refresh();

    /**
     * Brings every structure up to the scene's version, and starts the film again.
     *
     * @return nothing, or why the film could not be made
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> build();

    /**
     * Ends a pass that was dropped. An edit drops a pass, and the next advance goes on. The
     * checkpoints' stop ends the version, as close() does.
     *
     * @return whether the session goes on, or why the checkpoint could not be written
     **/
    [[nodiscard]] std::expected<bool, v3d::type::Failure> dropped();

    /** Whether a pass in progress stops before its next tile. **/
    bool stopping();

    /**
     * Ends the version: writes the checkpoint, and makes the last picture when one is owed.
     *
     * @return nothing, or why the checkpoint could not be written
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> close();

    /**
     * Advances until no pass runs, then fills the profile and the trails, and reports the
     * textures read.
     *
     * @return the picture, or the failure that stopped an advance
     **/
    [[nodiscard]] Rendered rendered();

    const scene::Scene & scene_;
    scene::Scene * edits_ { nullptr };
    boost::shared_ptr<log::Logger> logger_;
    Checkpoints checkpoints_;

    /** What the session builds, samples and pictures. **/
    std::unique_ptr<internal::State> state_;
};

};  // namespace v3d::moya::integrate
