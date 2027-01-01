/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Curve.h>
#include <api/log/Logger.h>
#include <api/render/realtime/canvas/Line.h>
#include <api/type/camera/Camera.h>
#include <api/type/camera/Profile.h>
#include <vertical3d/src/command/Command.h>
#include <vertical3d/src/command/Stack.h>
#include <vertical3d/src/scene/item/Components.h>
#include <vertical3d/src/scene/item/lattice/Cage.h>
#include <vertical3d/src/scene/item/lattice/Lattice.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/selection/SelectMask.h>
#include <vertical3d/src/tool/Picker.h>
#include <vertical3d/src/tool/Transform.h>
#include <vertical3d/src/view/ViewPort.h>
#include <vertical3d/src/view/WireframeVisitor.h>

#include <algorithm>
#include <cstddef>
#include <utility>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace {

using v3d::editor::scene::item::Component;
using v3d::editor::scene::item::lattice::Cage;
using v3d::editor::scene::item::lattice::Interpolation;
using v3d::editor::scene::item::lattice::Lattice;
using v3d::editor::selection::SelectMask;
using v3d::editor::tool::Picker;
using v3d::editor::tool::Transform;
using v3d::editor::view::ViewPort;
using v3d::editor::view::WireframeVisitor;
using v3d::render::realtime::canvas::Line;

/**
 * A selected lattice of two points along each axis, at half size, in a square front view four
 * hundred pixels on a side, where a world unit is two hundred pixels. Its last point, number 7, is
 * the right top one toward the eye, and number 3 is behind it.
 **/
struct Bench {
    Bench() {
        v3d::type::camera::Profile profile("front");
        profile.eye(glm::vec3(0.0F, 0.0F, 1.0F));
        profile.lookat(glm::vec3(0.0F));
        view = boost::make_shared<ViewPort>("front", profile);
        view->resize(glm::vec4(0.0F, 0.0F, 400.0F, 400.0F));
        lattice->cage(Cage({ 2, 2, 2 }, Interpolation::Trilinear));
        lattice->scale(glm::vec3(0.5F));
        lattice->selected(true);
        scene->add(lattice);
        transform.view(view);
        transform.commands(history);
        transform.mask(SelectMask::Vertex);
        transform.mode(Transform::Mode::Translate);
    }

    glm::vec2 screen(const glm::vec3& point) const {
        const boost::shared_ptr<v3d::type::camera::Camera> camera = view->camera();
        camera->createProjection();
        camera->createView();
        int viewport[4] = { 0, 0, 400, 400 };
        const glm::vec3 projected = camera->project(point, viewport);
        return { projected.x, projected.y };
    }

    void choose(unsigned int point) const {
        scene->components().select(lattice->id(), Component::Vertex, point, true);
    }

    /** Drag the x handle of a pivot half a world unit to the right. **/
    void drag(const glm::vec3& pivot) {
        const glm::vec2 handle = screen(pivot) + glm::vec2(45.0F, 0.0F);
        transform.button(1, true, handle);
        BOOST_REQUIRE(transform.dragging());
        transform.motion(handle + glm::vec2(50.0F, 0.0F));
        transform.motion(handle + glm::vec2(100.0F, 0.0F));
        transform.button(1, false, handle + glm::vec2(100.0F, 0.0F));
    }

    /** How many line vertices the lattice is drawn with, and how many are in one colour. **/
    std::pair<std::size_t, std::size_t> drawn(const glm::vec4& colour, bool controls = true) const {
        Line canvas;
        ViewPort::Visible visible;
        visible.controls = controls;
        WireframeVisitor wireframe(&canvas, visible, &scene->components());
        scene->accept(&wireframe);
        const auto coloured = std::ranges::count_if(canvas.vertices(), [&colour](const Line::Vertex& vertex) { return vertex.colour == colour; });
        return { canvas.vertices().size(), static_cast<std::size_t>(coloured) };
    }

    boost::shared_ptr<v3d::editor::scene::Scene> scene = boost::make_shared<v3d::editor::scene::Scene>();
    boost::shared_ptr<Lattice> lattice = boost::make_shared<Lattice>();
    boost::shared_ptr<v3d::editor::command::Stack> history = boost::make_shared<v3d::editor::command::Stack>();
    boost::shared_ptr<ViewPort> view;
    Transform transform{ scene, boost::shared_ptr<v3d::log::Logger>() };
};

BOOST_AUTO_TEST_SUITE(tool_lattice_test)

/**
 * A lattice is drawn as the lines between its points, and a box stands at each point while it is
 * selected, those of the selected points in the selection's colour.
 **/
BOOST_FIXTURE_TEST_CASE(a_lattice_is_drawn_with_its_points, Bench) {
    constexpr std::size_t GRID = 24;    // the twelve lines of one cell
    constexpr std::size_t BOX = 24;     // the twelve edges of a box
    BOOST_CHECK_EQUAL(drawn(WireframeVisitor::selection, false).first, GRID);
    const std::size_t plain = drawn(WireframeVisitor::selection).second;
    BOOST_CHECK_EQUAL(drawn(WireframeVisitor::selection).first, GRID + (8 * BOX));
    choose(7);
    BOOST_CHECK_EQUAL(drawn(WireframeVisitor::selection).second, plain + BOX);
    lattice->selected(false);
    BOOST_CHECK_EQUAL(drawn(WireframeVisitor::selection).first, GRID);
}

/**
 * A click on a line of the grid finds the lattice under the object mask. Under the Vertex mask one
 * finds the nearest point of a selected lattice, where the evaluation shows it. A rectangle finds
 * every point in it.
 **/
BOOST_FIXTURE_TEST_CASE(a_click_finds_a_lattice_and_its_points, Bench) {
    Picker picker;
    const Picker::Hit whole = picker.pick(*scene, *view, screen({ 0.1F, 0.25F, 0.0F }), SelectMask::Object);
    BOOST_CHECK(whole.valid);
    BOOST_CHECK_EQUAL(whole.item, lattice->id());
    BOOST_CHECK(!picker.pick(*scene, *view, screen({ 0.1F, 0.1F, 0.0F }), SelectMask::Object).valid);

    const Picker::Hit point = picker.pick(*scene, *view, screen({ 0.25F, 0.25F, 0.0F }), SelectMask::Vertex);
    BOOST_REQUIRE(point.valid);
    BOOST_CHECK_EQUAL(point.item, lattice->id());
    BOOST_CHECK_EQUAL(point.component, 7U);
    BOOST_CHECK_EQUAL(picker.inside(*scene, *view, screen({ 0.2F, 0.2F, 0.0F }), screen({ 0.3F, 0.3F, 0.0F }), SelectMask::Vertex).size(), 2U);

    v3d::animation::Curve curve;
    curve.set(1.0F, 1.0F);
    BOOST_REQUIRE(scene->curve(lattice->id(), "point.7.x", curve));
    BOOST_CHECK_EQUAL(picker.pick(*scene, *view, screen({ 0.75F, 0.25F, 0.0F }), SelectMask::Vertex).component, 7U);
    BOOST_CHECK_EQUAL(picker.pick(*scene, *view, screen({ 0.25F, 0.25F, 0.0F }), SelectMask::Vertex).component, 3U);

    lattice->selected(false);
    BOOST_CHECK(!picker.pick(*scene, *view, screen({ 0.75F, 0.25F, 0.0F }), SelectMask::Vertex).valid);
}

/**
 * A drag moves the selected points alone, through the lattice's own placement, as one change. A
 * press that moves nothing is none.
 **/
BOOST_FIXTURE_TEST_CASE(a_drag_moves_the_selected_points, Bench) {
    choose(7);
    drag({ 0.25F, 0.25F, 0.25F });
    BOOST_CHECK_EQUAL(history->undoDepth(), 1U);
    // half a world unit is a whole one in a lattice of half size
    BOOST_CHECK_CLOSE(lattice->cage().offset(7).x, 1.0F, 0.5F);
    BOOST_CHECK_EQUAL(lattice->cage().offset(7).y, 0.0F);
    BOOST_CHECK(lattice->cage().offset(3) == glm::vec3(0.0F));
    BOOST_CHECK(scene->curves(lattice->id()).empty());
    const Cage moved = lattice->cage();
    BOOST_CHECK_EQUAL(history->undo()->name(), "translate");
    BOOST_CHECK(lattice->cage().resting());
    history->redo();
    BOOST_CHECK(lattice->cage() == moved);

    const glm::vec2 handle = screen({ 0.75F, 0.25F, 0.25F }) + glm::vec2(45.0F, 0.0F);
    transform.button(1, true, handle);
    BOOST_CHECK(transform.dragging());
    transform.button(1, false, handle);
    BOOST_CHECK_EQUAL(history->undoDepth(), 1U);
    BOOST_CHECK(lattice->cage() == moved);
}

/**
 * With auto key on, a drag keys the numbers it moved at the current frame, in the same change, and
 * starts from where the curves show the points.
 **/
BOOST_FIXTURE_TEST_CASE(auto_key_keys_what_a_drag_moved, Bench) {
    scene->timeline({ .frame = 1, .autoKey = true });
    choose(7);
    drag({ 0.25F, 0.25F, 0.25F });
    BOOST_REQUIRE_EQUAL(scene->curves(lattice->id()).size(), 1U);
    BOOST_CHECK_CLOSE(scene->curves(lattice->id()).at("point.7.x").keys()[0].value, 1.0F, 0.5F);

    scene->timeline({ .frame = 12, .autoKey = true });
    drag({ 0.75F, 0.25F, 0.25F });
    const v3d::editor::scene::Curves curves = scene->curves(lattice->id());
    BOOST_REQUIRE_EQUAL(curves.size(), 1U);
    BOOST_REQUIRE_EQUAL(curves.at("point.7.x").keys().size(), 2U);
    BOOST_CHECK_EQUAL(curves.at("point.7.x").keys()[1].frame, 12.0F);
    BOOST_CHECK_CLOSE(curves.at("point.7.x").keys()[1].value, 2.0F, 0.5F);
    history->undo();
    BOOST_CHECK_EQUAL(scene->curves(lattice->id()).at("point.7.x").keys().size(), 1U);
    history->undo();
    BOOST_CHECK(scene->curves(lattice->id()).empty());
    BOOST_CHECK(lattice->cage().resting());
}

/**
 * A drag that ends exactly at the number the lattice holds has moved the point from where a curve
 * showed it, and is keyed. With auto key off nothing is left of it, and neither is anything of a
 * press with no drag, so neither is a step to undo.
 **/
BOOST_FIXTURE_TEST_CASE(a_drag_to_where_a_point_was_held_is_keyed, Bench) {
    v3d::animation::Curve curve;
    curve.set(1.0F, 1.0F);
    BOOST_REQUIRE(scene->curve(lattice->id(), "point.7.x", curve));
    const auto autoKey = [this](bool on) {
        scene->timeline({ .frame = 12, .autoKey = on });
        scene->frame(12);
    };
    autoKey(false);
    choose(7);
    drag({ 0.75F, 0.25F, 0.25F });
    BOOST_REQUIRE_EQUAL(history->undoDepth(), 1U);
    const Cage end = lattice->cage();
    history->undo();
    lattice->cage(end);

    autoKey(false);
    drag({ 0.75F, 0.25F, 0.25F });
    BOOST_CHECK_EQUAL(history->undoDepth(), 0U);

    autoKey(true);
    const glm::vec2 handle = screen({ 0.75F, 0.25F, 0.25F }) + glm::vec2(45.0F, 0.0F);
    transform.button(1, true, handle);
    BOOST_CHECK(transform.dragging());
    transform.button(1, false, handle);
    BOOST_CHECK_EQUAL(history->undoDepth(), 0U);
    BOOST_CHECK(lattice->cage() == end);

    drag({ 0.75F, 0.25F, 0.25F });
    BOOST_CHECK_EQUAL(history->undoDepth(), 1U);
    const v3d::editor::scene::Curves curves = scene->curves(lattice->id());
    BOOST_CHECK_EQUAL(curves.size(), 1U);
    BOOST_REQUIRE_EQUAL(curves.at("point.7.x").keys().size(), 2U);
    BOOST_CHECK_CLOSE(curves.at("point.7.x").keys()[1].value, 2.0F, 0.5F);
    BOOST_CHECK(lattice->cage() == end);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
