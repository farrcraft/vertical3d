/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/brep/Assign.h>
#include <api/brep/BRep.h>
#include <api/brep/build/Builder.h>
#include <api/brep/build/Options.h>
#include <api/brep/build/Built.h>
#include <api/brep/HalfEdge.h>
#include <api/brep/Index.h>
#include <api/brep/Layer.h>
#include <api/brep/build/Polygons.h>
#include <api/brep/Primitives.h>
#include <api/curve/Bezier.h>
#include <api/curve/Curves.h>
#include <api/render/realtime/canvas/Line.h>
#include <api/type/camera/Profile.h>
#include <vertical3d/src/scene/deform/Stack.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/evaluation/Placed.h>
#include <vertical3d/src/scene/evaluation/Shape.h>
#include <vertical3d/src/scene/item/Camera.h>
#include <vertical3d/src/scene/item/Components.h>
#include <vertical3d/src/scene/item/CreateItem.h>
#include <vertical3d/src/scene/item/Curve.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/Group.h>
#include <vertical3d/src/scene/item/Joint.h>
#include <vertical3d/src/scene/item/Light.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/selection/SelectMask.h>
#include <vertical3d/src/view/Glyphs.h>
#include <vertical3d/src/view/ViewPort.h>
#include <vertical3d/src/view/WireframeVisitor.h>
#include <vertical3d/tests/support/Deformers.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iterator>
#include <map>
#include <tuple>
#include <vector>

#include <boost/test/unit_test.hpp>
#include <boost/make_shared.hpp>

namespace {

/**
 * A unit quad in the z = 0 plane. One face, so none of its four edges has a pair.
 **/
boost::shared_ptr<v3d::editor::scene::item::Mesh> quad() {
    boost::shared_ptr<v3d::editor::scene::item::Mesh> mesh = boost::make_shared<v3d::editor::scene::item::Mesh>(boost::make_shared<v3d::brep::BRep>());
    std::vector<glm::vec3> points;
    points.push_back(glm::vec3(0.0F, 0.0F, 0.0F));
    points.push_back(glm::vec3(1.0F, 0.0F, 0.0F));
    points.push_back(glm::vec3(1.0F, 1.0F, 0.0F));
    points.push_back(glm::vec3(0.0F, 1.0F, 0.0F));
    mesh->geometry()->restore(v3d::brep::build::mesh(v3d::brep::build::Polygons::of({ points }), v3d::brep::build::Options{}).value().mesh->snapshot());
    return mesh;
}

/**
 * Where an item with no parent is, as the scene's evaluation would place it.
 **/
template <typename T>
v3d::editor::scene::evaluation::Placed at(const boost::shared_ptr<T>& item) {
    v3d::editor::scene::evaluation::Placed placed;
    if (item) {
        placed.local = item->matrix();
        placed.world = placed.local;
    }
    return placed;
}

/**
 * What a mesh with no deformer shows, as the scene's evaluation gives it.
 **/
v3d::editor::scene::evaluation::Shape undeformed(const boost::shared_ptr<v3d::editor::scene::item::Mesh>& item) {
    return v3d::editor::scene::evaluation::Evaluation().shape(*item);
}

/**
 * How many line vertices are drawn in each colour.
 **/
std::map<std::tuple<float, float, float, float>, unsigned int> byColour(const v3d::render::realtime::canvas::Line& canvas) {
    std::map<std::tuple<float, float, float, float>, unsigned int> counted;
    for (const v3d::render::realtime::canvas::Line::Vertex& vertex : canvas.vertices()) {
        counted[{ vertex.colour.r, vertex.colour.g, vertex.colour.b, vertex.colour.a }]++;
    }
    return counted;
}

BOOST_AUTO_TEST_CASE(wireframe_single_face_test) {
    v3d::render::realtime::canvas::Line canvas;
    v3d::editor::view::WireframeVisitor wireframe(&canvas);

    wireframe.visit(quad(), at(quad()), undeformed(quad()));

    // four edges, two vertices each, and the loop closes
    BOOST_CHECK_EQUAL(canvas.vertices().size(), 8U);
}

BOOST_AUTO_TEST_CASE(wireframe_pairs_drawn_once_test) {
    v3d::render::realtime::canvas::Line canvas;
    v3d::editor::view::WireframeVisitor wireframe(&canvas);

    const boost::shared_ptr<v3d::editor::scene::item::Mesh> cube = boost::make_shared<v3d::editor::scene::item::Mesh>(v3d::brep::cube());
    wireframe.visit(cube, at(cube), undeformed(cube));

    // 24 half edges paired into the cube's 12 edges. A half edge and its pair are one
    // segment, and drawing both would double every line
    BOOST_CHECK_EQUAL(cube->geometry()->edgeCount(), 24U);
    BOOST_CHECK_EQUAL(canvas.vertices().size(), 24U);
}

BOOST_AUTO_TEST_CASE(wireframe_transform_test) {
    v3d::render::realtime::canvas::Line canvas;
    v3d::editor::view::WireframeVisitor wireframe(&canvas);

    const boost::shared_ptr<v3d::editor::scene::item::Mesh> mesh = quad();
    mesh->translation(glm::vec3(10.0F, 0.0F, 0.0F));
    wireframe.visit(mesh, at(mesh), undeformed(mesh));

    // the mesh is drawn through its own transform, so its geometry stays about its origin
    BOOST_REQUIRE_EQUAL(canvas.vertices().size(), 8U);
    for (const v3d::render::realtime::canvas::Line::Vertex& vertex : canvas.vertices()) {
        BOOST_CHECK(vertex.position.x >= 9.9F);
        BOOST_CHECK(vertex.position.x <= 11.1F);
    }

    // the transform is popped, so the next mesh does not inherit it
    BOOST_CHECK_SMALL(canvas.transform()[3][0], 0.0001F);
}

BOOST_AUTO_TEST_CASE(wireframe_selection_colour_test) {
    v3d::render::realtime::canvas::Line canvas;
    v3d::editor::view::WireframeVisitor wireframe(&canvas);

    const boost::shared_ptr<v3d::editor::scene::item::Mesh> mesh = quad();
    wireframe.visit(mesh, at(mesh), undeformed(mesh));
    const glm::vec4 unselected = canvas.vertices()[0].colour;

    canvas.clear();
    mesh->selected(true);
    wireframe.visit(mesh, at(mesh), undeformed(mesh));
    const glm::vec4 object = canvas.vertices()[0].colour;
    BOOST_CHECK((object != unselected));

    canvas.clear();
    mesh->selected(false);
    v3d::editor::scene::item::Components picked;
    picked.select(mesh->id(), v3d::editor::scene::item::Component::Edge, 0, true);
    v3d::editor::view::WireframeVisitor selecting(&canvas, v3d::editor::view::ViewPort::Visible{}, &picked);
    selecting.visit(mesh, at(mesh), undeformed(mesh));

    // one edge selected out of four, and the other three keep the unselected colour
    unsigned int highlighted = 0;
    for (const v3d::render::realtime::canvas::Line::Vertex& vertex : canvas.vertices()) {
        if (vertex.colour != unselected) {
            highlighted++;
        }
    }
    BOOST_CHECK_EQUAL(highlighted, 2U);
}

/**
 * Where the view marks edges, an unselected creased edge is drawn in one colour and an
 * unselected sharp edge in another. A creased sharp edge is drawn as creased. A selected edge is
 * drawn in the selection's colour whatever it holds. A view that does not mark edges draws them
 * all alike.
 **/
BOOST_AUTO_TEST_CASE(wireframe_marks_sharp_and_creased_edges_test) {
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> cube = boost::make_shared<v3d::editor::scene::item::Mesh>(v3d::brep::cube());
    v3d::brep::BRep& mesh = *cube->geometry();
    BOOST_REQUIRE(v3d::brep::setSharp(mesh, { 0, 2, 3 }, true).has_value());
    BOOST_REQUIRE(v3d::brep::setCrease(mesh, v3d::brep::Domain::Edge, { 1, 2 }, 2.5F).has_value());
    v3d::brep::Index third = v3d::brep::INVALID_ID;
    for (v3d::brep::Index half = 0; half < mesh.edgeCount(); half++) {
        if (mesh.edge(half)->fullEdge() == 3) {
            third = half;
        }
    }
    BOOST_REQUIRE(third != v3d::brep::INVALID_ID);
    v3d::editor::scene::item::Components picked;
    picked.select(cube->id(), v3d::editor::scene::item::Component::Edge, third, true);

    v3d::render::realtime::canvas::Line canvas;
    v3d::editor::view::WireframeVisitor plain(&canvas, v3d::editor::view::ViewPort::Visible{}, &picked);
    plain.visit(cube, at(cube), undeformed(cube));
    const std::map<std::tuple<float, float, float, float>, unsigned int> unmarked = byColour(canvas);
    BOOST_REQUIRE_EQUAL(unmarked.size(), 2U);
    const unsigned int first = unmarked.begin()->second;
    const unsigned int second = std::next(unmarked.begin())->second;
    BOOST_CHECK_EQUAL(std::min(first, second), 2U);
    BOOST_CHECK_EQUAL(std::max(first, second), 22U);

    canvas.clear();
    v3d::editor::view::WireframeVisitor marking(&canvas, { .marked = true }, &picked);
    marking.visit(cube, at(cube), undeformed(cube));
    const std::map<std::tuple<float, float, float, float>, unsigned int> marked = byColour(canvas);
    BOOST_REQUIRE_EQUAL(marked.size(), 4U);
    std::vector<unsigned int> counts;
    counts.reserve(marked.size());
    for (const auto& entry : marked) {
        counts.push_back(entry.second);
    }
    std::ranges::sort(counts);
    // one sharp edge, one selected, two creased of which one is also sharp, and eight plain
    BOOST_CHECK((counts == std::vector<unsigned int>{ 2U, 2U, 4U, 16U }));
    // the selected edge and the plain ones keep their colours
    for (const auto& entry : unmarked) {
        BOOST_CHECK(marked.contains(entry.first));
    }
}

/**
 * A selected face is outlined on all four of its edges, including those the neighbouring face
 * draws.
 **/
BOOST_AUTO_TEST_CASE(wireframe_selected_face_is_outlined_test) {
    v3d::render::realtime::canvas::Line canvas;
    v3d::editor::scene::item::Components picked;
    v3d::editor::view::WireframeVisitor wireframe(&canvas, v3d::editor::view::ViewPort::Visible{}, &picked);

    const boost::shared_ptr<v3d::editor::scene::item::Mesh> cube = boost::make_shared<v3d::editor::scene::item::Mesh>(v3d::brep::cube());
    wireframe.visit(cube, at(cube), undeformed(cube));
    const glm::vec4 unselected = canvas.vertices()[0].colour;

    for (v3d::brep::Index face = 0; face < cube->geometry()->faceCount(); face++) {
        canvas.clear();
        picked.select(cube->id(), v3d::editor::scene::item::Component::Face, face, true);
        wireframe.visit(cube, at(cube), undeformed(cube));
        picked.select(cube->id(), v3d::editor::scene::item::Component::Face, face, false);

        unsigned int highlighted = 0;
        for (const v3d::render::realtime::canvas::Line::Vertex& vertex : canvas.vertices()) {
            if (vertex.colour != unselected) {
                highlighted++;
            }
        }
        // four edges of two vertices each
        BOOST_CHECK_EQUAL(highlighted, 8U);
    }
}

BOOST_AUTO_TEST_CASE(wireframe_scene_test) {
    v3d::render::realtime::canvas::Line canvas;
    v3d::editor::view::WireframeVisitor wireframe(&canvas);

    v3d::editor::scene::Scene scene;
    scene.add(quad());
    scene.add(quad());
    scene.accept(&wireframe);

    BOOST_CHECK_EQUAL(canvas.vertices().size(), 16U);
}

BOOST_AUTO_TEST_CASE(wireframe_glyph_test) {
    v3d::render::realtime::canvas::Line canvas;
    v3d::editor::view::WireframeVisitor wireframe(&canvas);

    // a light is drawn as its glyph, through its translation
    const boost::shared_ptr<v3d::editor::scene::item::Light> light = boost::make_shared<v3d::editor::scene::item::Light>();
    light->translation(glm::vec3(5.0F, 0.0F, 0.0F));
    wireframe.visit(light, at(light), light->emission());
    BOOST_REQUIRE_EQUAL(canvas.vertices().size(), 6U);
    for (const v3d::render::realtime::canvas::Line::Vertex& vertex : canvas.vertices()) {
        BOOST_CHECK(vertex.position.x >= 4.7F);
        BOOST_CHECK(vertex.position.x <= 5.3F);
    }
    const glm::vec4 unselected = canvas.vertices()[0].colour;

    // a selected one in the selection's colour, which is the colour of a selected mesh
    canvas.clear();
    light->selected(true);
    wireframe.visit(light, at(light), light->emission());
    const glm::vec4 selected = canvas.vertices()[0].colour;
    BOOST_CHECK((selected != unselected));
    canvas.clear();
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> mesh = quad();
    mesh->selected(true);
    wireframe.visit(mesh, at(mesh), undeformed(mesh));
    BOOST_CHECK((canvas.vertices()[0].colour == selected));

    // a camera is drawn as its glyph too, and the transform is popped after it
    canvas.clear();
    const boost::shared_ptr<v3d::editor::scene::item::Camera> camera = boost::make_shared<v3d::editor::scene::item::Camera>();
    wireframe.visit(camera, at(camera), camera->lens());
    BOOST_CHECK_EQUAL(canvas.vertices().size(), 22U);
    BOOST_CHECK_SMALL(canvas.transform()[3][0], 0.0001F);
}

BOOST_AUTO_TEST_CASE(wireframe_shown_kinds_test) {
    v3d::editor::scene::Scene scene;
    scene.add(quad());
    const boost::shared_ptr<v3d::editor::scene::item::Camera> camera = boost::make_shared<v3d::editor::scene::item::Camera>();
    scene.add(camera);
    scene.add(boost::make_shared<v3d::editor::scene::item::Light>());

    // a quad of four segments, a camera of eleven, a point light of three
    const auto drawn = [&scene](const v3d::editor::view::ViewPort::Visible& shown) {
        v3d::render::realtime::canvas::Line canvas;
        v3d::editor::view::WireframeVisitor wireframe(&canvas, shown);
        scene.accept(&wireframe);
        return canvas.vertices().size() / 2;
    };
    BOOST_CHECK_EQUAL(drawn({}), 18U);
    BOOST_CHECK_EQUAL(drawn({ .meshes = false }), 14U);
    BOOST_CHECK_EQUAL(drawn({ .cameras = false }), 7U);
    BOOST_CHECK_EQUAL(drawn({ .lights = false }), 15U);
    BOOST_CHECK_EQUAL(drawn({ .meshes = false, .cameras = false, .lights = false }), 0U);
    // a view through the camera does not draw the camera's own glyph
    BOOST_CHECK_EQUAL(drawn({ .through = camera->documentId() }), 7U);
}

BOOST_AUTO_TEST_CASE(wireframe_no_canvas_test) {
    v3d::editor::view::WireframeVisitor wireframe(nullptr);

    // a view that is not drawing meshes hands nothing to draw into
    wireframe.visit(quad(), at(quad()), undeformed(quad()));
    wireframe.visit(boost::shared_ptr<v3d::editor::scene::item::Mesh>(), at(boost::shared_ptr<v3d::editor::scene::item::Mesh>()), {});
}

/**
 * A 2D joint is drawn as a joint is: a ball where it stands, and a bone along its own x axis.
 **/
BOOST_AUTO_TEST_CASE(wireframe_flat_joint_test) {
    v3d::editor::scene::Scene scene;
    const boost::shared_ptr<v3d::editor::scene::item::flat::Joint> joint = boost::make_shared<v3d::editor::scene::item::flat::Joint>();
    joint->pose({ .own = { .rotation = 90.0F }, .rest = { .translation = glm::vec2(4.0F, 1.0F) } });
    joint->length(2.0F);
    scene.add(joint);
    v3d::render::realtime::canvas::Line canvas;
    v3d::render::realtime::canvas::Line over;
    v3d::editor::view::WireframeVisitor wireframe(&canvas, {}, nullptr, &over);
    scene.accept(&wireframe);
    for (const glm::vec3 end : { glm::vec3(4.0F, 1.0F, 0.0F), glm::vec3(4.0F, 3.0F, 0.0F) }) {
        BOOST_CHECK_EQUAL(std::ranges::count_if(over.vertices(),
            [&end](const v3d::render::realtime::canvas::Line::Vertex& vertex) { return glm::distance(vertex.position, end) < 0.0001F; }), 4);
    }
}

/**
 * A figure is drawn as a box where it stands, and not at all when it is hidden.
 **/
BOOST_AUTO_TEST_CASE(wireframe_figure_test) {
    v3d::editor::scene::Scene scene;
    const boost::shared_ptr<v3d::editor::scene::item::flat::Figure> figure = boost::make_shared<v3d::editor::scene::item::flat::Figure>();
    figure->translation(glm::vec3(4.0F, 1.0F, 0.0F));
    scene.add(figure);
    v3d::render::realtime::canvas::Line canvas;
    v3d::editor::view::WireframeVisitor wireframe(&canvas);
    scene.accept(&wireframe);
    BOOST_REQUIRE(!canvas.vertices().empty());
    BOOST_CHECK(std::ranges::all_of(canvas.vertices(), [](const v3d::render::realtime::canvas::Line::Vertex& vertex) {
        return glm::distance(vertex.position, glm::vec3(4.0F, 1.0F, 0.0F)) < 1.0F;
    }));
    figure->shown({ .views = false, .renders = true });
    v3d::render::realtime::canvas::Line hidden;
    v3d::editor::view::WireframeVisitor none(&hidden);
    scene.accept(&none, v3d::editor::scene::Scene::Showing::Views);
    BOOST_CHECK(hidden.vertices().empty());
}

/**
 * A joint is drawn as a ball where its rest and its pose put it, and a bone to its tip when no
 * joint is beneath it. A joint with joints beneath it has a bone to each, in its own colour. The
 * bones are drawn whatever else is hidden, on the canvas drawn over the first when the view puts
 * joints in front, and not at all when the view hides them.
 **/
BOOST_AUTO_TEST_CASE(wireframe_joint_test) {
    v3d::editor::scene::Scene scene;
    const boost::shared_ptr<v3d::editor::scene::item::Joint> joint = boost::make_shared<v3d::editor::scene::item::Joint>();
    joint->rest({ .position = glm::vec3(4.0F, 0.0F, 0.0F) });
    joint->translation(glm::vec3(1.0F, 0.0F, 0.0F));
    scene.add(joint);
    using v3d::render::realtime::canvas::Line;
    Line canvas;
    Line over;
    const auto draw = [&](const v3d::editor::view::ViewPort::Visible& shown) {
        canvas.clear();
        over.clear();
        v3d::editor::view::WireframeVisitor wireframe(&canvas, shown, nullptr, &over);
        scene.accept(&wireframe);
    };
    // how many points of a bone end at a place
    const auto ending = [&over](const glm::vec3& place) {
        return std::ranges::count_if(over.vertices(), [&place](const Line::Vertex& vertex) { return glm::distance(vertex.position, place) < 0.0001F; });
    };

    // three rings of sixteen segments and a bone of twelve, whose end is a point of four of them
    constexpr std::size_t BALL = 96;
    constexpr std::size_t BONE = 24;
    draw({ .meshes = false, .cameras = false, .lights = false });
    BOOST_CHECK_EQUAL(over.vertices().size(), BALL + BONE);
    BOOST_CHECK(canvas.vertices().empty());
    BOOST_CHECK_EQUAL(ending(glm::vec3(5.0F, 0.0F, 0.0F)), 4);
    BOOST_CHECK_EQUAL(ending(glm::vec3(6.0F, 0.0F, 0.0F)), 4);

    // two joints beneath it, one of them beneath a group: a bone to each, and none to its own tip
    const boost::shared_ptr<v3d::editor::scene::item::Group> group = boost::make_shared<v3d::editor::scene::item::Group>();
    const boost::shared_ptr<v3d::editor::scene::item::Joint> up = boost::make_shared<v3d::editor::scene::item::Joint>();
    const boost::shared_ptr<v3d::editor::scene::item::Joint> down = boost::make_shared<v3d::editor::scene::item::Joint>();
    group->translation(glm::vec3(0.0F, 1.0F, 0.0F));
    up->rest({ .position = glm::vec3(0.0F, 1.0F, 0.0F) });
    down->rest({ .position = glm::vec3(0.0F, -2.0F, 0.0F) });
    scene.add(group);
    scene.add(up);
    scene.add(down);
    BOOST_REQUIRE(scene.parent(group->id(), joint->id()));
    BOOST_REQUIRE(scene.parent(up->id(), group->id()));
    BOOST_REQUIRE(scene.parent(down->id(), joint->id()));
    joint->selected(true);
    draw({ .meshes = false, .cameras = false, .lights = false });
    BOOST_CHECK_EQUAL(over.vertices().size(), (3 * BALL) + (4 * BONE));
    BOOST_CHECK_EQUAL(ending(glm::vec3(6.0F, 0.0F, 0.0F)), 0);
    BOOST_CHECK_EQUAL(ending(glm::vec3(5.0F, 2.0F, 0.0F)), 8);
    BOOST_CHECK_EQUAL(ending(glm::vec3(5.0F, -2.0F, 0.0F)), 8);
    // the selected joint's ball and its two bones are in the selection's colour, and the rest is
    // not
    const auto counted = byColour(over);
    BOOST_REQUIRE_EQUAL(counted.size(), 2U);
    BOOST_CHECK(std::ranges::any_of(counted, [](const auto& each) { return each.second == BALL + (2 * BONE); }));

    draw({ .meshes = false, .cameras = false, .lights = false, .jointsInFront = false });
    BOOST_CHECK(over.vertices().empty());
    BOOST_CHECK_EQUAL(canvas.vertices().size(), (3 * BALL) + (4 * BONE) + 24);

    // only the group's box is left
    draw({ .joints = false });
    BOOST_CHECK(over.vertices().empty());
    BOOST_CHECK_EQUAL(canvas.vertices().size(), 24U);
}

BOOST_AUTO_TEST_CASE(wireframe_beneath_test) {
    v3d::editor::scene::Scene scene;
    const boost::shared_ptr<v3d::editor::scene::item::Group> group = boost::make_shared<v3d::editor::scene::item::Group>();
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> mesh = quad();
    group->translation(glm::vec3(5.0F, 0.0F, 0.0F));
    group->scale(glm::vec3(4.0F));
    scene.add(group);
    scene.add(mesh);
    scene.parent(mesh->id(), group->id());

    v3d::render::realtime::canvas::Line canvas;
    v3d::editor::view::WireframeVisitor wireframe(&canvas, { .meshes = true, .cameras = false, .lights = false });
    scene.accept(&wireframe);

    // the group is a box of twelve segments, drawn first and at its own size whatever its
    // scale, and the quad after it, where the group puts it
    const std::vector<v3d::render::realtime::canvas::Line::Vertex>& drawn = canvas.vertices();
    BOOST_REQUIRE_EQUAL(drawn.size(), 32U);
    for (std::size_t index = 0; index < 24; index++) {
        BOOST_CHECK_SMALL(std::abs(drawn[index].position.x - 5.0F) - v3d::editor::view::GROUP_REACH, 0.0001F);
    }
    for (std::size_t index = 24; index < drawn.size(); index++) {
        BOOST_CHECK(drawn[index].position.x >= 5.0F - 0.0001F);
        BOOST_CHECK(drawn[index].position.x <= 9.0F + 0.0001F);
    }
}

BOOST_AUTO_TEST_CASE(wireframe_curve_test) {
    v3d::render::realtime::canvas::Line canvas;
    // a curve is drawn whichever other kinds are hidden
    v3d::editor::view::WireframeVisitor wireframe(&canvas, { .meshes = false, .cameras = false, .lights = false });

    // a Catmull-Rom curve of four points is three segments, each drawn in as many lines as the
    // geometry's resolution, through the item's world matrix
    const boost::shared_ptr<v3d::editor::scene::item::Curve> curve = v3d::editor::scene::item::create_curve(v3d::editor::scene::item::CurveType::CatmullRom);
    curve->translation(glm::vec3(10.0F, 0.0F, 0.0F));
    wireframe.visit(curve, at(curve));
    BOOST_REQUIRE_EQUAL(canvas.vertices().size(), 2U * 3U * v3d::curve::Curves::DEFAULT_RESOLUTION);
    for (const v3d::render::realtime::canvas::Line::Vertex& vertex : canvas.vertices()) {
        BOOST_CHECK(vertex.position.x >= 8.5F);
        BOOST_CHECK(vertex.position.x <= 11.5F);
    }
    BOOST_CHECK_SMALL(canvas.transform()[3][0], 0.0001F);
    const glm::vec4 unselected = canvas.vertices()[0].colour;

    canvas.clear();
    curve->selected(true);
    wireframe.visit(curve, at(curve));
    BOOST_CHECK((canvas.vertices()[0].colour != unselected));
}

BOOST_AUTO_TEST_CASE(wireframe_curve_controls_test) {
    // a Bezier curve of two points: one segment drawn in as many lines as the resolution
    v3d::curve::Bezier bezier;
    bezier.points.push_back({ .position = { 0.0F, 0.0F, 0.0F } });
    bezier.points.push_back({ .position = { 1.0F, 0.0F, 0.0F } });
    const boost::shared_ptr<v3d::curve::Curves> curves = boost::make_shared<v3d::curve::Curves>();
    BOOST_REQUIRE(curves->add({ .shape = bezier }).has_value());
    const boost::shared_ptr<v3d::editor::scene::item::Curve> curve = boost::make_shared<v3d::editor::scene::item::Curve>(curves);
    const std::size_t line = std::size_t{ 2 } * v3d::curve::Curves::DEFAULT_RESOLUTION;
    // a box is drawn in twelve lines
    constexpr std::size_t box = std::size_t{ 2 } * 12U;

    // the controls of an unselected curve are not drawn, even when they are shown
    v3d::render::realtime::canvas::Line canvas;
    v3d::editor::scene::item::Components components;
    v3d::editor::view::WireframeVisitor shown(&canvas, { .controls = true, .handles = true }, &components);
    shown.visit(curve, at(curve));
    BOOST_CHECK_EQUAL(canvas.vertices().size(), line);

    // a selected curve shows a box at each of its two points, and a line and a box for each of
    // its four handles
    curve->selected(true);
    canvas.clear();
    shown.visit(curve, at(curve));
    BOOST_CHECK_EQUAL(canvas.vertices().size(), line + (2U * box) + (4U * (2U + box)));

    // without handles only the points are drawn, and a selected point is drawn in its own colour
    canvas.clear();
    v3d::editor::view::WireframeVisitor points(&canvas, { .controls = true }, &components);
    points.visit(curve, at(curve));
    BOOST_REQUIRE_EQUAL(canvas.vertices().size(), line + (2U * box));
    const glm::vec4 plain = canvas.vertices()[line].colour;
    components.select(curve->id(), v3d::editor::scene::item::Component::Vertex, 0, true);
    canvas.clear();
    points.visit(curve, at(curve));
    BOOST_CHECK((canvas.vertices()[line].colour != plain));
    BOOST_CHECK((canvas.vertices()[line + box].colour == plain));

    // and with no controls shown, only the curve
    canvas.clear();
    v3d::editor::view::WireframeVisitor hidden(&canvas, {}, &components);
    hidden.visit(curve, at(curve));
    BOOST_CHECK_EQUAL(canvas.vertices().size(), line);
}

/**
 * A mesh is drawn as its deformers leave it. While its parts are picked it is drawn so unselected,
 * and the geometry it holds goes to the canvas drawn over it, with the parts on that. An unselected
 * mesh shows no parts.
 **/
BOOST_AUTO_TEST_CASE(wireframe_of_a_deformed_mesh_test) {
    using v3d::editor::selection::SelectMask;
    using v3d::render::realtime::canvas::Line;
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> cube = boost::make_shared<v3d::editor::scene::item::Mesh>(v3d::brep::cube());
    v3d::editor::scene::Scene scene;
    scene.add(cube);
    BOOST_REQUIRE(scene.deformers(cube->id(), v3d::editor::test::offset(1, 2.0F)));
    v3d::editor::view::ViewPort view("view", v3d::type::camera::Profile("view"));
    view.show(v3d::editor::view::ViewPort::SHOW_GRID, false);
    Line canvas;
    Line over;
    // how many points are where the deformer puts the cube, and how many where the cube holds them
    const auto deformed = [](const Line& drawn) {
        return std::ranges::count_if(drawn.vertices(), [](const Line::Vertex& vertex) { return vertex.position.x > 1.4F; });
    };
    const auto held = [](const Line& drawn) {
        return std::ranges::count_if(drawn.vertices(), [](const Line::Vertex& vertex) { return vertex.position.x < 0.6F; });
    };

    view.draw(scene, &canvas, SelectMask::Vertex, &over);
    BOOST_CHECK_EQUAL(deformed(canvas), 24);
    BOOST_CHECK_EQUAL(canvas.vertices().size(), 24U);
    BOOST_CHECK(over.vertices().empty());
    const glm::vec4 unselected = canvas.vertices().front().colour;

    cube->selected(true);
    view.draw(scene, &canvas, SelectMask::Object, &over);
    BOOST_CHECK_EQUAL(deformed(canvas), 24);
    BOOST_CHECK(over.vertices().empty());
    const glm::vec4 selected = canvas.vertices().front().colour;
    BOOST_CHECK(selected != unselected);

    for (const SelectMask mask : { SelectMask::Vertex, SelectMask::Edge, SelectMask::Face }) {
        view.draw(scene, &canvas, mask, &over);
        BOOST_CHECK_EQUAL(deformed(canvas), 24);
        BOOST_CHECK_EQUAL(canvas.vertices().size(), 24U);
        BOOST_CHECK(canvas.vertices().front().colour == unselected);
        BOOST_CHECK_EQUAL(held(over), 24);
        BOOST_CHECK_EQUAL(over.vertices().size(), 24U);
        BOOST_CHECK(over.vertices().front().colour == selected);
    }

    // a selected vertex is marked where the cube holds it, by a box of twelve lines
    scene.components().select(cube->id(), v3d::editor::scene::item::Component::Vertex, 0, true);
    view.draw(scene, &canvas, SelectMask::Vertex, &over);
    BOOST_CHECK_EQUAL(canvas.vertices().size(), 24U);
    BOOST_CHECK_EQUAL(held(over), 48);

    // with no canvas for what is drawn over, both are on the one
    view.draw(scene, &canvas, SelectMask::Vertex);
    BOOST_CHECK_EQUAL(deformed(canvas), 24);
    BOOST_CHECK_EQUAL(held(canvas), 48);

    // and with its deformer off, the cube is drawn once
    v3d::editor::scene::deform::Stack off = cube->deformers();
    BOOST_REQUIRE(off.enable(1, false));
    BOOST_REQUIRE(scene.deformers(cube->id(), off));
    view.draw(scene, &canvas, SelectMask::Vertex, &over);
    BOOST_CHECK_EQUAL(canvas.vertices().size(), 48U);
    BOOST_CHECK(over.vertices().empty());
}

};  // namespace
