/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/weight/brush/Brush.h>
#include <api/brep/weight/Edit.h>
#include <api/brep/weight/Groups.h>
#include <api/log/Logger.h>
#include <api/type/camera/Camera.h>
#include <api/type/camera/Profile.h>
#include <api/type/geometry/Ray.h>
#include <vertical3d/src/command/Command.h>
#include <vertical3d/src/command/Stack.h>
#include <vertical3d/src/command/weight/Painting.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/tool/Router.h>
#include <vertical3d/src/tool/Select.h>
#include <vertical3d/src/tool/Surface.h>
#include <vertical3d/src/tool/WeightBrush.h>
#include <vertical3d/src/view/ViewPort.h>
#include <vertical3d/src/view/weight/Cursor.h>
#include <vertical3d/src/view/weight/Shown.h>
#include <vertical3d/tests/support/Arms.h>

#include <optional>
#include <string>
#include <tuple>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/geometric.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace {

using v3d::brep::weight::brush::Brush;
using v3d::editor::command::weight::Painting;
using v3d::editor::tool::Surface;
using v3d::editor::tool::WeightBrush;
using v3d::editor::view::ViewPort;
using v3d::editor::view::weight::Cursor;

/**
 * The brush over the posed strip Arms, which is selected and shown by the group arm.L, in a view of
 * the side its faces are seen from.
 *
 * The brush is on, and gives every point within half a unit half a weight more. The strip's lower
 * right corner is modelled at (4, 0) and shown at (4, 3).
 **/
struct Bench {
    Bench() :
        scene(boost::make_shared<v3d::editor::scene::Scene>()),
        mesh(v3d::editor::test::arms(scene)),
        history(boost::make_shared<v3d::editor::command::Stack>()),
        shown(boost::make_shared<v3d::editor::view::weight::Shown>()),
        brush({ .scene = scene, .commands = history, .shown = shown, .refuse = [this](const std::string& reason) { refused.push_back(reason); } }),
        view(from(10.0F)) {
        mesh->selected(true);
        shown->group = "arm.L";
        brush.view(view);
        brush.painting({ .brush = { .kind = Brush::Kind::Add, .falloff = Brush::Falloff::Constant, .radius = 0.5F, .strength = 0.5F } });
        brush.on(true);
    }

    Bench(const Bench&) = delete;
    Bench& operator=(const Bench&) = delete;

    /** A view of the strip from a height above or below it. **/
    static boost::shared_ptr<ViewPort> from(float height) {
        v3d::type::camera::Profile profile("view");
        profile.orthographic(false);
        profile.fov(60.0F);
        profile.eye(glm::vec3(2.0F, 2.0F, height));
        profile.lookat(glm::vec3(2.0F, 2.0F, 0.0F));
        const boost::shared_ptr<ViewPort> made = boost::make_shared<ViewPort>("view", profile);
        made->resize(glm::vec4(0.0F, 0.0F, 400.0F, 400.0F));
        return made;
    }

    /** Where a place of the plane the strip lies in is on the screen. **/
    glm::vec2 screen(float x, float y) const {
        const boost::shared_ptr<v3d::type::camera::Camera> camera = view->camera();
        camera->createProjection();
        camera->createView();
        int viewport[4] = { 0, 0, 400, 400 };
        const glm::vec3 projected = camera->project(glm::vec3(x, y, 0.0F), viewport);
        return { projected.x, projected.y };
    }

    void press(float x, float y) {
        brush.button(1, true, screen(x, y));
        brush.update();
    }

    void drag(float x, float y) {
        brush.motion(screen(x, y));
        brush.update();
    }

    void release(float x, float y) {
        brush.button(1, false, screen(x, y));
    }

    /** Change the brush's settings. **/
    template <typename Change>
    void set(Change change) {
        Painting made = brush.painting();
        change(&made);
        brush.painting(made);
    }

    /** The weight, in a group, of the point modelled at a place, or -1 with no such group. **/
    float at(float x, float y, const std::string& group) const {
        const std::optional<v3d::brep::Index> place = v3d::brep::weight::groupNamed(*mesh->geometry(), group);
        return place ? v3d::brep::weight::weightOf(*mesh->geometry(), v3d::editor::test::pointAt(*mesh, glm::vec3(x, y, 0.0F)), *place) : -1.0F;
    }

    boost::shared_ptr<v3d::editor::scene::Scene> scene;
    boost::shared_ptr<v3d::editor::scene::item::Mesh> mesh;
    boost::shared_ptr<v3d::editor::command::Stack> history;
    boost::shared_ptr<v3d::editor::view::weight::Shown> shown;
    std::vector<std::string> refused;
    WeightBrush brush;
    boost::shared_ptr<ViewPort> view;
};

BOOST_AUTO_TEST_SUITE(weight_brush_test)

/**
 * A drag paints a posed mesh where it is shown, and the weights change as it moves. A point it
 * passes twice is painted once. The whole drag is one command, which undo puts back.
 **/
BOOST_FIXTURE_TEST_CASE(a_drag_paints_as_it_moves, Bench) {
    press(3.9F, 3.1F);
    BOOST_CHECK(brush.dragging());
    BOOST_CHECK_EQUAL(at(4.0F, 0.0F, "arm.L"), 0.5F);
    BOOST_CHECK_EQUAL(at(4.0F, 0.0F, "arm.R"), 0.5F);
    BOOST_CHECK_EQUAL(at(4.0F, 1.0F, "arm.L"), 0.0F);
    BOOST_CHECK_EQUAL(history->undoDepth(), 0U);
    drag(3.9F, 3.9F);
    BOOST_CHECK_EQUAL(at(4.0F, 1.0F, "arm.L"), 0.5F);
    drag(3.9F, 3.1F);
    BOOST_CHECK_EQUAL(at(4.0F, 0.0F, "arm.L"), 0.5F);
    release(3.9F, 3.1F);
    BOOST_CHECK(!brush.dragging());
    BOOST_REQUIRE_EQUAL(history->undoDepth(), 1U);
    BOOST_CHECK_EQUAL(history->undo()->name(), "paint weights");
    BOOST_CHECK_EQUAL(at(4.0F, 0.0F, "arm.L"), 0.0F);
    BOOST_CHECK_EQUAL(at(4.0F, 1.0F, "arm.L"), 0.0F);
    BOOST_REQUIRE(history->redo());
    BOOST_CHECK_EQUAL(at(4.0F, 1.0F, "arm.L"), 0.5F);
    BOOST_CHECK(refused.empty());
}

/**
 * A drag that is released before a frame is drawn paints all of its way, however far apart the
 * places the cursor was seen at are.
 **/
BOOST_FIXTURE_TEST_CASE(a_drag_within_one_frame_paints_its_way, Bench) {
    shown->group = "arm.R";
    brush.button(1, true, screen(0.05F, 0.5F));
    set([](Painting* painting) { painting->brush.radius = 0.1F; });
    release(0.05F, 0.5F);
    BOOST_CHECK_EQUAL(history->undoDepth(), 0U);

    set([](Painting* painting) { painting->brush.radius = 0.6F; });
    brush.button(1, true, screen(0.05F, 0.5F));
    release(0.95F, 0.5F);
    BOOST_CHECK_EQUAL(history->undoDepth(), 1U);
    BOOST_CHECK_EQUAL(at(0.0F, 0.0F, "arm.R"), 0.5F);
    BOOST_CHECK_EQUAL(at(1.0F, 1.0F, "arm.R"), 0.5F);
}

/**
 * A drag that leaves the mesh and comes back elsewhere paints nothing between the two places.
 **/
BOOST_FIXTURE_TEST_CASE(a_drag_off_the_mesh_paints_nothing_between, Bench) {
    shown->group = "arm.R";
    press(0.1F, 0.1F);
    drag(0.1F, -1.0F);
    BOOST_CHECK(!brush.cursor(*view).has_value());
    drag(1.9F, -1.0F);
    drag(1.9F, 1.6F);
    release(1.9F, 1.6F);
    BOOST_CHECK_EQUAL(at(0.0F, 0.0F, "arm.R"), 0.5F);
    BOOST_CHECK_EQUAL(at(2.0F, 0.0F, "arm.R"), 1.0F);
    BOOST_CHECK_EQUAL(at(1.0F, 0.0F, "arm.R"), 0.0F);
    BOOST_CHECK_EQUAL(history->undoDepth(), 1U);

    // a drag that never meets the mesh is no command
    press(1.0F, -1.0F);
    release(3.0F, -1.0F);
    BOOST_CHECK_EQUAL(history->undoDepth(), 1U);
}

/**
 * A stroke leaves a locked group's weights, and keeps a point within the limit. A lock on a group
 * the mesh does not have is passed over.
 **/
BOOST_FIXTURE_TEST_CASE(a_drag_keeps_locks_and_a_limit, Bench) {
    BOOST_REQUIRE(v3d::brep::weight::addGroup(*mesh->geometry(), "spine").has_value());
    shown->group = "spine";
    set([](Painting* painting) { painting->locked = { "arm.L", "tail" }; });
    press(2.0F, 1.6F);
    release(2.0F, 1.6F);
    BOOST_CHECK_EQUAL(at(2.0F, 0.0F, "arm.L"), 0.5F);
    BOOST_CHECK_EQUAL(at(2.0F, 0.0F, "arm.R"), 0.0F);
    BOOST_CHECK_EQUAL(at(2.0F, 0.0F, "spine"), 0.5F);
    BOOST_REQUIRE(history->undo());

    set([](Painting* painting) {
        painting->locked.clear();
        painting->limit = 1;
        painting->brush.strength = 0.9F;
    });
    press(2.0F, 1.6F);
    release(2.0F, 1.6F);
    BOOST_CHECK_EQUAL(at(2.0F, 0.0F, "arm.L"), 0.0F);
    BOOST_CHECK_EQUAL(at(2.0F, 0.0F, "arm.R"), 0.0F);
    BOOST_CHECK_EQUAL(at(2.0F, 0.0F, "spine"), 1.0F);
    BOOST_CHECK(refused.empty());
}

/**
 * A mirrored stroke paints the other side of the mesh as well, in the group of that side, as it
 * moves. The group is added when the mesh does not have it, and undo takes it out.
 **/
BOOST_FIXTURE_TEST_CASE(a_drag_is_mirrored, Bench) {
    BOOST_REQUIRE(v3d::brep::weight::addGroup(*mesh->geometry(), "hand.R").has_value());
    shown->group = "hand.R";
    set([](Painting* painting) { painting->mirror.emplace().set(glm::vec3(1.0F, 0.0F, 0.0F), 2.0F); });
    press(3.9F, 3.1F);
    BOOST_CHECK_EQUAL(at(0.0F, 0.0F, "hand.L"), 0.5F);
    drag(3.9F, 3.9F);
    BOOST_CHECK_EQUAL(at(0.0F, 1.0F, "hand.L"), 0.5F);
    release(3.9F, 3.9F);
    BOOST_CHECK_EQUAL(at(4.0F, 1.0F, "hand.R"), 0.5F);
    BOOST_REQUIRE_EQUAL(history->undoDepth(), 1U);
    BOOST_REQUIRE(history->undo());
    BOOST_CHECK_EQUAL(at(0.0F, 0.0F, "hand.L"), -1.0F);
    BOOST_CHECK_EQUAL(at(4.0F, 0.0F, "hand.R"), 0.0F);
}

/**
 * A cancelled stroke puts the weights back and is no command. One whose mesh something else changed
 * is dropped, and leaves that change. Turning the brush off records the stroke.
 **/
BOOST_FIXTURE_TEST_CASE(a_stroke_is_cancelled_or_dropped, Bench) {
    BOOST_CHECK(!brush.cancel());
    press(3.9F, 3.1F);
    BOOST_CHECK(brush.cancel());
    BOOST_CHECK(!brush.dragging());
    BOOST_CHECK_EQUAL(at(4.0F, 0.0F, "arm.L"), 0.0F);
    release(3.9F, 3.1F);
    BOOST_CHECK_EQUAL(history->undoDepth(), 0U);

    press(3.9F, 3.1F);
    BOOST_REQUIRE(v3d::brep::weight::set(*mesh->geometry(), { v3d::editor::test::pointAt(*mesh, glm::vec3(4.0F, 0.0F, 0.0F)) }, 0, 0.25F, {}).has_value());
    mesh->geometry()->touch();
    drag(3.9F, 3.9F);
    BOOST_CHECK(!brush.dragging());
    BOOST_CHECK_EQUAL(at(4.0F, 0.0F, "arm.L"), 0.25F);
    BOOST_CHECK_EQUAL(at(4.0F, 1.0F, "arm.L"), 0.0F);
    release(3.9F, 3.9F);
    BOOST_CHECK_EQUAL(history->undoDepth(), 0U);

    press(3.9F, 3.9F);
    brush.on(false);
    BOOST_CHECK_EQUAL(history->undoDepth(), 1U);
    BOOST_CHECK_EQUAL(at(4.0F, 1.0F, "arm.L"), 0.5F);
}

/**
 * The brush takes a press when it is on and one mesh is selected, wherever in the view the press
 * is. Otherwise the press is left to select.
 **/
BOOST_FIXTURE_TEST_CASE(a_press_is_taken_with_a_mesh_to_paint, Bench) {
    const boost::shared_ptr<WeightBrush> first(&brush, [](WeightBrush*) {});
    v3d::editor::tool::Router router;
    router.add(first);
    router.add(boost::make_shared<v3d::editor::tool::Select>(scene, boost::make_shared<v3d::log::Logger>()));
    router.view(view);
    const auto click = [&](const glm::vec2& position) {
        router.motion(position);
        std::ignore = router.button(true, position);
        std::ignore = router.button(false, position);
    };
    click(screen(-1.5F, 3.0F));
    BOOST_CHECK(mesh->selected());
    brush.on(false);
    click(screen(-1.5F, 3.0F));
    BOOST_CHECK(!mesh->selected());
    brush.on(true);
    BOOST_CHECK(!brush.takes(screen(0.5F, 0.5F)));
    click(screen(0.5F, 0.5F));
    BOOST_CHECK(mesh->selected());
    BOOST_CHECK(brush.takes(screen(0.5F, 0.5F)));

    const boost::shared_ptr<v3d::editor::scene::item::Mesh> other = v3d::editor::test::arms(scene);
    other->selected(true);
    BOOST_CHECK(!brush.takes(screen(0.5F, 0.5F)));
}

/**
 * A press on a mesh with no group to paint, and one whose mirror has no plane, say why.
 **/
BOOST_FIXTURE_TEST_CASE(a_stroke_that_cannot_begin_says_why, Bench) {
    shown->group = "tail";
    press(3.9F, 3.1F);
    BOOST_REQUIRE_EQUAL(refused.size(), 1U);
    BOOST_CHECK_EQUAL(refused.back(), "paint weights: Arms has several weight groups. Choose the one the views show");
    BOOST_CHECK(!brush.dragging());
    shown->group = "arm.L";
    set([](Painting* painting) { painting->mirror.emplace().set(glm::vec3(0.0F), 0.0F); });
    press(3.9F, 3.1F);
    BOOST_CHECK_EQUAL(refused.size(), 2U);
    BOOST_CHECK(!brush.dragging());
}

/**
 * The brush lies on the surface under the cursor, as wide as it reaches, in the view the cursor is
 * in alone. A view that leaves out the backs of faces has none on a back.
 **/
BOOST_FIXTURE_TEST_CASE(the_brush_lies_on_the_surface, Bench) {
    drag(0.5F, 0.5F);
    BOOST_REQUIRE(brush.cursor(*view).has_value());
    const Cursor cursor = brush.cursor(*view).value_or(Cursor{});
    BOOST_CHECK_SMALL(glm::distance(cursor.middle, glm::vec3(0.5F, 0.5F, 0.0F)), 0.02F);
    BOOST_CHECK_CLOSE(cursor.normal.z, 1.0F, 0.1F);
    BOOST_CHECK_EQUAL(cursor.radius, 0.5F);
    BOOST_CHECK_EQUAL(cursor.strength, 0.5F);
    BOOST_CHECK(!brush.cursor(*from(10.0F)).has_value());
    drag(0.5F, -1.0F);
    BOOST_CHECK(!brush.cursor(*view).has_value());

    view = from(-10.0F);
    brush.view(view);
    drag(0.5F, 0.5F);
    BOOST_CHECK(!brush.cursor(*view).has_value());
    view->display().cull = ViewPort::Cull::None;
    drag(0.5F, 0.5F);
    BOOST_CHECK(brush.cursor(*view).has_value());
    press(0.1F, 0.1F);
    release(0.1F, 0.1F);
    BOOST_CHECK_EQUAL(history->undoDepth(), 0U);
    shown->group = "arm.R";
    press(0.1F, 0.1F);
    release(0.1F, 0.1F);
    BOOST_CHECK_EQUAL(history->undoDepth(), 1U);
    brush.on(false);
    brush.update();
    BOOST_CHECK(!brush.cursor(*view).has_value());
}

/**
 * The radius grows and shrinks by the same steps, and the strength stays from 0 to 1. A radius
 * nobody chose is a part of the mesh's size, and one that was chosen stays on every mesh.
 **/
BOOST_FIXTURE_TEST_CASE(the_radius_and_strength_step, Bench) {
    brush.grow(2);
    BOOST_CHECK_CLOSE(brush.painting().brush.radius, 0.5F * WeightBrush::GROWTH * WeightBrush::GROWTH, 0.01F);
    brush.grow(-2);
    BOOST_CHECK_CLOSE(brush.painting().brush.radius, 0.5F, 0.01F);
    brush.grow(-10000);
    brush.grow(10000);
    BOOST_CHECK_CLOSE(brush.painting().brush.radius, 0.5F, 0.01F);
    brush.strengthen(3);
    BOOST_CHECK_CLOSE(brush.painting().brush.strength, 0.8F, 0.01F);
    brush.strengthen(3);
    BOOST_CHECK_EQUAL(brush.painting().brush.strength, 1.0F);
    brush.strengthen(-30);
    BOOST_CHECK_EQUAL(brush.painting().brush.strength, 0.0F);
    brush.update();
    BOOST_CHECK_CLOSE(brush.painting().brush.radius, 0.5F, 0.01F);

    // the strip is shown 4 wide and 4 high
    WeightBrush fresh({ .scene = scene, .commands = history, .shown = shown, .refuse = {} });
    fresh.view(view);
    fresh.on(true);
    fresh.update();
    BOOST_CHECK_CLOSE(fresh.painting().brush.radius, 4.0F * WeightBrush::SHARE, 0.01F);

    // a radius chosen by name stays, even the one the brush had
    WeightBrush named({ .scene = scene, .commands = history, .shown = shown, .refuse = {} });
    const float first = named.painting().brush.radius;
    named.painting(named.painting(), true);
    named.view(view);
    named.on(true);
    named.update();
    BOOST_CHECK_EQUAL(named.painting().brush.radius, first);
}

/**
 * A surface gives the nearest place a ray meets, with a normal out of the mesh, even when the mesh
 * is placed as its mirror image. It passes through the backs of faces when told to.
 **/
BOOST_FIXTURE_TEST_CASE(a_surface_is_met_from_its_front, Bench) {
    for (const float side : { 1.0F, -1.0F }) {
        const Surface surface(*mesh->geometry(), glm::scale(glm::mat4(1.0F), glm::vec3(side, 1.0F, 1.0F)));
        BOOST_CHECK_EQUAL(surface.size(), 4.0F);
        const v3d::type::geometry::Ray front({ .origin = glm::vec3(side * 0.5F, 0.25F, 3.0F), .direction = glm::vec3(0.0F, 0.0F, -1.0F) });
        BOOST_REQUIRE(surface.under(front, true).has_value());
        const Surface::Place met = surface.under(front, true).value_or(Surface::Place{});
        BOOST_CHECK_SMALL(glm::distance(met.point, glm::vec3(side * 0.5F, 0.25F, 0.0F)), 1.0e-5F);
        BOOST_CHECK_CLOSE(met.normal.z, 1.0F, 0.001F);
        const v3d::type::geometry::Ray back({ .origin = glm::vec3(side * 0.5F, 0.25F, -3.0F), .direction = glm::vec3(0.0F, 0.0F, 1.0F) });
        BOOST_CHECK(!surface.under(back, true).has_value());
        BOOST_CHECK(surface.under(back, false).has_value());
    }
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
