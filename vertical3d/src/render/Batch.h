/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/log/Logger.h>
#include <api/type/Failure.h>
#include <api/type/camera/Profile.h>
#include <vertical3d/src/scene/figure/Pictures.h>
#include <vertical3d/src/scene/RenderSettings.h>
#include <vertical3d/src/scene/Scene.h>

#include <cstddef>
#include <expected>
#include <mutex>
#include <stop_token>
#include <string>
#include <thread>
#include <vector>

#include <boost/filesystem/path.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::editor::render {

/**
 * Every frame of the timeline's range, rendered from each scene camera, by moya.exe.
 *
 * Each frame of each camera is two files: a RIB file and the picture moya.exe writes from it.
 * The materials the scene's items and figures wear on any frame are one MaterialX document, which
 * every RIB file names. A scene with no camera is rendered from the view instead.
 *
 * The RIB files are written when the batch starts, on the caller's thread, each from an evaluation
 * of its frame, so a pending edit is not rendered and the scene is not changed. A figure that has
 * no rig is left out, and a part whose image cannot be read is plain. Each is logged once.
 *
 * A thread then runs moya.exe on the files, several at once as share() sizes them, each process on
 * its share of the machine's threads. A stop ends every process that is running and starts no more.
 * The files stay where they are, so a farm or another RenderMan renderer can render them instead.
 **/
class Batch final {
 public:
    /**
     * One frame from one camera: the RIB file and the picture it names.
     **/
    struct Job {
        boost::filesystem::path rib;
        boost::filesystem::path picture;
    };

    /** The name of the document of the materials, in the batch's directory. **/
    static constexpr const char* MATERIALS = "materials.mtlx";

    struct Status {
        bool running = false;
        // the frames moya.exe is rendering now
        std::size_t rendering = 0;
        // the frames that ended, each counted once, rendered or failed
        std::size_t done = 0;
        std::size_t failed = 0;
        std::size_t total = 0;
    };

    /**
     * How a batch shares the machine: the processes it runs at once, and the threads each takes.
     **/
    struct Share {
        std::size_t processes = 1;
        unsigned int threads = 1;

        bool operator==(const Share&) const = default;
    };

    /**
     * @param program the moya executable
     **/
    Batch(const boost::shared_ptr<v3d::log::Logger>& logger, const boost::filesystem::path& program);

    /**
     * Stops a running batch and waits for its thread.
     **/
    ~Batch();

    Batch(const Batch&) = delete;
    Batch& operator=(const Batch&) = delete;

    /**
     * How many frames a batch renders at once when the user has not set it: a quarter of the
     * machine's threads, and at least one.
     **/
    static std::size_t defaultProcesses();

    /**
     * A running batch's status as the caption shows it: "rendering 4 frames, 2 of 8 done".
     **/
    static std::string described(const Status& status);

    /**
     * The threads the machine runs at once, and at least one.
     **/
    static unsigned int machineThreads();

    /**
     * How a batch of jobs shares a machine's threads. It runs at most the processes asked for,
     * no more than it has jobs and no more than the machine has threads, and one on a GPU, which
     * one process holds. Each process takes an equal share of the threads, at least one.
     **/
    static Share share(std::size_t processes, std::size_t jobs, unsigned int threads, scene::RenderSettings::Device device);

    /**
     * Set how many frames the next batch renders at once. A batch already running keeps its
     * count. A count of 0 is taken as 1.
     **/
    void processes(std::size_t count);

    /**
     * @return how many frames a batch renders at once
     **/
    std::size_t processes() const;

    /**
     * Write every frame's RIB file under a directory, one directory per camera, and start
     * rendering them. A batch already running is stopped first.
     *
     * @param view the camera to render from when the scene has none, and whose picture shape
     *        a scene camera takes
     * @param locate where the images of figures are. Without it each path the scene names one by is
     *        whole, or from the working directory
     * @return the jobs, or why a file could not be written, in which case nothing runs
     **/
    [[nodiscard]] std::expected<std::vector<Job>, v3d::type::Failure> start(const scene::Scene* scene, const v3d::type::camera::Profile& view,
        const scene::RenderSettings& settings, const boost::filesystem::path& directory, const scene::figure::Pictures::Locate& locate = {});

    /**
     * Stop the batch: end every render that is running and start no other.
     **/
    void cancel();

    /**
     * Wait until the batch has rendered every frame, or has been stopped.
     * @return its status then. With no batch started, it counts no frames
     **/
    Status wait();

    Status status() const;

 private:
    /**
     * A frame's file name: the camera's name and the frame, four digits wide so that the files
     * sort in frame order.
     **/
    static std::string frameName(const std::string& camera, int frame, const char* extension);

    /**
     * Render the jobs in the share's processes, each taking the next job not yet taken until
     * none is left or a stop is asked for.
     **/
    void run(const std::vector<Job>& jobs, Share shared, const std::stop_token& stop);

    /**
     * Render jobs in one process after another, taking the next job from next.
     **/
    void render(const std::vector<Job>& jobs, unsigned int threads, std::size_t* next, const std::stop_token& stop);

    boost::shared_ptr<v3d::log::Logger> logger_;
    boost::filesystem::path program_;
    mutable std::mutex mutex_;
    Status status_;
    std::size_t processes_;
    std::jthread worker_;
};

};  // namespace v3d::editor::render
