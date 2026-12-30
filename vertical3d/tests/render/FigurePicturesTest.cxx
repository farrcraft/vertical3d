/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/image/Factory.h>
#include <api/image/Image.h>
#include <api/image/Reader.h>
#include <api/interchange/usd/Usd.h>
#include <api/log/Logger.h>
#include <api/type/camera/Camera.h>
#include <api/type/camera/Profile.h>
#include <vertical3d/src/render/Batch.h>
#include <vertical3d/src/render/Delegate.h>
#include <vertical3d/src/render/MoyaDelegate.h>
#include <vertical3d/src/render/Process.h>
#include <vertical3d/src/render/Shot.h>
#include <vertical3d/src/scene/exchange/Export.h>
#include <vertical3d/src/scene/item/Camera.h>
#include <vertical3d/src/scene/item/CreateItem.h>
#include <vertical3d/src/scene/RenderSettings.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/tests/support/figure/Fan.h>

#include <chrono>
#include <fstream>
#include <ios>
#include <stop_token>
#include <string>
#include <thread>
#include <vector>

#include <boost/filesystem/path.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace {

namespace item = v3d::editor::scene::item;
namespace render = v3d::editor::render;
using Picture = boost::shared_ptr<v3d::image::Image>;

/** The frame the pictures are of, which is the scene's. **/
constexpr int FRAME = 2;

/**
 * The figure seen from a scene camera, with a picture of it from each way there is to render one.
 **/
struct Seen : v3d::editor::test::Fan {
    explicit Seen(const std::string& name) :
        Fan(name) {
        v3d::type::camera::Profile view("view");
        view.eye(glm::vec3(0.4F, 0.3F, 6.0F));
        view.lookat(glm::vec3(0.0F, 0.1F, 0.0F));
        view.fov(32.0F);
        view.clipping(glm::vec2(0.1F, 100.0F));
        camera = item::create_camera(view, item::Camera::Projection::Perspective);
        scene.add(camera);
        settings.size = glm::uvec2(128U, 96U);
        // enough that the colours of the samples do not show in a pixel
        settings.samples = 8;
        scene.renderSettings(settings);
        // a batch renders each frame of the timeline
        scene.timeline({ .start = FRAME, .end = FRAME, .frame = FRAME });
    }

    /** What the scene's camera sees at the frame. **/
    v3d::type::camera::Profile shot() const {
        return render::shotFrom(scene.evaluate(), camera, v3d::type::camera::Profile("view"));
    }

    /** The file of an image, as an export and a batch find it. **/
    std::string located(const std::string& path) const {
        return (project / path).generic_string();
    }

    static Picture read(const boost::filesystem::path& file) {
        const v3d::image::Decoded image = v3d::image::Factory().read(file.string());
        BOOST_REQUIRE_MESSAGE(image.has_value(), file.string());
        return *image;
    }

    /** The render view's. **/
    Picture interactive() const {
        render::MoyaDelegate delegate(boost::make_shared<v3d::log::Logger>(), [held = figures](const std::string& path) { return held->images().picture(path); });
        delegate.render(scene, shot(), settings);
        constexpr std::chrono::milliseconds pause{ 10 };
        constexpr int tries = 6000;
        for (int attempt = 0; attempt < tries && delegate.status().state == render::Delegate::State::Rendering; attempt++) {
            std::this_thread::sleep_for(pause);
        }
        BOOST_REQUIRE(delegate.status().state == render::Delegate::State::Finished);
        return delegate.picture(render::Delegate::Channel::Beauty);
    }

    /** The one moya.exe makes of a batch's RIB. **/
    Picture batch() const {
        render::Batch frames(boost::make_shared<v3d::log::Logger>(), boost::filesystem::path(V3D_MOYA));
        const auto jobs = frames.start(&scene, v3d::type::camera::Profile("view"), settings, project / "renders", [this](const std::string& path) { return located(path); });
        BOOST_REQUIRE_MESSAGE(jobs.has_value(), (jobs.has_value() ? std::string() : jobs.error().describe()));
        BOOST_REQUIRE_EQUAL(jobs->size(), 1U);
        BOOST_REQUIRE_EQUAL(frames.wait().failed, 0U);
        return read(jobs->front().picture);
    }

    /** The one moya.exe makes of the USD stage, through Hydra. **/
    Picture stage() const {
        const auto exported = v3d::editor::scene::exchange::exportScene(scene, {}, [this](const std::string& path) { return located(path); });
        const auto written = v3d::interchange::usd::write(exported.scene, (project / "exported.usda").string(), 1.0, { .materialx = V3D_MATERIALX_LIBRARIES });
        BOOST_REQUIRE_MESSAGE(written.has_value(), (written ? std::string() : written.error().describe()));
        const boost::filesystem::path file = project / "figure.usda";
        std::ofstream(file.string(), std::ios::binary)
            << "#usda 1.0\n(\n    subLayers = [@./exported.usda@]\n)\ndef Scope \"Render\"\n{\n    def RenderSettings \"settings\"\n    {\n        uniform int2 resolution = ("
            << settings.size.x << ", " << settings.size.y << ")\n        int moya:samples = " << settings.samples * settings.samples << "\n    }\n}\n";
        const boost::filesystem::path made = project / "stage.png";
        const std::vector<std::string> arguments{ "--silent", "--file", file.string(), "--output", made.string(), "--frame", std::to_string(FRAME) };
        const std::stop_source never;
        BOOST_REQUIRE_EQUAL(render::runProgram(boost::filesystem::path(V3D_MOYA), arguments, never.get_token()), 0);
        return read(made);
    }

    boost::shared_ptr<item::Camera> camera;
    v3d::editor::scene::RenderSettings settings;
};

BOOST_AUTO_TEST_SUITE(figure_pictures_test)

/**
 * The interactive render, the batch from RIB and the stage through Hydra each have the part in
 * front that the views have there. FigurePassTest holds a view's own picture to the same.
 *
 * Covers the base: 52fab96f7 has all three renders. Checked by reversing the order that
 * figure::Surfaces gives the parts, which fails this case for each of the three.
 **/
BOOST_AUTO_TEST_CASE(every_render_has_the_part_in_front_that_the_views_have) {
    Seen seen("pictures");
    const v3d::type::camera::Camera camera = render::shotCamera(seen.shot(), seen.settings);
    BOOST_TEST_CONTEXT("the interactive render") {
        seen.held(*seen.interactive(), camera);
    }
    BOOST_TEST_CONTEXT("the batch") {
        seen.held(*seen.batch(), camera);
    }
    BOOST_TEST_CONTEXT("the stage") {
        seen.held(*seen.stage(), camera);
    }
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
