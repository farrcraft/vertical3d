/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Batch.h"

#include <api/log/Logger.h>
#include <api/material/Material.h>
#include <api/type/Failure.h>
#include <api/type/camera/Profile.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/figure/Pictures.h>
#include <vertical3d/src/scene/figure/Rendered.h>
#include <vertical3d/src/scene/Figures.h>
#include <vertical3d/src/scene/item/Camera.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/RenderSettings.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/scene/Timeline.h>

#include <algorithm>
#include <cstddef>
#include <expected>
#include <fstream>
#include <iomanip>
#include <mutex>
#include <set>
#include <sstream>
#include <stdexcept>
#include <stop_token>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "Looks.h"
#include "Networks.h"
#include "Process.h"
#include "RIBExportVisitor.h"
#include "Shot.h"

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::editor::render {

namespace {

/**
 * The materials that a scene wears on any frame of its timeline, each once.
 *
 * A clip that moves can take a part out of a frame, and its material with it, so a scene with
 * figures is evaluated at every frame. What the mesh items wear is the same on each.
 *
 * @param figures makes the surfaces of the scene's figures
 **/
scene::Materials wornBy(const scene::Scene& scene, scene::figure::Rendered* figures) {
    const scene::Timeline& timeline = scene.timeline();
    const int last = scene::figuresOf(scene).empty() ? timeline.start : timeline.end;
    scene::Materials worn;
    std::set<std::string> names;
    for (int frame = timeline.start; frame <= last; frame++) {
        const scene::evaluation::Evaluation evaluation = scene.evaluate(static_cast<float>(frame));
        Looks looks = Looks::of(scene, evaluation);
        looks.add(figures->of(scene, evaluation));
        for (const boost::shared_ptr<const v3d::material::Material>& material : looks.materials()) {
            if (names.insert(material->name).second) {
                worn.push_back(material);
            }
        }
    }
    return worn;
}

};  // namespace

/**
 **/
std::string Batch::frameName(const std::string& camera, int frame, const char* extension) {
    std::ostringstream name;
    name << camera << "." << std::setw(4) << std::setfill('0') << frame << extension;
    return name.str();
}

/**
 **/
Batch::Batch(const boost::shared_ptr<v3d::log::Logger>& logger, const boost::filesystem::path& program) :
    logger_(logger),
    program_(program),
    processes_(defaultProcesses()) {
}

/**
 **/
std::size_t Batch::defaultProcesses() {
    return std::max<std::size_t>(machineThreads() / 4U, 1U);
}

/**
 **/
std::string Batch::described(const Status& status) {
    return "rendering " + std::to_string(status.rendering) + (status.rendering == 1 ? " frame, " : " frames, ") + std::to_string(status.done) + " of " +
        std::to_string(status.total) + " done";
}

/**
 **/
unsigned int Batch::machineThreads() {
    return std::max(std::thread::hardware_concurrency(), 1U);
}

/**
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the processes asked for, then the jobs
Batch::Share Batch::share(std::size_t processes, std::size_t jobs, unsigned int threads, scene::RenderSettings::Device device) {
    const unsigned int machine = std::max(threads, 1U);
    std::size_t count = device == scene::RenderSettings::Device::Gpu ? 1U : std::min({ processes, jobs, static_cast<std::size_t>(machine) });
    count = std::max<std::size_t>(count, 1U);
    return Share{ .processes = count, .threads = std::max(machine / static_cast<unsigned int>(count), 1U) };
}

/**
 **/
void Batch::processes(std::size_t count) {
    const std::scoped_lock lock(mutex_);
    processes_ = std::max<std::size_t>(count, 1U);
}

/**
 **/
std::size_t Batch::processes() const {
    const std::scoped_lock lock(mutex_);
    return processes_;
}

/**
 **/
Batch::~Batch() {
    cancel();
}

/**
 **/
std::expected<std::vector<Batch::Job>, v3d::type::Failure> Batch::start(const scene::Scene* scene, const v3d::type::camera::Profile& view, const scene::RenderSettings& settings,
    const boost::filesystem::path& directory, const scene::figure::Pictures::Locate& locate) {
    cancel();
    if (scene == nullptr) {
        throw std::invalid_argument("a batch renders a scene, and was given none");
    }

    // each camera is named by its document id, which no other camera of the document has
    std::vector<std::pair<std::string, boost::shared_ptr<scene::item::Camera>>> sources;
    for (const boost::shared_ptr<scene::item::Item>& item : scene->items()) {
        const boost::shared_ptr<scene::item::Camera> camera = as<scene::item::Camera>(item);
        if (camera) {
            sources.emplace_back("camera" + std::to_string(camera->documentId()), camera);
        }
    }
    if (sources.empty()) {
        sources.emplace_back("view", boost::shared_ptr<scene::item::Camera>());
    }

    scene::figure::Pictures pictures(locate);
    scene::figure::Rendered figures([&pictures](const std::string& path) { return pictures.of(path); });
    RIBExportVisitor::Output output{ .settings = settings, .file = {}, .materials = (directory / MATERIALS).generic_string() };
    if (const scene::Materials worn = wornBy(*scene, &figures); !worn.empty()) {
        boost::system::error_code error;
        boost::filesystem::create_directories(directory, error);
        const boost::shared_ptr<const Networks> networks = boost::make_shared<const Networks>(Networks::of(worn));
        if (const std::expected<void, v3d::type::Failure> written = networks->write(output.materials); !written) {
            return v3d::type::fail("could not write its materials: " + written.error().describe());
        }
        output.written = networks;
    }

    const scene::Timeline timeline = scene->timeline();
    std::vector<Job> jobs;
    std::set<std::string> faults;
    for (int frame = timeline.start; frame <= timeline.end; frame++) {
        const scene::evaluation::Evaluation evaluation = scene->evaluate(static_cast<float>(frame));
        for (const auto& [name, camera] : sources) {
            const boost::filesystem::path folder = directory / name;
            boost::system::error_code error;
            boost::filesystem::create_directories(folder, error);
            const Job job{ .rib = folder / frameName(name, frame, ".rib"), .picture = folder / frameName(name, frame, ".png") };
            std::ofstream file(job.rib.string());
            if (!file.is_open()) {
                return v3d::type::fail("could not write " + job.rib.string());
            }
            // a RIB string is read with backslashes as escapes, so the picture's path is written
            // with forward slashes
            output.file = job.picture.generic_string();
            const std::expected<void, v3d::type::Failure> shot = writeShot(&file, *scene, evaluation, shotFrom(evaluation, camera, view), output, &figures);
            if (!shot) {
                return v3d::type::fail("could not write " + job.rib.string() + ": " + shot.error().describe());
            }
            jobs.push_back(job);
            faults.insert(figures.faults().begin(), figures.faults().end());
        }
    }
    faults.insert(pictures.faults().begin(), pictures.faults().end());
    for (const std::string& fault : faults) {
        logger_->get()->warn("batch: {}", fault);
    }

    const Share shared = share(processes(), jobs.size(), machineThreads(), settings.device);
    {
        const std::scoped_lock lock(mutex_);
        status_ = Status{ .running = true, .total = jobs.size() };
    }
    worker_ = std::jthread([this, jobs, shared](const std::stop_token& stop) { run(jobs, shared, stop); });
    return jobs;
}

/**
 **/
void Batch::cancel() {
    if (worker_.joinable()) {
        worker_.request_stop();
        worker_.join();
    }
}

/**
 **/
Batch::Status Batch::wait() {
    if (worker_.joinable()) {
        worker_.join();
    }
    return status();
}

/**
 **/
Batch::Status Batch::status() const {
    const std::scoped_lock lock(mutex_);
    return status_;
}

/**
 **/
void Batch::run(const std::vector<Job>& jobs, Share shared, const std::stop_token& stop) {
    std::size_t next = 0;
    {
        // each thread runs one process at a time, and the batch's stop ends them all
        std::vector<std::jthread> renderers;
        renderers.reserve(shared.processes);
        for (std::size_t process = 0; process < shared.processes; process++) {
            renderers.emplace_back([this, &jobs, threads = shared.threads, &next, &stop]() { render(jobs, threads, &next, stop); });
        }
    }
    const std::scoped_lock lock(mutex_);
    status_.running = false;
}

/**
 **/
void Batch::render(const std::vector<Job>& jobs, unsigned int threads, std::size_t* next, const std::stop_token& stop) {
    while (!stop.stop_requested()) {
        const Job* job = nullptr;
        {
            const std::scoped_lock lock(mutex_);
            if (*next == jobs.size()) {
                return;
            }
            job = &jobs[(*next)++];
            status_.rendering++;
        }
        const int code = runProgram(program_, { "--file", job->rib.string(), "--silent", "--threads", std::to_string(threads) }, stop);
        const bool rendered = code == 0 && boost::filesystem::exists(job->picture);
        if (!rendered && !stop.stop_requested()) {
            logger_->get()->error("moya could not render {} - it ended with {}", job->rib.string(), code);
        }
        const std::scoped_lock lock(mutex_);
        status_.rendering--;
        status_.done++;
        status_.failed += rendered ? 0 : 1;
    }
}

};  // namespace v3d::editor::render
