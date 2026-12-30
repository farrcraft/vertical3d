/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/colour/Config.h>
#include <api/image/Image.h>
#include <api/log/Logger.h>
#include <api/type/Failure.h>
#include <api/type/camera/Profile.h>
#include <moya/libmoya/device/Choosing.h>
#include <moya/libmoya/device/Devices.h>
#include <moya/libmoya/integrate/Picture.h>
#include <moya/libmoya/integrate/Pictures.h>
#include <moya/libmoya/integrate/Session.h>
#include <moya/libmoya/scene/Kinds.h>
#include <moya/libmoya/scene/Scene.h>
#include <vertical3d/src/scene/figure/Surfaces.h>
#include <vertical3d/src/scene/RenderSettings.h>
#include <vertical3d/src/scene/Scene.h>

#include <array>
#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <expected>
#include <mutex>
#include <optional>
#include <stop_token>
#include <string>
#include <thread>
#include <vector>

#include "Delegate.h"
#include "SceneTranslator.h"

#include <boost/shared_ptr.hpp>

namespace v3d::editor::render {

/**
 * Renders with moya's path tracer, linked into the editor, through one render session kept for
 * as long as the editor renders.
 *
 * **An edit reaches the running render.** update() brings moya's retained scene in step with the
 * editor's on the caller's thread, changing only what moved, and commits the change. The session
 * drops the pass in progress, applies the change, rebuilds only what it touched and samples the
 * edited scene from its first sample. A render that had finished or stopped starts again.
 *
 * **The session runs on a thread of the delegate's.** The thread runs one pass after another,
 * and waits for an edit once the film holds every sample. It owns the retained scene: it applies
 * the commits and is the only thread that reads the scene while it renders.
 *
 * **A picture follows each pass**, at most one every interval show() names but for the first of
 * each edit and the last, as the session makes them. The first pictures after an edit are coarse.
 * A stop drops the pass in progress, and the latest picture then holds every sample before it.
 *
 * **The picture is the beauty as a display shows it**, through the colour configuration's default
 * display and view, 8 bits a channel, as moya writes a PNG output. The picture a render ends on
 * and moya.exe's render of the scene's RIB export give the same bytes. The denoised beauty and
 * the albedo are shown the same way. The normal is each component from -1 to 1 as 0 to 255.
 *
 * **The settings name the device.** A render asked of the GPU on a machine where none opens
 * renders on the CPU, and its status says why. Which GPU opens is the machine's choice, as
 * v3d::moya::device::Choosing::machine() reads it. Settings that name another device end the
 * render, which starts again from nothing on that device.
 **/
class MoyaDelegate final : public Delegate {
 public:
    /**
     * @param locate finds the images of the scene's figures, on the caller's thread. Without it
     *        every part of a figure is plain
     **/
    explicit MoyaDelegate(const boost::shared_ptr<v3d::log::Logger>& logger, const scene::figure::Surfaces::Locate& locate = {});

    /**
     * A delegate whose devices choose the GPU as given, in place of as the machine chooses, for a
     * test.
     **/
    MoyaDelegate(const boost::shared_ptr<v3d::log::Logger>& logger, v3d::moya::device::Choosing choosing, const scene::figure::Surfaces::Locate& locate = {});

    /**
     * Stops the render and waits for its thread.
     **/
    ~MoyaDelegate() override;

    /**
     * Ask the render to stop, and wait until it has, which is before its next tile.
     **/
    void cancel() override;
    void resume() override;

    Status status() const override;
    void show(const Showing& showing) override;
    boost::shared_ptr<v3d::image::Image> picture(Channel channel) const override;

    /**
     * moya's retained scene, which may be read only while no render runs: before the first, or
     * once status() is no longer Rendering.
     **/
    const v3d::moya::scene::Scene& retained() const noexcept;

 protected:
    void start(const scene::Scene& scene, const v3d::type::camera::Profile& from, const scene::RenderSettings& settings) override;
    bool edit(const scene::Scene& scene, const v3d::type::camera::Profile& from, const scene::RenderSettings& settings) override;

 private:
    /**
     * Bring the retained scene in step with the editor's, and commit what changed.
     *
     * @return whether anything changed
     **/
    bool translate(const scene::Scene& scene, const v3d::type::camera::Profile& from, const scene::RenderSettings& settings);

    /**
     * Make the session and run its passes, on the render's thread, until the thread is stopped.
     **/
    void run(const std::stop_token& stop);

    /**
     * Take what was asked since the last pass, on the render's thread, and run the next. A caller's
     * new showing, when there is one, replaces the one applied, and a version the checkpoints'
     * stop ended samples on when resumed.
     *
     * @return whether a pass ran, or why the session cannot show the pictures or go on
     **/
    [[nodiscard]] std::expected<bool, v3d::type::Failure> step(v3d::moya::integrate::Session& session, Showing& applied, const Showing* showing,
        bool resumed);

    /**
     * How the session makes pictures of what a caller asked show() for.
     **/
    v3d::moya::integrate::Pictures picturesOf(const Showing& showing);

    /**
     * Take a picture from the session, on the render's thread.
     **/
    void shown(const v3d::moya::integrate::Picture& picture);

    boost::shared_ptr<v3d::log::Logger> logger_;

    // what the render's thread and the caller share
    mutable std::mutex mutex_;
    std::condition_variable_any woken_;
    Status status_;
    // the latest picture of each channel, by the channel's value, empty for one it does not show
    std::array<boost::shared_ptr<v3d::image::Image>, 4> pictures_;
    // what the caller asked show() for, and whether the render's thread has yet to take it
    Showing showing_;
    bool reshow_ = false;
    // whether a stopped render was asked to sample on, which the render's thread has yet to take
    bool resumed_ = false;
    // the edits committed, counted
    std::uint64_t edits_ = 0;
    // asked by the session before each pass and each tile
    std::atomic<bool> stopping_{ false };

    // edited and committed on the caller's thread, and applied and read by the render's
    v3d::moya::scene::Scene retained_{ v3d::moya::scene::kinds() };
    // the film holds the guides, so that a picture can be denoised and can show them
    SceneTranslator translator_;
    // why each material left out has no network and each figure left out is, as last logged
    std::vector<std::string> faults_;
    const v3d::colour::Config colours_;

    // the device the settings asked for, which start() sets before the render's thread runs
    v3d::moya::device::Kind asked_ = v3d::moya::device::Kind::Cpu;
    // the devices are made by the first render's thread and kept. The session is made by each
    // render's thread, under the mutex, and kept until the next render starts
    std::optional<v3d::moya::device::Devices> devices_;
    // how the devices choose the GPU
    v3d::moya::device::Choosing choosing_;
    std::optional<v3d::moya::integrate::Session> session_;
    std::jthread worker_;
};

};  // namespace v3d::editor::render
