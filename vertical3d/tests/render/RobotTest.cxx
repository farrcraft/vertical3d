/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/log/Logger.h>
#include <api/material/Material.h>
#include <api/material/tests/Required.h>
#include <api/material/Texture.h>
#include <api/type/Failure.h>
#include <api/type/camera/Profile.h>
#include <moya/libmoya/film/Compare.h>
#include <moya/libmoya/film/Snapshot.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/render/Batch.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/tests/support/Headless.h>
#include <vertical3d/tests/support/render/Framed.h>

#include <expected>
#include <map>
#include <optional>
#include <string>
#include <variant>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>

namespace {

namespace film = v3d::moya::film;
namespace render = v3d::editor::render;
using v3d::editor::test::ALLOWED;
using v3d::editor::test::checkAlike;
using v3d::editor::test::Framed;
using v3d::editor::test::meansApart;
using v3d::editor::test::renderedBy;
using v3d::editor::test::renderedRib;

/** The frame the cases render, on which the camera is closest to the robot. **/
constexpr int FRAME = 49;

/** The frame where the antenna leans furthest and the face is most changed. **/
constexpr int BENT = 13;

/**
 * The robot example as a script builds it and a project holds it, ready to render from its camera.
 **/
struct Robot {
    explicit Robot(const std::string& name, int frame = FRAME) :
        scratch("render_" + name),
        framed(built(scratch), "robot", frame) {
    }

    /** Run the example, and return the directory of the project it saved. **/
    static boost::filesystem::path built(const v3d::editor::headless::Scratch& into) {
        const v3d::editor::headless::Ran ran = v3d::editor::headless::robotIn(into.project());
        BOOST_REQUIRE_MESSAGE(ran.succeeded, ran.printed);
        return into.project();
    }

    v3d::editor::headless::Scratch scratch;
    Framed framed;
};

BOOST_AUTO_TEST_SUITE(robot_test)

/**
 * The robot renders from the editor's scene as it does from its RIB export. Leaving out any one
 * map of its texture set changes the picture by more than those two may differ, so every map
 * reaches the render.
 **/
BOOST_AUTO_TEST_CASE(the_robot_renders_from_the_editor_with_every_map) {
    const Robot robot("maps");
    const film::Snapshot whole = robot.framed.viewed();
    checkAlike(whole, renderedRib(robot.framed.rib()));

    const boost::shared_ptr<const v3d::material::Material> set = robot.framed.document()->scene()->materialNamed("Robot");
    BOOST_REQUIRE(set);
    std::vector<std::string> maps;
    for (const auto& [input, fed] : v3d::material::test::required(set->surface).inputs) {
        if (std::holds_alternative<v3d::material::Texture>(fed)) {
            maps.push_back(input);
        }
    }
    BOOST_TEST(maps == (std::vector<std::string>{ "base_color", "base_metalness", "emission_color", "geometry_normal", "specular_roughness" }),
        boost::test_tools::per_element());
    for (const std::string& map : maps) {
        BOOST_TEST_CONTEXT("without " << map) {
            BOOST_REQUIRE(robot.framed.document()->setMaterialInput(set->id, { .input = map }, std::nullopt).has_value());
            const film::Snapshot without = robot.framed.viewed();
            const film::Furthest furthest = film::furthest(whole, without);
            BOOST_TEST_MESSAGE("without " << map << " a pixel lies " << furthest.sigmas << " errors away, and the picture " << meansApart(whole, without));
            BOOST_TEST(furthest.sigmas > ALLOWED);
            BOOST_REQUIRE(robot.framed.document()->setMaterialInput(set->id, { .input = map }, v3d::material::test::required(set->surface).inputs.at(map)).has_value());
        }
    }
}

/**
 * moya.exe renders the robot's USD export, through the Hydra delegate, as it renders the RIB
 * export of the same frame.
 **/
BOOST_AUTO_TEST_CASE(the_robot_renders_alike_through_its_usd_and_rib_exports) {
    const Robot robot("exports");
    checkAlike(robot.framed.staged(), renderedBy(robot.framed.rib()));
}

/**
 * The robot's bent antenna and its changed face reach every render. The frame where both are
 * furthest from rest renders alike in the editor's view, from the file a batch writes of it, and
 * from the USD export. With its deformers off, the robot renders apart from all of them.
 **/
BOOST_AUTO_TEST_CASE(the_bent_robot_renders_alike_in_a_view_a_batch_and_usd) {
    const Robot robot("bent", BENT);
    v3d::editor::scene::Scene& scene = *robot.framed.document()->scene();
    const film::Snapshot seen = robot.framed.viewed();

    scene.timeline({ .start = BENT, .end = BENT, .frame = BENT });
    render::Batch batch(boost::make_shared<v3d::log::Logger>(), boost::filesystem::path(V3D_MOYA));
    const std::expected<std::vector<render::Batch::Job>, v3d::type::Failure> jobs =
        batch.start(&scene, v3d::type::camera::Profile("view"), scene.renderSettings(), robot.scratch.project() / "renders");
    BOOST_REQUIRE(jobs.has_value());
    BOOST_REQUIRE_EQUAL(jobs->size(), 1U);
    const render::Batch::Status status = batch.wait();
    BOOST_CHECK_EQUAL(status.done, 1U);
    BOOST_CHECK_EQUAL(status.failed, 0U);
    BOOST_CHECK(boost::filesystem::exists(jobs->front().picture));
    const film::Snapshot batched = renderedRib(jobs->front().rib);
    checkAlike(seen, batched);
    checkAlike(robot.framed.staged(), batched);

    for (const char* const name : { "Head", "Antenna", "Tip" }) {
        const boost::shared_ptr<v3d::editor::scene::item::Mesh> mesh = v3d::editor::scene::item::as<v3d::editor::scene::item::Mesh>(scene.named(name));
        BOOST_REQUIRE_MESSAGE(mesh, name);
        BOOST_REQUIRE(scene.deformers(mesh->id(), {}));
    }
    const film::Furthest furthest = film::furthest(seen, robot.framed.viewed());
    BOOST_TEST_MESSAGE("without its deformers a pixel lies " << furthest.sigmas << " errors away");
    BOOST_TEST(furthest.sigmas > ALLOWED);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
