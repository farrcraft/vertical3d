/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/render/realtime/canvas/Canvas.h>
#include <api/render/realtime/canvas/Line.h>
#include <api/type/camera/Profile.h>
#include <api/ui/paint/Type.h>
#include <api/ui/tests/support/Typeset.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/scene/Units.h>
#include <vertical3d/src/selection/SelectMask.h>
#include <vertical3d/src/view/game/Readout.h>
#include <vertical3d/src/view/Shading.h>
#include <vertical3d/src/view/ViewPort.h>
#include <vertical3d/src/view/weight/Marks.h>
#include <vertical3d/tests/support/Arms.h>

#include <algorithm>
#include <string>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/geometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace {

using v3d::editor::scene::Length;
using v3d::editor::view::ViewPort;
namespace game = v3d::editor::view::game;

BOOST_AUTO_TEST_SUITE(game_readout_test)

/**
 * The readout names the mesh that differs most and how far, in the scene's unit, and says when
 * nothing differs, when there is no skin, and how many meshes are bound apart.
 **/
BOOST_AUTO_TEST_CASE(a_readout_says_how_far_the_skins_differ) {
    using Lines = std::vector<std::string>;
    BOOST_CHECK(game::lines({}, Length::Metre) == Lines{ "Game skins: no mesh shown has one" });
    BOOST_CHECK(game::lines({ .skins = 1 }, Length::Metre) == Lines{ "Game skins: the same as the editor's" });
    BOOST_CHECK(game::lines({ .skins = 2, .furthest = 0.012345F, .mesh = "Cat" }, Length::Centimetre) == Lines{ "Game skins: Cat is up to 0.0123 cm off" });
    const Lines apart = game::lines({ .skins = 2, .apart = 1 }, Length::Metre);
    BOOST_REQUIRE_EQUAL(apart.size(), 2U);
    BOOST_CHECK(apart[1].starts_with("1 mesh is bound apart"));
    BOOST_CHECK(game::lines({ .skins = 3, .apart = 2 }, Length::Metre)[1].starts_with("2 meshes are bound apart"));
}

/**
 * A view shows skins as the editor does until it is told to, and a rendered one always does.
 **/
BOOST_AUTO_TEST_CASE(a_view_shows_game_skins_when_told_to) {
    ViewPort view("view", v3d::type::camera::Profile("view"));
    BOOST_CHECK(!view.visible().gameSkins);
    view.show(ViewPort::SHOW_GAME_SKINS, true);
    BOOST_CHECK(view.visible().gameSkins);
    BOOST_CHECK(!view.visible().weights);
    view.display().shading = v3d::editor::view::Shading::Rendered;
    BOOST_CHECK(!view.visible().gameSkins);
}

/**
 * The readout is at the top left of a view that shows game skins, on a plate under the header. A
 * narrow view breaks it into rows that end short of the gizmo, and any other view has none.
 **/
BOOST_AUTO_TEST_CASE(a_readout_is_drawn_in_its_view) {
    std::vector<v3d::ui::typeset::Written> written;
    const v3d::ui::paint::Type type = v3d::ui::typeset::body(&written);
    const game::Look look{ .plate = glm::vec4(0.1F, 0.2F, 0.3F, 1.0F), .text = glm::vec4(1.0F), .padding = 6.0F, .radius = 0.0F,
        .top = 28.0F, .right = 90.0F };
    v3d::render::realtime::canvas::Canvas canvas;
    canvas.resize(glm::uvec2(900, 600));
    ViewPort view("view", v3d::type::camera::Profile("view"));
    view.resize(glm::vec4(100.0F, 50.0F, 700.0F, 400.0F));
    const std::vector<std::string> lines{ "Game skins: Cat is up to 0.0123 cm off" };
    game::draw(&canvas, view, lines, look, type);
    BOOST_CHECK(written.empty());
    BOOST_CHECK(canvas.vertices().empty());

    view.show(ViewPort::SHOW_GAME_SKINS, true);
    game::draw(&canvas, view, lines, look, type);
    BOOST_REQUIRE_EQUAL(written.size(), 1U);
    BOOST_CHECK_EQUAL(written.front().text, lines.front());
    float left = 900.0F;
    float top = 600.0F;
    for (const auto& vertex : canvas.vertices()) {
        if (vertex.colour == look.plate) {
            left = std::min(left, vertex.position.x);
            top = std::min(top, vertex.position.y);
        }
    }
    BOOST_CHECK_EQUAL(left, 106.0F);
    BOOST_CHECK_EQUAL(top, 84.0F);

    written.clear();
    view.resize(glm::vec4(100.0F, 50.0F, 250.0F, 400.0F));
    game::draw(&canvas, view, lines, look, type);
    BOOST_CHECK_GT(written.size(), 1U);
    BOOST_CHECK(std::ranges::all_of(written, [&type](const auto& row) { return type.width(row.text) <= 136.0F; }));
}

/**
 * A view draws the shapes of the evaluation it is given, in its wireframe and in the marks of the
 * weights.
 **/
BOOST_AUTO_TEST_CASE(a_view_draws_the_evaluation_it_is_given) {
    const boost::shared_ptr<v3d::editor::scene::Scene> scene = boost::make_shared<v3d::editor::scene::Scene>();
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> mesh = v3d::editor::test::arms(scene);
    // the geometry as it is held, whose right end is at the bind and not 3 above it
    v3d::editor::scene::evaluation::Evaluation held = scene->evaluate();
    held.shape(mesh->id(), { .geometry = mesh->geometry(), .source = { .geometry = mesh->geometry(), .item = mesh->id(), .game = true }, .revision = 1 });
    const auto highest = [](const v3d::render::realtime::canvas::Line& canvas) {
        float most = 0.0F;
        for (const auto& vertex : canvas.vertices()) {
            most = std::max(most, vertex.position.y);
        }
        return most;
    };
    ViewPort view("view", v3d::type::camera::Profile("view"));
    view.show(ViewPort::SHOW_MESH);
    v3d::render::realtime::canvas::Line canvas;
    view.draw(*scene, &canvas);
    BOOST_CHECK_CLOSE(highest(canvas), 4.0F, 1e-3F);
    view.draw(*scene, &canvas, v3d::editor::selection::SelectMask::Object, nullptr, &held);
    BOOST_CHECK_CLOSE(highest(canvas), 1.0F, 1e-3F);

    v3d::render::realtime::canvas::Line marks;
    v3d::editor::view::weight::mark(*scene, { .limit = 1 }, &marks);
    BOOST_CHECK_GT(highest(marks), 2.0F);
    marks.clear();
    v3d::editor::view::weight::mark(*scene, { .limit = 1 }, &marks, &held);
    BOOST_CHECK_LT(highest(marks), 1.5F);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
