/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Curve.h>
#include <api/brep/Assign.h>
#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/Primitives.h>
#include <api/image/Image.h>
#include <api/log/Logger.h>
#include <api/type/camera/Profile.h>
#include <api/image/Factory.h>
#include <moya/libmoya/device/Choosing.h>
#include <vertical3d/src/render/Batch.h>
#include <vertical3d/src/render/Delegate.h>
#include <vertical3d/src/render/MoyaDelegate.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/RenderSettings.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <cstdlib>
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
        path_(boost::filesystem::temp_directory_path() / ("v3d_delegate_" + name)) {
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
 * A cube in the middle of the default front view.
 **/
struct Cube {
    Cube() :
        mesh(boost::make_shared<v3d::editor::scene::item::Mesh>(v3d::brep::cube())) {
        scene.add(mesh);
        settings.size = glm::uvec2(64, 48);
        settings.samples = 1;
    }

    v3d::editor::scene::Scene scene;
    boost::shared_ptr<v3d::editor::scene::item::Mesh> mesh;
    v3d::type::camera::Profile view{ "front" };
    v3d::editor::scene::RenderSettings settings;
};

/**
 * Wait for a render to end, for as long as a small one could take on a slow machine.
 **/
v3d::editor::render::Delegate::Status settle(const v3d::editor::render::Delegate& delegate) {
    constexpr std::chrono::milliseconds pause{ 10 };
    constexpr int tries = 3000;
    for (int attempt = 0; attempt < tries; attempt++) {
        const v3d::editor::render::Delegate::Status status = delegate.status();
        if (status.state != v3d::editor::render::Delegate::State::Rendering) {
            return status;
        }
        std::this_thread::sleep_for(pause);
    }
    return delegate.status();
}

/**
 * Wait until a render has more pictures than it had, for as long as a slow machine could take.
 **/
bool pictured(const v3d::editor::render::Delegate& delegate, std::uint64_t before) {
    constexpr std::chrono::milliseconds pause{ 1 };
    constexpr int tries = 30000;
    for (int attempt = 0; attempt < tries && delegate.status().pictures == before; attempt++) {
        std::this_thread::sleep_for(pause);
    }
    return delegate.status().pictures != before;
}

/**
 * The red of one pixel of an rgb picture.
 **/
unsigned char red(const v3d::image::Image& image, unsigned int column, unsigned int row) {
    return image[((row * image.width()) + column) * 3];
}

/**
 * Whether two pictures hold the same bytes.
 **/
bool same(v3d::image::Image& one, v3d::image::Image& other) {
    if (one.width() != other.width() || one.height() != other.height() || one.bpp() != other.bpp()) {
        return false;
    }
    const std::size_t bytes = static_cast<std::size_t>(one.width()) * one.height() * (one.bpp() / 8U);
    return std::memcmp(one.data(), other.data(), bytes) == 0;
}

/**
 * The picture moya.exe writes of a scene's RIB export, which a batch writes and runs.
 **/
boost::shared_ptr<v3d::image::Image> exported(const boost::shared_ptr<v3d::log::Logger>& logger, const v3d::editor::scene::Scene& scene,
    const v3d::type::camera::Profile& view, const v3d::editor::scene::RenderSettings& settings, const boost::filesystem::path& into) {
    v3d::editor::render::Batch batch(logger, boost::filesystem::path(V3D_MOYA));
    const std::vector<v3d::editor::render::Batch::Job> jobs =
        batch.start(&scene, view, settings, into).value_or(std::vector<v3d::editor::render::Batch::Job>());
    if (jobs.size() != 1U) {
        return {};
    }
    constexpr std::chrono::milliseconds pause{ 20 };
    for (int attempt = 0; attempt < 3000 && batch.status().running; attempt++) {
        std::this_thread::sleep_for(pause);
    }
    v3d::image::Factory factory;
    return factory.read(jobs[0].picture.string()).value_or(nullptr);
}

BOOST_FIXTURE_TEST_CASE(delegate_renders_test, Cube) {
    v3d::editor::render::MoyaDelegate delegate(boost::make_shared<v3d::log::Logger>());
    BOOST_CHECK(delegate.status().state == v3d::editor::render::Delegate::State::Idle);
    BOOST_CHECK(!delegate.picture(v3d::editor::render::Delegate::Channel::Beauty));

    // a render runs off the caller's thread and leaves its picture in memory, at the size
    // the settings give. The cube faces the camera's own light, so its middle is lit
    delegate.render(scene, view, settings);
    const v3d::editor::render::Delegate::Status status = settle(delegate);
    BOOST_REQUIRE(status.state == v3d::editor::render::Delegate::State::Finished);
    BOOST_CHECK_EQUAL(status.done, 1.0F);
    BOOST_CHECK_GE(status.pictures, 1U);
    BOOST_CHECK_EQUAL(status.samples, 1U);
    BOOST_CHECK_EQUAL(status.total, 1U);
    const boost::shared_ptr<v3d::image::Image> picture = delegate.picture(v3d::editor::render::Delegate::Channel::Beauty);
    BOOST_REQUIRE(picture);
    BOOST_CHECK_EQUAL(picture->width(), 64U);
    BOOST_CHECK_EQUAL(picture->height(), 48U);
    BOOST_CHECK_GT(red(*picture, 32, 24), 0);
    BOOST_CHECK_EQUAL(red(*picture, 1, 1), 0);
}

BOOST_FIXTURE_TEST_CASE(delegate_update_test, Cube) {
    v3d::editor::render::MoyaDelegate delegate(boost::make_shared<v3d::log::Logger>());

    // there is nothing to bring up to date before a first render
    BOOST_CHECK(!delegate.update(scene, view, settings));
    delegate.render(scene, view, settings);
    settle(delegate);

    // the same scene, camera and settings make the same picture, so the render takes nothing
    BOOST_CHECK(!delegate.update(scene, view, settings));

    // an item that moves, a camera that moves and settings that change are each taken, and
    // each makes a new picture
    std::uint64_t pictures = delegate.status().pictures;
    mesh->translate(glm::vec3(0.25F, 0.0F, 0.0F));
    BOOST_CHECK(delegate.update(scene, view, settings));
    BOOST_CHECK(settle(delegate).state == v3d::editor::render::Delegate::State::Finished);
    BOOST_CHECK_GT(delegate.status().pictures, pictures);
    BOOST_CHECK(!delegate.update(scene, view, settings));
    pictures = delegate.status().pictures;
    view.eye(glm::vec3(0.1F, 0.0F, -1.0F));
    BOOST_CHECK(delegate.update(scene, view, settings));
    BOOST_CHECK(settle(delegate).state == v3d::editor::render::Delegate::State::Finished);
    BOOST_CHECK_GT(delegate.status().pictures, pictures);
    pictures = delegate.status().pictures;
    settings.samples = 2;
    BOOST_CHECK(delegate.update(scene, view, settings));
    BOOST_CHECK(settle(delegate).state == v3d::editor::render::Delegate::State::Finished);
    BOOST_CHECK_GT(delegate.status().pictures, pictures);
    BOOST_CHECK_EQUAL(delegate.status().total, 4U);
}

BOOST_FIXTURE_TEST_CASE(delegate_update_frame_test, Cube) {
    v3d::editor::render::MoyaDelegate delegate(boost::make_shared<v3d::log::Logger>());
    v3d::animation::Curve curve;
    curve.set(1.0F, 0.0F);
    curve.set(2.0F, 0.25F);
    scene.curve(mesh->id(), "translation.x", curve);
    delegate.render(scene, view, settings);
    settle(delegate);

    // a frame where a curve moves an item renders again, though no item has changed
    const std::uint64_t revision = mesh->revision();
    scene.frame(2);
    BOOST_CHECK_EQUAL(mesh->revision(), revision);
    BOOST_CHECK(delegate.update(scene, view, settings));
    settle(delegate);
    BOOST_CHECK(!delegate.update(scene, view, settings));
}

// an edit made while a render runs reaches its picture, and the render is not stopped for it
BOOST_FIXTURE_TEST_CASE(delegate_takes_an_edit_while_it_renders_test, Cube) {
    v3d::editor::render::MoyaDelegate delegate(boost::make_shared<v3d::log::Logger>());
    settings.size = glm::uvec2(128, 128);
    settings.samples = 8;
    delegate.render(scene, view, settings);
    BOOST_REQUIRE(pictured(delegate, 0));
    BOOST_REQUIRE(delegate.status().state == v3d::editor::render::Delegate::State::Rendering);
    const std::uint64_t before = delegate.status().pictures;
    mesh->translate(glm::vec3(0.25F, 0.0F, 0.0F));
    BOOST_CHECK(delegate.update(scene, view, settings));
    BOOST_CHECK(delegate.status().state == v3d::editor::render::Delegate::State::Rendering);
    // the edited scene's first picture comes while the render still runs
    BOOST_REQUIRE(pictured(delegate, before));
    BOOST_CHECK(delegate.status().state == v3d::editor::render::Delegate::State::Rendering);
    BOOST_CHECK(settle(delegate).state == v3d::editor::render::Delegate::State::Finished);
    const boost::shared_ptr<v3d::image::Image> edited = delegate.picture(v3d::editor::render::Delegate::Channel::Beauty);
    BOOST_REQUIRE(edited);

    // the render ends where a render of the edited scene from nothing does
    v3d::editor::render::MoyaDelegate fresh(boost::make_shared<v3d::log::Logger>());
    fresh.render(scene, view, settings);
    BOOST_REQUIRE(settle(fresh).state == v3d::editor::render::Delegate::State::Finished);
    BOOST_CHECK(same(*edited, *fresh.picture(v3d::editor::render::Delegate::Channel::Beauty)));
}

// a stop keeps the latest picture, which holds what was sampled before it
BOOST_FIXTURE_TEST_CASE(delegate_cancel_test, Cube) {
    v3d::editor::render::MoyaDelegate delegate(boost::make_shared<v3d::log::Logger>());
    settings.size = glm::uvec2(128, 128);
    settings.samples = 8;
    delegate.render(scene, view, settings);
    BOOST_REQUIRE(pictured(delegate, 0));
    delegate.cancel();
    const v3d::editor::render::Delegate::Status status = delegate.status();
    BOOST_CHECK(status.state == v3d::editor::render::Delegate::State::Stopped);
    BOOST_CHECK_LT(status.samples, status.total);
    BOOST_CHECK_LT(status.done, 1.0F);
    const boost::shared_ptr<v3d::image::Image> stopped = delegate.picture(v3d::editor::render::Delegate::Channel::Beauty);
    BOOST_REQUIRE(stopped);
    BOOST_CHECK_EQUAL(stopped->width(), 128U);

    // nothing more arrives once a render has stopped, and an edit starts it again
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    BOOST_CHECK(delegate.picture(v3d::editor::render::Delegate::Channel::Beauty) == stopped);
    settings.samples = 1;
    BOOST_CHECK(delegate.update(scene, view, settings));
    BOOST_CHECK(settle(delegate).state == v3d::editor::render::Delegate::State::Finished);
    BOOST_CHECK(delegate.picture(v3d::editor::render::Delegate::Channel::Beauty) != stopped);
}

// a render reports the samples its pictures hold over those it takes, and ends at 1
BOOST_FIXTURE_TEST_CASE(delegate_reports_its_progress_by_samples_test, Cube) {
    v3d::editor::render::MoyaDelegate delegate(boost::make_shared<v3d::log::Logger>());
    settings.size = glm::uvec2(128, 128);
    settings.samples = 8;
    delegate.render(scene, view, settings);
    std::vector<float> seen;
    constexpr int tries = 60000;
    for (int attempt = 0; attempt < tries && delegate.status().state == v3d::editor::render::Delegate::State::Rendering; attempt++) {
        const float done = delegate.status().done;
        if (seen.empty() || seen.back() != done) {
            seen.push_back(done);
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    const v3d::editor::render::Delegate::Status status = settle(delegate);
    BOOST_REQUIRE(status.state == v3d::editor::render::Delegate::State::Finished);
    BOOST_CHECK_EQUAL(status.done, 1.0F);
    BOOST_CHECK_EQUAL(status.samples, 64U);
    BOOST_CHECK_EQUAL(status.total, 64U);
    // what the polling saw only grows, and some of it was part way
    bool partway = false;
    for (std::size_t each = 0; each < seen.size(); each++) {
        BOOST_CHECK(each == 0 || seen[each] > seen[each - 1]);
        partway = partway || (seen[each] > 0.0F && seen[each] < 1.0F);
    }
    BOOST_CHECK(partway);
}

// the picture the editor renders is the same, byte for byte, as moya.exe's render of the
// scene's RIB export, and so is the picture after an edit
BOOST_FIXTURE_TEST_CASE(delegate_picture_is_moyas_render_of_the_export_test, Cube) {
    const boost::shared_ptr<v3d::log::Logger> logger = boost::make_shared<v3d::log::Logger>();
    const Scratch scratch("export");
    scene.timeline({ .start = 1, .end = 1, .frame = 1 });
    settings.samples = 2;
    v3d::editor::render::MoyaDelegate delegate(logger);
    delegate.render(scene, view, settings);
    BOOST_REQUIRE(settle(delegate).state == v3d::editor::render::Delegate::State::Finished);
    const boost::shared_ptr<v3d::image::Image> rendered = delegate.picture(v3d::editor::render::Delegate::Channel::Beauty);
    const boost::shared_ptr<v3d::image::Image> written = exported(logger, scene, view, settings, scratch.path() / "first");
    BOOST_REQUIRE(written);
    BOOST_CHECK(same(*written, *rendered));

    mesh->translate(glm::vec3(0.25F, 0.0F, 0.0F));
    BOOST_REQUIRE(delegate.update(scene, view, settings));
    BOOST_REQUIRE(settle(delegate).state == v3d::editor::render::Delegate::State::Finished);
    const boost::shared_ptr<v3d::image::Image> edited = delegate.picture(v3d::editor::render::Delegate::Channel::Beauty);
    const boost::shared_ptr<v3d::image::Image> after = exported(logger, scene, view, settings, scratch.path() / "edited");
    BOOST_REQUIRE(after);
    BOOST_CHECK(same(*after, *edited));
    BOOST_CHECK(!same(*rendered, *edited));
}

/**
 * A view down +z sees +x on its left, as a right-handed world is seen, in the editor's render
 * and in moya.exe's render of the RIB export alike. A cube moved along +x has the middle of its
 * lit span left of the picture's middle.
 **/
BOOST_FIXTURE_TEST_CASE(delegate_sees_x_on_the_left_looking_down_z_test, Cube) {
    const boost::shared_ptr<v3d::log::Logger> logger = boost::make_shared<v3d::log::Logger>();
    const Scratch scratch("side");
    scene.timeline({ .start = 1, .end = 1, .frame = 1 });
    mesh->translate(glm::vec3(0.25F, 0.0F, 0.0F));
    const auto middleOf = [](const v3d::image::Image& picture) {
        const unsigned int row = picture.height() / 2;
        unsigned int first = picture.width();
        unsigned int last = 0;
        for (unsigned int column = 0; column < picture.width(); column++) {
            if (red(picture, column, row) > 0) {
                first = std::min(first, column);
                last = column;
            }
        }
        BOOST_REQUIRE_LE(first, last);
        return (first + last) / 2U;
    };

    v3d::editor::render::MoyaDelegate delegate(logger);
    delegate.render(scene, view, settings);
    BOOST_REQUIRE(settle(delegate).state == v3d::editor::render::Delegate::State::Finished);
    const boost::shared_ptr<v3d::image::Image> rendered = delegate.picture(v3d::editor::render::Delegate::Channel::Beauty);
    BOOST_REQUIRE(rendered);
    BOOST_CHECK_LT(middleOf(*rendered), rendered->width() / 2U);

    const boost::shared_ptr<v3d::image::Image> written = exported(logger, scene, view, settings, scratch.path() / "side");
    BOOST_REQUIRE(written);
    BOOST_CHECK_LT(middleOf(*written), written->width() / 2U);
}

// a render asked of the GPU gives the bytes of moya.exe's render of the export, which asks the
// GPU too. It runs on the GPU, or on the CPU with the reason where no GPU opens
BOOST_FIXTURE_TEST_CASE(delegate_picture_on_the_gpu_is_moyas_render_of_the_export_test, Cube) {
    const boost::shared_ptr<v3d::log::Logger> logger = boost::make_shared<v3d::log::Logger>();
    const Scratch scratch("export_gpu");
    scene.timeline({ .start = 1, .end = 1, .frame = 1 });
    settings.samples = 2;
    settings.device = v3d::editor::scene::RenderSettings::Device::Gpu;
    v3d::editor::render::MoyaDelegate delegate(logger);
    delegate.render(scene, view, settings);
    const v3d::editor::render::Delegate::Status status = settle(delegate);
    BOOST_REQUIRE(status.state == v3d::editor::render::Delegate::State::Finished);
    const bool gpu = status.device.starts_with("HIP on ") || status.device.starts_with("CUDA on ");
    BOOST_TEST_MESSAGE("rendered on " << status.device << (status.unopened.empty() ? "" : ", as " + status.unopened));
    BOOST_CHECK(gpu == status.unopened.empty());
    BOOST_CHECK(gpu || status.device == "CPU");
    const boost::shared_ptr<v3d::image::Image> written = exported(logger, scene, view, settings, scratch.path());
    BOOST_REQUIRE(written);
    BOOST_CHECK(same(*written, *delegate.picture(v3d::editor::render::Delegate::Channel::Beauty)));
}

/**
 * A mesh two items share renders as two copies of it do, in the editor and in moya.exe's render
 * of the export.
 *
 * Passes before the change: a shared mesh was sent as two copies, and the case checks that
 * sending it once changes no byte of the picture.
 **/
BOOST_FIXTURE_TEST_CASE(delegate_a_shared_mesh_renders_as_two_copies_test, Cube) {
    using Channel = v3d::editor::render::Delegate::Channel;
    const boost::shared_ptr<v3d::log::Logger> logger = boost::make_shared<v3d::log::Logger>();
    const Scratch scratch("shared");
    settings.samples = 2;
    const auto rendered = [&logger, this](const v3d::editor::scene::Scene& shown) {
        v3d::editor::render::MoyaDelegate delegate(logger);
        delegate.render(shown, view, settings);
        BOOST_REQUIRE(settle(delegate).state == v3d::editor::render::Delegate::State::Finished);
        return delegate.picture(Channel::Beauty);
    };
    // the fixture's cube moved left, and a second item showing its geometry to the right
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> other = boost::make_shared<v3d::editor::scene::item::Mesh>(mesh->geometry());
    mesh->translation(glm::vec3(-1.0F, 0.0F, 0.0F));
    other->translation(glm::vec3(1.0F, 0.0F, 0.0F));
    scene.add(other);
    scene.timeline({ .start = 1, .end = 1, .frame = 1 });

    v3d::editor::scene::Scene copies;
    for (const boost::shared_ptr<v3d::editor::scene::item::Mesh>& item : { mesh, other }) {
        const boost::shared_ptr<v3d::editor::scene::item::Mesh> copy = boost::make_shared<v3d::editor::scene::item::Mesh>(v3d::brep::cube());
        copy->name(item->name());
        copy->translation(item->translation());
        copies.add(copy);
    }

    const boost::shared_ptr<v3d::image::Image> shared = rendered(scene);
    BOOST_REQUIRE(shared);
    BOOST_CHECK(same(*shared, *rendered(copies)));
    const boost::shared_ptr<v3d::image::Image> written = exported(logger, scene, view, settings, scratch.path());
    BOOST_REQUIRE(written);
    BOOST_CHECK(same(*written, *shared));

    // both are in the picture
    other->shown({ .views = true, .renders = false });
    BOOST_CHECK(!same(*shared, *rendered(scene)));
}

/**
 * A smooth cylinder renders smooth: its normals reach the render view and moya.exe's render of
 * the export alike. Across its middle row a flat one steps from face to face, and a smooth one
 * makes no step larger than the noise.
 **/
BOOST_FIXTURE_TEST_CASE(delegate_a_smooth_cylinder_renders_smooth_test, Cube) {
    const boost::shared_ptr<v3d::log::Logger> logger = boost::make_shared<v3d::log::Logger>();
    const Scratch scratch("smooth");
    const boost::shared_ptr<v3d::brep::BRep> round = v3d::brep::cylinder();
    mesh->geometry(round);
    // wide enough that each face it shows covers several pixels
    mesh->scale(glm::vec3(1.6F, 1.0F, 1.6F));
    scene.timeline({ .start = 1, .end = 1, .frame = 1 });
    settings.samples = 8;
    const auto rendered = [&logger, this]() {
        v3d::editor::render::MoyaDelegate delegate(logger);
        delegate.render(scene, view, settings);
        BOOST_REQUIRE(settle(delegate).state == v3d::editor::render::Delegate::State::Finished);
        return delegate.picture(v3d::editor::render::Delegate::Channel::Beauty);
    };
    // the steps larger than the noise between neighbouring pixels across the middle row. The
    // pixels near the silhouette are left out, since a smooth surface turns from the light there
    // too fast to tell from a step
    const auto steps = [](const v3d::image::Image& picture) {
        constexpr int noise = 12;
        constexpr unsigned int edge = 4;
        const unsigned int row = picture.height() / 2;
        unsigned int first = picture.width();
        unsigned int last = 0;
        for (unsigned int column = 0; column < picture.width(); column++) {
            if (red(picture, column, row) > 0) {
                first = std::min(first, column);
                last = column;
            }
        }
        unsigned int found = 0;
        for (unsigned int column = first + edge + 1; column + edge <= last; column++) {
            if (std::abs(red(picture, column, row) - red(picture, column - 1, row)) > noise) {
                found++;
            }
        }
        return found;
    };

    const boost::shared_ptr<v3d::image::Image> flat = rendered();
    BOOST_REQUIRE(flat);
    std::vector<v3d::brep::Index> faces(round->faceCount());
    for (v3d::brep::Index face = 0; face < round->faceCount(); face++) {
        faces[face] = face;
    }
    BOOST_REQUIRE(v3d::brep::setFlat(*round, faces, false).has_value());
    const boost::shared_ptr<v3d::image::Image> smooth = rendered();
    BOOST_REQUIRE(smooth);
    const boost::shared_ptr<v3d::image::Image> written = exported(logger, scene, view, settings, scratch.path());
    BOOST_REQUIRE(written);
    BOOST_CHECK(same(*written, *smooth));
    BOOST_TEST_MESSAGE("steps flat " << steps(*flat) << ", smooth " << steps(*smooth));
    BOOST_CHECK_GE(steps(*flat), 2U);
    BOOST_CHECK_EQUAL(steps(*smooth), 0U);
}

// a render asked of a GPU that does not open renders on the CPU, gives the CPU's picture, and
// says why. Settings that name another device start the render again on it
BOOST_FIXTURE_TEST_CASE(delegate_renders_on_the_cpu_when_no_gpu_opens_test, Cube) {
    using v3d::editor::scene::RenderSettings;
    const boost::filesystem::path missing = boost::filesystem::path("no such directory") / "moya_hip.dll";
    v3d::editor::render::MoyaDelegate delegate(boost::make_shared<v3d::log::Logger>(), v3d::moya::device::Choosing { .hip = missing });
    BOOST_CHECK(delegate.status().device.empty());
    delegate.render(scene, view, settings);
    BOOST_REQUIRE(settle(delegate).state == v3d::editor::render::Delegate::State::Finished);
    BOOST_CHECK_EQUAL(delegate.status().device, "CPU");
    BOOST_CHECK(delegate.status().unopened.empty());
    const boost::shared_ptr<v3d::image::Image> cpu = delegate.picture(v3d::editor::render::Delegate::Channel::Beauty);
    BOOST_REQUIRE(cpu);

    settings.device = RenderSettings::Device::Gpu;
    BOOST_CHECK(delegate.update(scene, view, settings));
    v3d::editor::render::Delegate::Status status = settle(delegate);
    BOOST_REQUIRE(status.state == v3d::editor::render::Delegate::State::Finished);
    BOOST_CHECK_EQUAL(status.device, "CPU");
    BOOST_CHECK_MESSAGE(status.unopened.find(missing.string()) != std::string::npos, status.unopened);
    const boost::shared_ptr<v3d::image::Image> asked = delegate.picture(v3d::editor::render::Delegate::Channel::Beauty);
    BOOST_REQUIRE(asked);
    BOOST_CHECK(asked != cpu);
    BOOST_CHECK(same(*asked, *cpu));

    settings.device = RenderSettings::Device::Cpu;
    BOOST_CHECK(delegate.update(scene, view, settings));
    status = settle(delegate);
    BOOST_REQUIRE(status.state == v3d::editor::render::Delegate::State::Finished);
    BOOST_CHECK(status.unopened.empty());
}

// a render shown in every channel gives the denoised beauty, the albedo and the normal beside the
// beauty, and the beauty's bytes are those of a render shown in none
BOOST_FIXTURE_TEST_CASE(delegate_shows_each_channel_test, Cube) {
    using Channel = v3d::editor::render::Delegate::Channel;
    settings.samples = 2;
    v3d::editor::render::MoyaDelegate delegate(boost::make_shared<v3d::log::Logger>());
    delegate.show({ .denoised = true, .guides = true });
    delegate.render(scene, view, settings);
    BOOST_REQUIRE(settle(delegate).state == v3d::editor::render::Delegate::State::Finished);
    const boost::shared_ptr<v3d::image::Image> beauty = delegate.picture(Channel::Beauty);
    BOOST_REQUIRE(beauty);
    for (const Channel channel : { Channel::Denoised, Channel::Albedo, Channel::Normal }) {
        const boost::shared_ptr<v3d::image::Image> shown = delegate.picture(channel);
        BOOST_REQUIRE(shown);
        BOOST_CHECK(shown != beauty);
        BOOST_CHECK_EQUAL(shown->width(), beauty->width());
    }
    // the albedo of the cube's matte is lit nowhere and coloured everywhere it covers, and the
    // background has none
    BOOST_CHECK_GT(red(*delegate.picture(Channel::Albedo), 32, 24), 0);
    BOOST_CHECK_EQUAL(red(*delegate.picture(Channel::Albedo), 1, 1), 0);
    BOOST_CHECK(!same(*delegate.picture(Channel::Albedo), *beauty));
    BOOST_CHECK(!same(*delegate.picture(Channel::Normal), *beauty));

    v3d::editor::render::MoyaDelegate plain(boost::make_shared<v3d::log::Logger>());
    plain.render(scene, view, settings);
    BOOST_REQUIRE(settle(plain).state == v3d::editor::render::Delegate::State::Finished);
    BOOST_CHECK(same(*plain.picture(Channel::Beauty), *beauty));
    // a render that shows no channel but the beauty gives the beauty for each
    BOOST_CHECK(plain.picture(Channel::Albedo) == plain.picture(Channel::Beauty));
    BOOST_CHECK(plain.picture(Channel::Denoised) == plain.picture(Channel::Beauty));
}

// a channel asked for once the render has finished is shown without sampling again
BOOST_FIXTURE_TEST_CASE(delegate_shows_a_channel_asked_for_after_it_finished_test, Cube) {
    using Channel = v3d::editor::render::Delegate::Channel;
    v3d::editor::render::MoyaDelegate delegate(boost::make_shared<v3d::log::Logger>());
    delegate.render(scene, view, settings);
    BOOST_REQUIRE(settle(delegate).state == v3d::editor::render::Delegate::State::Finished);
    const boost::shared_ptr<v3d::image::Image> beauty = delegate.picture(Channel::Beauty);
    BOOST_CHECK(delegate.picture(Channel::Albedo) == beauty);

    const std::uint64_t before = delegate.status().pictures;
    delegate.show({ .denoised = true, .guides = true });
    BOOST_REQUIRE(pictured(delegate, before));
    const v3d::editor::render::Delegate::Status status = settle(delegate);
    BOOST_CHECK(status.state == v3d::editor::render::Delegate::State::Finished);
    BOOST_CHECK_EQUAL(status.samples, status.total);
    BOOST_CHECK(delegate.picture(Channel::Albedo) != delegate.picture(Channel::Beauty));
    BOOST_CHECK(delegate.picture(Channel::Denoised) != delegate.picture(Channel::Beauty));
    BOOST_CHECK(same(*delegate.picture(Channel::Beauty), *beauty));

    // the same pictures asked for again make none
    const std::uint64_t after = delegate.status().pictures;
    delegate.show({ .denoised = true, .guides = true });
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    BOOST_CHECK_EQUAL(delegate.status().pictures, after);
}

// a stopped render resumed samples on, and ends on the picture of a render never stopped
BOOST_FIXTURE_TEST_CASE(delegate_resumes_a_stopped_render_test, Cube) {
    using Channel = v3d::editor::render::Delegate::Channel;
    settings.size = glm::uvec2(128, 128);
    settings.samples = 8;
    v3d::editor::render::MoyaDelegate delegate(boost::make_shared<v3d::log::Logger>());
    // nothing happens to a render that is not stopped
    delegate.resume();
    BOOST_CHECK(delegate.status().state == v3d::editor::render::Delegate::State::Idle);
    delegate.render(scene, view, settings);
    BOOST_REQUIRE(pictured(delegate, 0));
    delegate.cancel();
    BOOST_REQUIRE(delegate.status().state == v3d::editor::render::Delegate::State::Stopped);
    const std::uint32_t stopped = delegate.status().samples;
    BOOST_CHECK_LT(stopped, delegate.status().total);

    delegate.resume();
    const v3d::editor::render::Delegate::Status status = settle(delegate);
    BOOST_REQUIRE(status.state == v3d::editor::render::Delegate::State::Finished);
    BOOST_CHECK_EQUAL(status.samples, status.total);

    v3d::editor::render::MoyaDelegate fresh(boost::make_shared<v3d::log::Logger>());
    fresh.render(scene, view, settings);
    BOOST_REQUIRE(settle(fresh).state == v3d::editor::render::Delegate::State::Finished);
    BOOST_CHECK(same(*delegate.picture(Channel::Beauty), *fresh.picture(Channel::Beauty)));
}

};  // namespace
