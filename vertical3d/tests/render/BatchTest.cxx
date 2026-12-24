/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/brep/Primitives.h>
#include <api/log/Logger.h>
#include <api/type/Failure.h>
#include <api/type/camera/Profile.h>
#include <vertical3d/src/render/Batch.h>
#include <vertical3d/src/scene/deform/Stack.h>
#include <vertical3d/src/scene/item/Camera.h>
#include <vertical3d/src/scene/item/CreateItem.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/RenderSettings.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/tests/support/Deformers.h>

#include <api/animation/Curve.h>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <fstream>
#include <ios>
#include <iterator>
#include <string>
#include <thread>
#include <vector>

#include <boost/filesystem.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace {

/**
 * A directory in the temporary directory, removed before and after the test.
 **/
class Scratch final {
 public:
    explicit Scratch(const std::string& name) :
        path_(boost::filesystem::temp_directory_path() / ("v3d_batch_" + name)) {
        boost::filesystem::remove_all(path_);
    }

    ~Scratch() {
        boost::system::error_code error;
        boost::filesystem::remove_all(path_, error);
    }

    Scratch(const Scratch&) = delete;
    Scratch& operator=(const Scratch&) = delete;

    const boost::filesystem::path& path() const {
        return path_;
    }

 private:
    boost::filesystem::path path_;
};

/**
 * A cube in the middle of the default front view, over two frames.
 **/
struct Shots {
    Shots() :
        mesh(boost::make_shared<v3d::editor::scene::item::Mesh>(v3d::brep::cube())) {
        scene.add(mesh);
        scene.timeline({ .start = 1, .end = 2, .frame = 1 });
        settings.size = glm::uvec2(32, 24);
        settings.samples = 1;
    }

    v3d::editor::scene::Scene scene;
    boost::shared_ptr<v3d::editor::scene::item::Mesh> mesh;
    v3d::type::camera::Profile view{ "front" };
    v3d::editor::scene::RenderSettings settings;
};

/**
 * moya.exe, where the build puts it.
 **/
boost::filesystem::path moya() {
    return boost::filesystem::path(V3D_MOYA);
}

/**
 * Wait for a batch to end, for as long as a few small frames could take on a slow machine.
 **/
v3d::editor::render::Batch::Status settle(const v3d::editor::render::Batch& batch) {
    constexpr std::chrono::milliseconds pause{ 20 };
    constexpr int tries = 3000;
    for (int attempt = 0; attempt < tries && batch.status().running; attempt++) {
        std::this_thread::sleep_for(pause);
    }
    return batch.status();
}

std::string read(const boost::filesystem::path& path) {
    // a picture read as text would end at the end-of-file character in its first bytes
    std::ifstream file(path.string(), std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
}

/**
 * The jobs a batch started, or none when it refused.
 **/
std::vector<v3d::editor::render::Batch::Job> started(const std::expected<std::vector<v3d::editor::render::Batch::Job>, v3d::type::Failure>& jobs) {
    return jobs.value_or(std::vector<v3d::editor::render::Batch::Job>());
}

BOOST_FIXTURE_TEST_CASE(batch_renders_each_frame_test, Shots) {
    const Scratch scratch("frames");
    v3d::animation::Curve slide;
    slide.set(1.0F, 0.0F);
    slide.set(2.0F, 0.5F);
    BOOST_REQUIRE(scene.curve(mesh->id(), "translation.x", slide));
    const std::uint64_t revision = mesh->revision();
    v3d::editor::render::Batch batch(boost::make_shared<v3d::log::Logger>(), moya());

    // with no scene camera, every frame is seen through the view, as a RIB file and the
    // picture moya.exe writes from it
    const std::vector<v3d::editor::render::Batch::Job> jobs = started(batch.start(&scene, view, settings, scratch.path()));
    BOOST_REQUIRE_EQUAL(jobs.size(), 2U);
    BOOST_CHECK_EQUAL(jobs[0].rib.filename().string(), "view.0001.rib");
    BOOST_CHECK_EQUAL(jobs[1].picture.filename().string(), "view.0002.png");
    BOOST_CHECK(boost::filesystem::exists(jobs[1].rib));

    // each frame's file is the scene as an evaluation of that frame finds it, and writing them
    // changes nothing in the scene
    BOOST_CHECK_NE(read(jobs[0].rib), read(jobs[1].rib));
    BOOST_CHECK_EQUAL(mesh->translation().x, 0.0F);
    BOOST_CHECK_EQUAL(mesh->revision(), revision);

    const v3d::editor::render::Batch::Status status = settle(batch);
    BOOST_CHECK(!status.running);
    BOOST_CHECK_EQUAL(status.done, 2U);
    BOOST_CHECK_EQUAL(status.failed, 0U);
    BOOST_CHECK(boost::filesystem::exists(jobs[0].picture));
    BOOST_CHECK(boost::filesystem::exists(jobs[1].picture));
}

BOOST_FIXTURE_TEST_CASE(batch_each_camera_test, Shots) {
    const Scratch scratch("cameras");
    const boost::shared_ptr<v3d::editor::scene::item::Camera> first =
        v3d::editor::scene::item::create_camera(view, v3d::editor::scene::item::Camera::Projection::Orthographic);
    const boost::shared_ptr<v3d::editor::scene::item::Camera> second =
        v3d::editor::scene::item::create_camera(view, v3d::editor::scene::item::Camera::Projection::Perspective);
    scene.add(first);
    scene.add(second);
    v3d::editor::render::Batch batch(boost::make_shared<v3d::log::Logger>(), moya());

    // every scene camera renders every frame, each into a directory of its own
    const std::vector<v3d::editor::render::Batch::Job> jobs = started(batch.start(&scene, view, settings, scratch.path()));
    BOOST_REQUIRE_EQUAL(jobs.size(), 4U);
    BOOST_CHECK_EQUAL(jobs[0].rib.parent_path().filename().string(), "camera" + std::to_string(first->documentId()));
    BOOST_CHECK_EQUAL(jobs[1].rib.parent_path().filename().string(), "camera" + std::to_string(second->documentId()));
    BOOST_CHECK_EQUAL(settle(batch).failed, 0U);
}

BOOST_FIXTURE_TEST_CASE(batch_cancel_test, Shots) {
    const Scratch scratch("cancel");
    scene.timeline({ .start = 1, .end = 50, .frame = 1 });
    settings.size = glm::uvec2(2048, 2048);
    settings.samples = 8;
    v3d::editor::render::Batch batch(boost::make_shared<v3d::log::Logger>(), moya());

    // a stop ends the frame being rendered and starts no other
    BOOST_REQUIRE_EQUAL(started(batch.start(&scene, view, settings, scratch.path())).size(), 50U);
    batch.cancel();
    const v3d::editor::render::Batch::Status status = batch.status();
    BOOST_CHECK(!status.running);
    BOOST_CHECK_LT(status.done, 50U);
}

BOOST_FIXTURE_TEST_CASE(batch_unwritable_test, Shots) {
    const Scratch scratch("unwritable");
    // a file where the camera's directory should be, so no frame can be written into it
    boost::filesystem::create_directories(scratch.path());
    std::ofstream((scratch.path() / "view").string()) << "not a directory";
    v3d::editor::render::Batch batch(boost::make_shared<v3d::log::Logger>(), moya());

    // a frame that cannot be written stops the batch before anything runs, and says which
    const std::expected<std::vector<v3d::editor::render::Batch::Job>, v3d::type::Failure> jobs =
        batch.start(&scene, view, settings, scratch.path());
    BOOST_REQUIRE(!jobs);
    BOOST_CHECK_EQUAL(jobs.error().reason, "could not write " + (scratch.path() / "view" / "view.0001.rib").string());
    BOOST_CHECK(!batch.status().running);
}

/**
 * Wait until a batch renders a count of frames at once, or ends.
 * @return the most frames it rendered at once meanwhile
 **/
std::size_t busy(const v3d::editor::render::Batch& batch, std::size_t count) {
    constexpr std::chrono::milliseconds pause{ 5 };
    constexpr int tries = 12000;
    std::size_t most = 0;
    for (int attempt = 0; attempt < tries; attempt++) {
        const v3d::editor::render::Batch::Status status = batch.status();
        most = std::max(most, status.rendering);
        if (most >= count || !status.running) {
            break;
        }
        std::this_thread::sleep_for(pause);
    }
    return most;
}

// a batch shares the machine among as many processes as it is given, no more than it has jobs or
// the machine has threads, and one on a GPU. Each process takes an equal share of the threads
BOOST_AUTO_TEST_CASE(batch_shares_the_machines_threads_test) {
    using Batch = v3d::editor::render::Batch;
    using Device = v3d::editor::scene::RenderSettings::Device;
    BOOST_CHECK((Batch::share(4, 8, 16, Device::Cpu) == Batch::Share{ .processes = 4, .threads = 4 }));
    BOOST_CHECK((Batch::share(3, 8, 16, Device::Cpu) == Batch::Share{ .processes = 3, .threads = 5 }));
    BOOST_CHECK((Batch::share(4, 2, 16, Device::Cpu) == Batch::Share{ .processes = 2, .threads = 8 }));
    BOOST_CHECK((Batch::share(32, 64, 8, Device::Cpu) == Batch::Share{ .processes = 8, .threads = 1 }));
    BOOST_CHECK((Batch::share(4, 8, 16, Device::Gpu) == Batch::Share{ .processes = 1, .threads = 16 }));
    BOOST_CHECK((Batch::share(0, 8, 16, Device::Cpu) == Batch::Share{ .processes = 1, .threads = 16 }));
    BOOST_CHECK((Batch::share(4, 8, 0, Device::Cpu) == Batch::Share{ .processes = 1, .threads = 1 }));
    BOOST_CHECK_GE(Batch::defaultProcesses(), 1U);
    BOOST_CHECK_LE(Batch::defaultProcesses(), Batch::machineThreads());
}

// the caption names how many frames are rendering and how many have ended
BOOST_AUTO_TEST_CASE(batch_describes_its_status_test) {
    using Status = v3d::editor::render::Batch::Status;
    BOOST_CHECK_EQUAL(v3d::editor::render::Batch::described(Status{ .running = true, .rendering = 4, .done = 2, .total = 8 }), "rendering 4 frames, 2 of 8 done");
    BOOST_CHECK_EQUAL(v3d::editor::render::Batch::described(Status{ .running = true, .rendering = 1, .done = 7, .total = 8 }), "rendering 1 frame, 7 of 8 done");
}

/**
 * The times a text holds a part of it.
 **/
std::size_t occurrences(const std::string& text, const std::string& part) {
    std::size_t count = 0;
    for (std::size_t at = text.find(part); at != std::string::npos; at = text.find(part, at + part.size())) {
        count++;
    }
    return count;
}

/**
 * The size of moya's log, v3d.log in the directory moya.exe runs in, which is the suite's.
 **/
std::uintmax_t logSize() {
    boost::system::error_code error;
    const std::uintmax_t size = boost::filesystem::file_size("v3d.log", error);
    return error ? 0U : size;
}

/**
 * What moya's log gained after a size.
 **/
std::string logAfter(std::uintmax_t size) {
    std::ifstream file("v3d.log", std::ios::binary);
    file.seekg(static_cast<std::streamoff>(size));
    return std::string((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
}

// eight frames in four processes, at once, write the same eight pictures as in one process, and
// each process renders on its share of the machine's threads
BOOST_FIXTURE_TEST_CASE(batch_renders_frames_in_several_processes_test, Shots) {
    const Scratch scratch("processes");
    scene.timeline({ .start = 1, .end = 8, .frame = 1 });
    v3d::animation::Curve slide;
    slide.set(1.0F, 0.0F);
    slide.set(8.0F, 1.0F);
    BOOST_REQUIRE(scene.curve(mesh->id(), "translation.x", slide));
    const std::size_t processes = std::min<std::size_t>(4U, v3d::editor::render::Batch::machineThreads());

    std::vector<std::vector<std::string>> pictures(2);
    for (std::size_t run = 0; run < pictures.size(); run++) {
        const std::size_t count = run == 0 ? 1U : processes;
        const unsigned int threads = v3d::editor::render::Batch::machineThreads() / static_cast<unsigned int>(count);
        const std::uintmax_t logged = logSize();
        v3d::editor::render::Batch batch(boost::make_shared<v3d::log::Logger>(), moya());
        batch.processes(count);
        const std::vector<v3d::editor::render::Batch::Job> jobs = started(batch.start(&scene, view, settings, scratch.path() / std::to_string(run)));
        BOOST_REQUIRE_EQUAL(jobs.size(), 8U);
        BOOST_CHECK_EQUAL(busy(batch, count), count);
        const v3d::editor::render::Batch::Status status = settle(batch);
        BOOST_CHECK(!status.running);
        BOOST_CHECK_EQUAL(status.rendering, 0U);
        BOOST_CHECK_EQUAL(status.done, 8U);
        BOOST_CHECK_EQUAL(status.failed, 0U);
        BOOST_CHECK_EQUAL(occurrences(logAfter(logged), "rendering on at most " + std::to_string(threads) + (threads == 1 ? " thread" : " threads")), 8U);
        for (const v3d::editor::render::Batch::Job& job : jobs) {
            pictures[run].push_back(read(job.picture));
        }
    }
    BOOST_REQUIRE_EQUAL(pictures[1].size(), 8U);
    for (std::size_t frame = 0; frame < 8U; frame++) {
        BOOST_CHECK(!pictures[0][frame].empty());
        BOOST_CHECK_MESSAGE(pictures[0][frame] == pictures[1][frame], "frame " << frame + 1);
    }
}

// a stop ends every process that is rendering and starts no other, so no frame in flight writes
// its picture
BOOST_FIXTURE_TEST_CASE(batch_stop_ends_every_process_test, Shots) {
    const Scratch scratch("stop_processes");
    scene.timeline({ .start = 1, .end = 50, .frame = 1 });
    settings.size = glm::uvec2(2048, 2048);
    settings.samples = 8;
    const std::size_t processes = std::min<std::size_t>(4U, v3d::editor::render::Batch::machineThreads());
    v3d::editor::render::Batch batch(boost::make_shared<v3d::log::Logger>(), moya());
    batch.processes(processes);

    const std::vector<v3d::editor::render::Batch::Job> jobs = started(batch.start(&scene, view, settings, scratch.path()));
    BOOST_REQUIRE_EQUAL(jobs.size(), 50U);
    BOOST_REQUIRE_EQUAL(busy(batch, processes), processes);
    batch.cancel();
    const v3d::editor::render::Batch::Status status = batch.status();
    BOOST_CHECK(!status.running);
    BOOST_CHECK_EQUAL(status.rendering, 0U);
    BOOST_CHECK_LT(status.done, 50U);
    BOOST_CHECK_EQUAL(std::ranges::count_if(jobs, [](const v3d::editor::render::Batch::Job& job) { return boost::filesystem::exists(job.picture); }), 0);
}

// a frame that fails in one process is counted once, and the frames beside it still render
BOOST_FIXTURE_TEST_CASE(batch_counts_a_failed_frame_once_test, Shots) {
    const Scratch scratch("failed_frame");
    scene.timeline({ .start = 1, .end = 8, .frame = 1 });
    // a directory where the third frame's picture goes, so moya cannot write it
    boost::filesystem::create_directories(scratch.path() / "view" / "view.0003.png" / "taken");
    v3d::editor::render::Batch batch(boost::make_shared<v3d::log::Logger>(), moya());
    batch.processes(std::min<std::size_t>(4U, v3d::editor::render::Batch::machineThreads()));

    const std::vector<v3d::editor::render::Batch::Job> jobs = started(batch.start(&scene, view, settings, scratch.path()));
    BOOST_REQUIRE_EQUAL(jobs.size(), 8U);
    const v3d::editor::render::Batch::Status status = settle(batch);
    BOOST_CHECK_EQUAL(status.done, 8U);
    BOOST_CHECK_EQUAL(status.failed, 1U);
    BOOST_CHECK_EQUAL(std::ranges::count_if(jobs, [](const v3d::editor::render::Batch::Job& job) { return boost::filesystem::is_regular_file(job.picture); }), 7);
}

BOOST_AUTO_TEST_CASE(batch_missing_program_test) {
    const Scratch scratch("missing");
    v3d::editor::scene::Scene scene;
    scene.add(boost::make_shared<v3d::editor::scene::item::Mesh>(v3d::brep::cube()));
    scene.timeline({ .start = 1, .end = 1, .frame = 1 });
    v3d::editor::render::Batch batch(boost::make_shared<v3d::log::Logger>(), scratch.path() / "no-such-program.exe");

    // a renderer that cannot be started fails each frame, and the batch still ends
    BOOST_REQUIRE_EQUAL(started(batch.start(&scene, v3d::type::camera::Profile("front"), v3d::editor::scene::RenderSettings(),
        scratch.path())).size(), 1U);
    const v3d::editor::render::Batch::Status status = settle(batch);
    BOOST_CHECK(!status.running);
    BOOST_CHECK_EQUAL(status.failed, 1U);
}

/** Each frame's file holds the mesh as its deformers leave it at that frame. **/
BOOST_FIXTURE_TEST_CASE(batch_deforms_each_frame_test, Shots) {
    const Scratch scratch("deformed");
    scene.timeline({ .start = 1, .end = 3, .frame = 1 });
    BOOST_REQUIRE(scene.deformers(mesh->id(), v3d::editor::test::offset(7, 0.0F)));
    v3d::animation::Curve slide;
    slide.set(1.0F, 0.0F);
    slide.set(2.0F, 0.5F);
    BOOST_REQUIRE(scene.curve(mesh->id(), v3d::editor::scene::deform::Stack::path(7, "x"), slide));
    v3d::editor::render::Batch batch(boost::make_shared<v3d::log::Logger>(), moya());
    const std::vector<v3d::editor::render::Batch::Job> jobs = started(batch.start(&scene, view, settings, scratch.path()));
    BOOST_REQUIRE_EQUAL(jobs.size(), 3U);
    const auto faces = [&jobs](std::size_t job) {
        const std::string text = read(jobs[job].rib);
        const std::size_t begins = text.find("PointsPolygons");
        BOOST_REQUIRE(begins != std::string::npos);
        return text.substr(begins, text.find('\n', begins) - begins);
    };
    BOOST_CHECK_NE(faces(0), faces(1));
    BOOST_CHECK_EQUAL(faces(1), faces(2));
    BOOST_CHECK_EQUAL(settle(batch).failed, 0U);
    // the first frame's cube is as it is held, and the later ones' is off to one side
    BOOST_CHECK_NE(read(jobs[0].picture), read(jobs[1].picture));
    BOOST_CHECK_EQUAL(read(jobs[1].picture), read(jobs[2].picture));
}

};  // namespace
