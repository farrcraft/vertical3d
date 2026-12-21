/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/brep/Index.h>
#include <api/brep/Primitives.h>
#include <api/curve/Bezier.h>
#include <api/curve/BezierPoint.h>
#include <api/curve/Curves.h>
#include <api/log/Logger.h>
#include <api/type/camera/Camera.h>
#include <api/type/camera/Profile.h>
#include <vertical3d/src/scene/item/Components.h>
#include <vertical3d/src/scene/item/Curve.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Light.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/selection/SelectMask.h>
#include <vertical3d/src/tool/Select.h>
#include <vertical3d/src/view/ViewPort.h>

#include <cstddef>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include <boost/test/unit_test.hpp>
#include <boost/make_shared.hpp>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace {

/**
 * Two cubes side by side, 0.75 world units either side of the middle of the front view.
 **/
struct TwoCubes {
    TwoCubes() :
        scene(boost::make_shared<v3d::editor::scene::Scene>()),
        left(boost::make_shared<v3d::editor::scene::item::Mesh>(v3d::brep::cube())),
        right(boost::make_shared<v3d::editor::scene::item::Mesh>(v3d::brep::cube())),
        leftCube(50.0F, 200.0F),
        rightCube(350.0F, 200.0F),
        nowhere(200.0F, 10.0F) {
        left->translation(glm::vec3(-0.75F, 0.0F, 0.0F));
        right->translation(glm::vec3(0.75F, 0.0F, 0.0F));
        scene->add(left);
        scene->add(right);
    }

    boost::shared_ptr<v3d::editor::scene::Scene> scene;
    boost::shared_ptr<v3d::editor::scene::item::Mesh> left;
    boost::shared_ptr<v3d::editor::scene::item::Mesh> right;
    // at two hundred pixels to the unit, the middle of each cube's front face, and a point
    // on neither cube
    glm::vec2 leftCube;
    glm::vec2 rightCube;
    glm::vec2 nowhere;
};

/**
 * Two half size cubes side by side, a quarter of the view either side of its middle. Each
 * covers fifty to a hundred and fifty pixels from the middle, and the band tests drag around
 * them from the empty space above and below.
 **/
struct TwoSmallCubes {
    TwoSmallCubes() :
        scene(boost::make_shared<v3d::editor::scene::Scene>()),
        left(boost::make_shared<v3d::editor::scene::item::Mesh>(v3d::brep::cube())),
        right(boost::make_shared<v3d::editor::scene::item::Mesh>(v3d::brep::cube())) {
        left->scale(glm::vec3(0.5F, 0.5F, 0.5F));
        right->scale(glm::vec3(0.5F, 0.5F, 0.5F));
        left->translation(glm::vec3(-0.5F, 0.0F, 0.0F));
        right->translation(glm::vec3(0.5F, 0.0F, 0.0F));
        scene->add(left);
        scene->add(right);
    }

    boost::shared_ptr<v3d::editor::scene::Scene> scene;
    boost::shared_ptr<v3d::editor::scene::item::Mesh> left;
    boost::shared_ptr<v3d::editor::scene::item::Mesh> right;
};

/**
 * The same square front view the picker's own tests use: a world unit is two hundred
 * pixels and the middle of the view is the middle of a unit primitive.
 **/
boost::shared_ptr<v3d::editor::view::ViewPort> frontView() {
    v3d::type::camera::Profile profile("front");
    // the front view looks down -z from +z, so world x runs right across it and y up it
    profile.eye(glm::vec3(0.0F, 0.0F, 1.0F));
    profile.lookat(glm::vec3(0.0F));
    boost::shared_ptr<v3d::editor::view::ViewPort> view = boost::make_shared<v3d::editor::view::ViewPort>("front", profile);
    view->resize(glm::vec4(0.0F, 0.0F, 400.0F, 400.0F));
    return view;
}

/**
 * A tool over a scene, in a front view, with no logger. A test has no use for the lines a
 * pick writes, and the tool accepts an empty logger.
 **/
boost::shared_ptr<v3d::editor::tool::Select> tool(const boost::shared_ptr<v3d::editor::scene::Scene>& scene) {
    boost::shared_ptr<v3d::editor::tool::Select> select =
        boost::make_shared<v3d::editor::tool::Select>(scene, boost::shared_ptr<v3d::log::Logger>());
    select->view(frontView());
    return select;
}

/**
 * How many components of a mesh item are selected, across all three kinds.
 **/
std::size_t selectedComponents(const v3d::editor::scene::Scene& scene, const boost::shared_ptr<v3d::editor::scene::item::Mesh>& item) {
    std::size_t count = 0;
    for (const v3d::editor::scene::item::Component kind : { v3d::editor::scene::item::Component::Vertex, v3d::editor::scene::item::Component::Edge,
        v3d::editor::scene::item::Component::Face }) {
        count += scene.components().of(item->id(), kind).size();
    }
    return count;
}

/**
 * Press on one point, move to another and release there.
 **/
void drag(v3d::editor::tool::Select* select, const glm::vec2& from, const glm::vec2& to) {
    select->button(1, true, from);
    select->motion(to);
    select->button(1, false, to);
}

BOOST_AUTO_TEST_CASE(select_tool_object_test) {
    const boost::shared_ptr<v3d::editor::scene::Scene> scene = boost::make_shared<v3d::editor::scene::Scene>();
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> cube = boost::make_shared<v3d::editor::scene::item::Mesh>(v3d::brep::cube());
    scene->add(cube);

    const boost::shared_ptr<v3d::editor::tool::Select> select = tool(scene);
    BOOST_CHECK(select->mask() == v3d::editor::selection::SelectMask::Object);

    select->button(1, true, glm::vec2(200.0F, 200.0F));
    BOOST_CHECK_EQUAL(cube->selected(), true);

    // a miss in object mode clears the selection
    select->button(1, true, glm::vec2(10.0F, 10.0F));
    BOOST_CHECK_EQUAL(cube->selected(), false);

    // the release does nothing: a drag that ended somewhere else would pick there
    select->button(1, true, glm::vec2(200.0F, 200.0F));
    select->button(1, false, glm::vec2(10.0F, 10.0F));
    BOOST_CHECK_EQUAL(cube->selected(), true);

    // neither does any other button
    select->button(2, true, glm::vec2(10.0F, 10.0F));
    BOOST_CHECK_EQUAL(cube->selected(), true);
}

BOOST_AUTO_TEST_CASE(select_tool_one_object_test) {
    const boost::shared_ptr<v3d::editor::scene::Scene> scene = boost::make_shared<v3d::editor::scene::Scene>();
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> first = boost::make_shared<v3d::editor::scene::item::Mesh>(v3d::brep::cube());
    first->translation(glm::vec3(-0.75F, 0.0F, 0.0F));
    scene->add(first);
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> second = boost::make_shared<v3d::editor::scene::item::Mesh>(v3d::brep::cube());
    second->translation(glm::vec3(0.75F, 0.0F, 0.0F));
    scene->add(second);

    const boost::shared_ptr<v3d::editor::tool::Select> select = tool(scene);

    // 0.75 world units either side of the middle, at two hundred pixels to the unit
    select->button(1, true, glm::vec2(50.0F, 200.0F));
    BOOST_CHECK_EQUAL(first->selected(), true);
    BOOST_CHECK_EQUAL(second->selected(), false);

    // one selection at a time: selecting the second deselects the first
    select->button(1, true, glm::vec2(350.0F, 200.0F));
    BOOST_CHECK_EQUAL(first->selected(), false);
    BOOST_CHECK_EQUAL(second->selected(), true);
}

BOOST_AUTO_TEST_CASE(select_tool_add_object_test) {
    const TwoCubes cubes;
    const boost::shared_ptr<v3d::editor::tool::Select> select = tool(cubes.scene);

    select->button(1, true, cubes.leftCube);
    select->adding(true);
    select->button(1, true, cubes.rightCube);
    BOOST_CHECK_EQUAL(cubes.left->selected(), true);
    BOOST_CHECK_EQUAL(cubes.right->selected(), true);

    // a miss while adding keeps the set
    select->button(1, true, cubes.nowhere);
    BOOST_CHECK_EQUAL(cubes.scene->selection().size(), 2U);

    // a second click while adding takes the object away and leaves the other
    select->button(1, true, cubes.leftCube);
    BOOST_CHECK_EQUAL(cubes.left->selected(), false);
    BOOST_CHECK_EQUAL(cubes.right->selected(), true);

    // a plain click replaces the set
    select->button(1, true, cubes.leftCube);
    select->adding(false);
    select->button(1, true, cubes.rightCube);
    BOOST_CHECK_EQUAL(cubes.left->selected(), false);
    BOOST_CHECK_EQUAL(cubes.right->selected(), true);

    // and a plain miss clears it
    select->adding(true);
    select->button(1, true, cubes.leftCube);
    select->adding(false);
    select->button(1, true, cubes.nowhere);
    BOOST_CHECK(cubes.scene->selection().empty());
}

BOOST_AUTO_TEST_CASE(select_tool_add_component_test) {
    const TwoCubes cubes;
    const boost::shared_ptr<v3d::editor::tool::Select> select = tool(cubes.scene);
    cubes.left->selected(true);
    cubes.right->selected(true);

    select->mask(v3d::editor::selection::SelectMask::Face);
    select->button(1, true, cubes.leftCube);
    select->adding(true);
    select->button(1, true, cubes.rightCube);

    // the component selection spans both objects
    BOOST_CHECK_EQUAL(selectedComponents(*cubes.scene, cubes.left), 1U);
    BOOST_CHECK_EQUAL(selectedComponents(*cubes.scene, cubes.right), 1U);

    // a miss while adding keeps the components
    select->button(1, true, cubes.nowhere);
    BOOST_CHECK_EQUAL(selectedComponents(*cubes.scene, cubes.left), 1U);
    BOOST_CHECK_EQUAL(selectedComponents(*cubes.scene, cubes.right), 1U);

    // a second click while adding takes the face away and leaves the other
    select->button(1, true, cubes.leftCube);
    BOOST_CHECK_EQUAL(selectedComponents(*cubes.scene, cubes.left), 0U);
    BOOST_CHECK_EQUAL(selectedComponents(*cubes.scene, cubes.right), 1U);

    // a plain click replaces the components in every object
    select->adding(false);
    select->button(1, true, cubes.leftCube);
    BOOST_CHECK_EQUAL(selectedComponents(*cubes.scene, cubes.left), 1U);
    BOOST_CHECK_EQUAL(selectedComponents(*cubes.scene, cubes.right), 0U);

    // a mask change clears the components in every object, and keeps both objects
    select->adding(true);
    select->button(1, true, cubes.rightCube);
    BOOST_CHECK_EQUAL(selectedComponents(*cubes.scene, cubes.right), 1U);
    select->mask(v3d::editor::selection::SelectMask::Vertex);
    BOOST_CHECK_EQUAL(selectedComponents(*cubes.scene, cubes.left), 0U);
    BOOST_CHECK_EQUAL(selectedComponents(*cubes.scene, cubes.right), 0U);
    BOOST_CHECK_EQUAL(cubes.scene->selection().size(), 2U);
}

BOOST_AUTO_TEST_CASE(select_tool_band_object_test) {
    const TwoSmallCubes cubes;
    const boost::shared_ptr<v3d::editor::tool::Select> select = tool(cubes.scene);

    // a band around both selects both
    drag(select.get(), glm::vec2(10.0F, 10.0F), glm::vec2(390.0F, 390.0F));
    BOOST_CHECK_EQUAL(cubes.left->selected(), true);
    BOOST_CHECK_EQUAL(cubes.right->selected(), true);

    // a band replaces the selection, and holds only what lies wholly inside it
    drag(select.get(), glm::vec2(390.0F, 10.0F), glm::vec2(190.0F, 390.0F));
    BOOST_CHECK_EQUAL(cubes.left->selected(), false);
    BOOST_CHECK_EQUAL(cubes.right->selected(), true);
    drag(select.get(), glm::vec2(390.0F, 10.0F), glm::vec2(100.0F, 390.0F));
    BOOST_CHECK_EQUAL(cubes.left->selected(), false);
    BOOST_CHECK_EQUAL(cubes.right->selected(), true);

    // while adding it adds, and leaves what was selected
    select->adding(true);
    drag(select.get(), glm::vec2(10.0F, 10.0F), glm::vec2(210.0F, 390.0F));
    BOOST_CHECK_EQUAL(cubes.left->selected(), true);
    BOOST_CHECK_EQUAL(cubes.right->selected(), true);

    // a band that starts on an object is not a band
    select->adding(false);
    drag(select.get(), glm::vec2(100.0F, 200.0F), glm::vec2(390.0F, 390.0F));
    BOOST_CHECK_EQUAL(cubes.left->selected(), true);
    BOOST_CHECK_EQUAL(cubes.right->selected(), false);
}

BOOST_AUTO_TEST_CASE(select_tool_band_component_test) {
    const TwoSmallCubes cubes;
    const boost::shared_ptr<v3d::editor::tool::Select> select = tool(cubes.scene);
    cubes.left->selected(true);
    select->mask(v3d::editor::selection::SelectMask::Face);

    // only the selected object's faces are found, and every one of them is inside
    drag(select.get(), glm::vec2(10.0F, 10.0F), glm::vec2(390.0F, 390.0F));
    BOOST_CHECK_EQUAL(selectedComponents(*cubes.scene, cubes.left), 6U);
    BOOST_CHECK_EQUAL(selectedComponents(*cubes.scene, cubes.right), 0U);
    BOOST_CHECK_EQUAL(cubes.right->selected(), false);

    // a band in a component mode replaces the components and keeps the objects
    cubes.right->selected(true);
    drag(select.get(), glm::vec2(390.0F, 10.0F), glm::vec2(210.0F, 390.0F));
    BOOST_CHECK_EQUAL(selectedComponents(*cubes.scene, cubes.left), 0U);
    BOOST_CHECK_EQUAL(selectedComponents(*cubes.scene, cubes.right), 6U);
    BOOST_CHECK_EQUAL(cubes.left->selected(), true);
}

BOOST_AUTO_TEST_CASE(select_tool_band_threshold_test) {
    const TwoSmallCubes cubes;
    const boost::shared_ptr<v3d::editor::tool::Select> select = tool(cubes.scene);
    cubes.left->selected(true);

    // a press on nothing is held, and a press on something is not
    select->button(1, true, glm::vec2(100.0F, 200.0F));
    BOOST_CHECK_EQUAL(select->dragging(), false);
    select->button(1, false, glm::vec2(100.0F, 200.0F));
    select->button(1, true, glm::vec2(10.0F, 10.0F));
    BOOST_CHECK_EQUAL(select->dragging(), true);

    // the miss clears the selection on the press, and the press is not a band until the
    // cursor has moved past the tolerance
    BOOST_CHECK_EQUAL(cubes.left->selected(), false);
    const float within = v3d::editor::tool::Select::clickTolerance;
    select->motion(glm::vec2(10.0F + within, 10.0F + within));
    BOOST_CHECK(!select->band());
    select->motion(glm::vec2(10.0F + within + 1.0F, 10.0F));
    const std::optional<v3d::editor::tool::Select::Band> band = select->band();
    BOOST_REQUIRE(band.has_value());
    if (band) {
        BOOST_CHECK_EQUAL(band->corner.x, 10.0F);
        BOOST_CHECK_EQUAL(band->opposite.x, 10.0F + within + 1.0F);
    }

    // a shaky click is a click
    select->motion(glm::vec2(12.0F, 12.0F));
    select->button(1, false, glm::vec2(12.0F, 12.0F));
    BOOST_CHECK_EQUAL(select->dragging(), false);
    BOOST_CHECK(cubes.scene->selection().empty());

    // and a release with no press held does nothing, even far from where the last one was
    select->motion(glm::vec2(390.0F, 390.0F));
    select->button(1, false, glm::vec2(390.0F, 390.0F));
    BOOST_CHECK(cubes.scene->selection().empty());
}

BOOST_AUTO_TEST_CASE(select_tool_component_test) {
    const boost::shared_ptr<v3d::editor::scene::Scene> scene = boost::make_shared<v3d::editor::scene::Scene>();
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> cube = boost::make_shared<v3d::editor::scene::item::Mesh>(v3d::brep::cube());
    scene->add(cube);

    const boost::shared_ptr<v3d::editor::tool::Select> select = tool(scene);
    select->mask(v3d::editor::selection::SelectMask::Face);
    BOOST_CHECK(select->mask() == v3d::editor::selection::SelectMask::Face);

    // nothing is selected, so there is no object to pick a component of
    select->button(1, true, glm::vec2(200.0F, 200.0F));
    BOOST_CHECK_EQUAL(selectedComponents(*scene, cube), 0U);

    select->mask(v3d::editor::selection::SelectMask::Object);
    select->button(1, true, glm::vec2(200.0F, 200.0F));
    BOOST_CHECK_EQUAL(cube->selected(), true);

    select->mask(v3d::editor::selection::SelectMask::Face);
    select->button(1, true, glm::vec2(200.0F, 200.0F));
    BOOST_CHECK_EQUAL(selectedComponents(*scene, cube), 1U);
    // the object stays selected while its components are being worked on
    BOOST_CHECK_EQUAL(cube->selected(), true);

    // clicking the same face again deselects it
    select->button(1, true, glm::vec2(200.0F, 200.0F));
    BOOST_CHECK_EQUAL(selectedComponents(*scene, cube), 0U);

    // a miss clears the components without losing the object
    select->button(1, true, glm::vec2(200.0F, 200.0F));
    select->button(1, true, glm::vec2(10.0F, 10.0F));
    BOOST_CHECK_EQUAL(selectedComponents(*scene, cube), 0U);
    BOOST_CHECK_EQUAL(cube->selected(), true);
}

BOOST_AUTO_TEST_CASE(select_tool_mask_change_test) {
    const boost::shared_ptr<v3d::editor::scene::Scene> scene = boost::make_shared<v3d::editor::scene::Scene>();
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> cube = boost::make_shared<v3d::editor::scene::item::Mesh>(v3d::brep::cube());
    scene->add(cube);

    const boost::shared_ptr<v3d::editor::tool::Select> select = tool(scene);
    select->button(1, true, glm::vec2(200.0F, 200.0F));
    select->mask(v3d::editor::selection::SelectMask::Face);
    select->button(1, true, glm::vec2(200.0F, 200.0F));
    BOOST_CHECK_EQUAL(selectedComponents(*scene, cube), 1U);

    // changing the mask clears the components: a face selection means nothing to an
    // operation working on edges, and leaving it set would let two kinds be selected at once
    select->mask(v3d::editor::selection::SelectMask::Edge);
    BOOST_CHECK(select->mask() == v3d::editor::selection::SelectMask::Edge);
    BOOST_CHECK_EQUAL(selectedComponents(*scene, cube), 0U);
    BOOST_CHECK_EQUAL(cube->selected(), true);
}

BOOST_AUTO_TEST_CASE(select_tool_no_view_test) {
    const boost::shared_ptr<v3d::editor::scene::Scene> scene = boost::make_shared<v3d::editor::scene::Scene>();
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> cube = boost::make_shared<v3d::editor::scene::item::Mesh>(v3d::brep::cube());
    scene->add(cube);

    // the cursor is over no view until it has moved into one, and a click then picks
    // nothing rather than dereferencing what it has not been given
    v3d::editor::tool::Select select(scene, boost::shared_ptr<v3d::log::Logger>());
    select.button(1, true, glm::vec2(200.0F, 200.0F));
    BOOST_CHECK_EQUAL(cube->selected(), false);
    BOOST_CHECK_EQUAL(select.hit().valid, false);
}

BOOST_AUTO_TEST_CASE(select_mask_kinds_test) {
    // every mask's name reads back as that mask, and no two masks share a name
    std::set<std::string> names;
    for (const v3d::editor::selection::NamedMask& each : v3d::editor::selection::selectMasks()) {
        v3d::editor::selection::SelectMask read = v3d::editor::selection::SelectMask::Face;
        BOOST_CHECK(v3d::editor::selection::selectMask(each.name, &read));
        BOOST_CHECK(read == each.mask);
        BOOST_CHECK_EQUAL(v3d::editor::selection::selectMaskName(each.mask), std::string(each.name));
        names.insert(each.name);
    }
    BOOST_CHECK_EQUAL(names.size(), v3d::editor::selection::selectMasks().size());
    BOOST_CHECK_EQUAL(names.size(), 9U);

    // the masks selecting whole items come first, as the mask menu lists them
    BOOST_CHECK(v3d::editor::selection::selectMasks().front().mask == v3d::editor::selection::SelectMask::Object);
    BOOST_CHECK(!v3d::editor::selection::selectsItems(v3d::editor::selection::selectMasks()[5].mask));
    BOOST_CHECK(v3d::editor::selection::selectsItems(v3d::editor::selection::selectMasks()[4].mask));

    // the whole item masks take their own kind, and object takes every kind
    BOOST_CHECK(v3d::editor::selection::selectsItems(v3d::editor::selection::SelectMask::Light));
    BOOST_CHECK(!v3d::editor::selection::selectsItems(v3d::editor::selection::SelectMask::Edge));
    BOOST_CHECK(v3d::editor::selection::takes(v3d::editor::selection::SelectMask::Object, v3d::editor::scene::item::Item::Kind::Camera));
    BOOST_CHECK(v3d::editor::selection::takes(v3d::editor::selection::SelectMask::Camera, v3d::editor::scene::item::Item::Kind::Camera));
    BOOST_CHECK(!v3d::editor::selection::takes(v3d::editor::selection::SelectMask::Camera, v3d::editor::scene::item::Item::Kind::Light));
    BOOST_CHECK(!v3d::editor::selection::takes(v3d::editor::selection::SelectMask::Mesh, v3d::editor::scene::item::Item::Kind::Light));
    BOOST_CHECK(!v3d::editor::selection::takes(v3d::editor::selection::SelectMask::Face, v3d::editor::scene::item::Item::Kind::Mesh));
    BOOST_CHECK(v3d::editor::selection::takes(v3d::editor::selection::SelectMask::Curve, v3d::editor::scene::item::Item::Kind::Curve));
    BOOST_CHECK(!v3d::editor::selection::takes(v3d::editor::selection::SelectMask::Curve, v3d::editor::scene::item::Item::Kind::Mesh));
    BOOST_CHECK(!v3d::editor::selection::takes(v3d::editor::selection::SelectMask::Mesh, v3d::editor::scene::item::Item::Kind::Curve));
    BOOST_CHECK(!v3d::editor::selection::selectMask("spline", nullptr));

    // the handle mask selects a part of a curve, not a kind of item
    BOOST_CHECK(!v3d::editor::selection::selectsItems(v3d::editor::selection::SelectMask::Handle));
    BOOST_CHECK(!v3d::editor::selection::takes(v3d::editor::selection::SelectMask::Handle, v3d::editor::scene::item::Item::Kind::Curve));
    BOOST_CHECK(v3d::editor::selection::componentOf(v3d::editor::selection::SelectMask::Handle) == v3d::editor::scene::item::Component::Handle);
}

BOOST_AUTO_TEST_CASE(select_tool_curve_parts_test) {
    // a Bezier curve from the middle of the view's left half to the middle of its right, whose
    // handles lie a quarter unit above and below its two points
    const boost::shared_ptr<v3d::curve::Curves> curves = boost::make_shared<v3d::curve::Curves>();
    v3d::curve::Bezier bezier;
    for (const float x : { -0.5F, 0.5F }) {
        bezier.points.push_back({ .position = { x, 0.0F, 0.0F }, .left = { x, -0.25F, 0.0F }, .right = { x, 0.25F, 0.0F },
            .leftType = v3d::curve::Handle::Free, .rightType = v3d::curve::Handle::Free });
    }
    BOOST_REQUIRE(curves->add({ .shape = bezier }).has_value());
    const boost::shared_ptr<v3d::editor::scene::Scene> scene = boost::make_shared<v3d::editor::scene::Scene>();
    const boost::shared_ptr<v3d::editor::scene::item::Curve> curve = boost::make_shared<v3d::editor::scene::item::Curve>(curves);
    scene->add(curve);
    curve->selected(true);
    const boost::shared_ptr<v3d::editor::tool::Select> select = tool(scene);
    // where a point of the curve is in the tool's view
    const auto at = [&select](const glm::vec3& point) {
        const boost::shared_ptr<v3d::type::camera::Camera> camera = select->view()->camera();
        camera->createProjection();
        camera->createView();
        int viewport[4] = { 0, 0, 400, 400 };
        const glm::vec3 projected = camera->project(point, viewport);
        return glm::vec2(projected[0], projected[1]);
    };

    // under the vertex mask a click on the second point selects it, and the curve stays selected
    select->mask(v3d::editor::selection::SelectMask::Vertex);
    select->button(1, true, at(glm::vec3(0.5F, 0.0F, 0.0F)));
    BOOST_CHECK(scene->components().of(curve->id(), v3d::editor::scene::item::Component::Vertex) == std::vector<v3d::brep::Index>{ 1 });
    BOOST_CHECK(curve->selected());

    // under the handle mask a click on the first point's right handle selects that handle alone
    select->mask(v3d::editor::selection::SelectMask::Handle);
    BOOST_CHECK(!scene->components().any(curve->id()));
    select->button(1, true, at(glm::vec3(-0.5F, 0.25F, 0.0F)));
    BOOST_CHECK(scene->components().of(curve->id(), v3d::editor::scene::item::Component::Handle) == std::vector<v3d::brep::Index>{ 1 });
    BOOST_CHECK(scene->components().of(curve->id(), v3d::editor::scene::item::Component::Vertex).empty());
}

BOOST_AUTO_TEST_CASE(select_tool_light_mask_test) {
    const boost::shared_ptr<v3d::editor::scene::Scene> scene = boost::make_shared<v3d::editor::scene::Scene>();
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> cube = boost::make_shared<v3d::editor::scene::item::Mesh>(v3d::brep::cube());
    const boost::shared_ptr<v3d::editor::scene::item::Light> light = boost::make_shared<v3d::editor::scene::item::Light>();
    light->translation(glm::vec3(0.0F, 0.0F, -0.5F));
    scene->add(cube);
    scene->add(light);
    const boost::shared_ptr<v3d::editor::tool::Select> select = tool(scene);

    // under the light mask a click selects the light whole, through the cube in front of the
    // view's middle, which that mask does not take
    select->mask(v3d::editor::selection::SelectMask::Light);
    select->button(1, true, glm::vec2(200.0F, 200.0F));
    BOOST_CHECK(light->selected());
    BOOST_CHECK(!cube->selected());

    // and a miss clears it, as a miss under the object mask does
    select->button(1, true, glm::vec2(10.0F, 10.0F));
    BOOST_CHECK(!light->selected());
}

};  // namespace
