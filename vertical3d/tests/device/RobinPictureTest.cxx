/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/image/Image.h>
#include <api/log/Logger.h>
#include <api/render/realtime/frame/Frame.h>
#include <api/render/realtime/frame/Pass.h>
#include <api/render/realtime/frame/RenderTarget.h>
#include <api/render/tests/device/support/Headless.h>
#include <api/type/camera/Camera.h>
#include <api/type/camera/Profile.h>
#include <vertical3d/src/command/figure/Regions.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/document/Outcome.h>
#include <vertical3d/src/HeadlessRun.h>
#include <vertical3d/src/render/Process.h>
#include <vertical3d/src/scene/image/File.h>
#include <vertical3d/src/scene/image/Frame.h>
#include <vertical3d/src/scene/image/Layer.h>
#include <vertical3d/src/scene/image/Part.h>
#include <vertical3d/src/scene/item/CreateItem.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/store/Paths.h>
#include <vertical3d/src/store/Project.h>
#include <vertical3d/src/view/figure/Figures.h>
#include <vertical3d/src/view/figure/Pass.h>
#include <vertical3d/tests/support/figure/Painted.h>

#include <algorithm>
#include <stop_token>
#include <string>
#include <tuple>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/system/error_code.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

namespace {

namespace figure = v3d::editor::command::figure;
namespace flat = v3d::editor::scene::item::flat;
namespace image = v3d::editor::scene::image;
using v3d::editor::document::Document;
using v3d::editor::test::Painted;
using v3d::render::realtime::frame::RenderTarget;

const VkFormat colourFormat = VK_FORMAT_R8G8B8A8_UNORM;

/** How many pixels the canvas has a side, and how many of them the example has make a unit. **/
constexpr unsigned int SIDE = 200;
constexpr float PIXELS_PER_UNIT = 50.0F;

/**
 * A project directory with the files the robin example reads.
 **/
struct Nest final {
    Nest() : project(boost::filesystem::temp_directory_path() / boost::filesystem::unique_path("v3d_robin_%%%%-%%%%-%%%%")) {
        boost::filesystem::create_directories(project);
        boost::filesystem::copy(boost::filesystem::path(V3D_EXAMPLES) / "robin", project / "robin", boost::filesystem::copy_options::recursive);
    }

    ~Nest() {
        boost::system::error_code error;
        boost::filesystem::remove_all(project, error);
    }

    Nest(const Nest&) = delete;
    Nest& operator=(const Nest&) = delete;

    boost::filesystem::path project;
};

/**
 * A view of a scene on white paper, with the canvas of the example's painting edge to edge.
 * @param project the directory that holds the figure's images
 * @param name the picture's file in data_out/
 **/
boost::shared_ptr<v3d::image::Image> seen(const Document& document, const boost::filesystem::path& project, const std::string& name) {
    v3d::test::Headless headless(colourFormat, SIDE, SIDE);
    v3d::editor::view::figure::Figures figures([&project](const std::string& path) { return v3d::editor::store::fileOf(path, project); },
        [](const std::string& message) { BOOST_ERROR(message); });
    v3d::editor::view::figure::Pass parts(headless.context, [](const std::string& message) { BOOST_ERROR(message); });
    const boost::shared_ptr<RenderTarget> target = boost::make_shared<RenderTarget>(*headless.context,
        RenderTarget::Spec{ .width = SIDE, .height = SIDE, .colour = colourFormat, .depth = true });
    v3d::type::camera::Profile profile = Painted::view();
    profile.orthoZoom(static_cast<float>(SIDE) / PIXELS_PER_UNIT / 2.0F);
    profile.size(glm::uvec2(SIDE, SIDE));
    v3d::type::camera::Camera camera(v3d::editor::scene::item::rightHanded(profile));
    camera.createProjection();
    camera.createView();
    v3d::render::realtime::frame::Frame frame;
    const boost::shared_ptr<v3d::render::realtime::frame::Pass> pass = frame.pass("view");
    pass->target(target);
    pass->clearColour(glm::vec4(1.0F));
    pass->depth(true);
    pass->camera(camera.view(), camera.projection());
    parts.submit(&figures, *document.scene(), camera, pass.get());
    const boost::shared_ptr<v3d::image::Image> picture = headless.picture(frame, *target, "data_out/" + name);
    BOOST_REQUIRE(picture);
    BOOST_CHECK(headless.silent());
    return picture;
}

BOOST_AUTO_TEST_SUITE(robin_picture_test)

/**
 * The figure that the example's painting makes looks as its merged picture does, soft edges too.
 **/
BOOST_AUTO_TEST_CASE(the_robin_looks_as_it_is_painted) {
    const Nest nest;
    Document document(boost::make_shared<v3d::log::Logger>(), nest.project);
    const v3d::editor::document::Outcome made = document.createFigureFrom("robin/robin.psd", "Robin", PIXELS_PER_UNIT);
    BOOST_REQUIRE_MESSAGE(made.has_value(), (made ? std::string() : made.error().reason));
    Painted::alike(*seen(document, nest.project, "robin_painted.png"), *Painted::mergedOf(nest.project / "robin" / "robin.psd", SIDE), 2);
}

/**
 * The example rigs, poses and keys the robin and reads its painting again. On the frame that keys
 * the pose it is painted in, with the breast put back where it was painted, the figure looks as the
 * merged picture of the painted over file does.
 **/
BOOST_AUTO_TEST_CASE(the_robin_read_again_looks_as_it_is_painted_over) {
    const Nest nest;
    const std::stop_source never;
    const boost::filesystem::path script = boost::filesystem::path(V3D_EXAMPLES) / "robin.ts";
    BOOST_REQUIRE_EQUAL(v3d::editor::render::runProgram(boost::filesystem::path(V3D_HEADLESS),
        { "--script", script.string(), std::string(v3d::editor::HeadlessRun::PROJECT), nest.project.string() }, never.get_token()), 0);
    Document document(boost::make_shared<v3d::log::Logger>(), nest.project);
    BOOST_REQUIRE(document.open(nest.project / v3d::editor::store::Project::MANIFEST).has_value());
    document.scene()->frame(9);
    std::ignore = seen(document, nest.project, "robin_posed.png");

    document.scene()->frame(1);
    const boost::shared_ptr<flat::Figure> robin = v3d::editor::scene::item::as<flat::Figure>(document.scene()->named("Robin"));
    BOOST_REQUIRE(robin);
    const std::vector<image::Part>& painted = document.scene()->images().front()->parts;
    const auto breast = std::ranges::find(painted, "Breast", &image::Part::name);
    BOOST_REQUIRE(breast != painted.end());
    const image::Frame frame = breast->layer.value_or(image::Layer()).frame;
    // the middle of its layer, from the middle of the canvas and then from the joint Hips
    const glm::vec2 middle = (glm::vec2(frame.corner) + (glm::vec2(frame.size) / 2.0F) - glm::vec2(static_cast<float>(SIDE) / 2.0F)) / PIXELS_PER_UNIT;
    const glm::vec2 place = glm::vec2(middle.x, -middle.y) - glm::vec2(0.0F, -0.9F);
    BOOST_REQUIRE(document.figure(figure::placeRegion({ .scene = document.scene(), .figure = robin, .slot = "Breast", .region = "Breast" },
        { .translation = place })).has_value());
    Painted::alike(*seen(document, nest.project, "robin_repainted.png"), *Painted::mergedOf(nest.project / "robin" / "robin_repainted.psd", SIDE), 2);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
