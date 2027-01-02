/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Curve.h>
#include <api/brep/BRep.h>
#include <api/brep/Face.h>
#include <api/brep/HalfEdge.h>
#include <api/brep/Index.h>
#include <api/brep/Primitives.h>
#include <api/brep/Topology.h>
#include <api/brep/Vertex.h>
#include <api/curve/Bezier.h>
#include <api/curve/BezierPoint.h>
#include <api/curve/Curve.h>
#include <api/curve/Curves.h>
#include <api/log/Logger.h>
#include <api/type/Transform.h>
#include <api/type/camera/Camera.h>
#include <api/type/camera/Profile.h>
#include <vertical3d/src/command/Command.h>
#include <vertical3d/src/command/Placement.h>
#include <vertical3d/src/command/Stack.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/evaluation/Unsolved.h>
#include <vertical3d/src/scene/item/Components.h>
#include <vertical3d/src/scene/item/Curve.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/Pose.h>
#include <vertical3d/src/scene/item/Group.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Joint.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/scene/Timeline.h>
#include <vertical3d/src/selection/SelectMask.h>
#include <vertical3d/src/tool/Transform.h>
#include <vertical3d/src/view/ViewPort.h>
#include <vertical3d/tests/support/constraint/Hold.h>
#include <vertical3d/tests/support/Limb.h>

#include <algorithm>
#include <cstddef>
#include <set>
#include <string>
#include <variant>
#include <vector>

#include <boost/test/unit_test.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>

#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace {

constexpr glm::vec2 centre(200.0F, 200.0F);

boost::shared_ptr<v3d::editor::tool::Transform> tool(const boost::shared_ptr<v3d::editor::scene::Scene>& scene);
glm::vec2 screen(const v3d::editor::view::ViewPort& view, const glm::vec3& point);

/**
 * Two selected cubes either side of the middle of the front view, so the handles sit at
 * the middle, and a stack recording what the tool does to them.
 **/
struct TwoCubes {
    TwoCubes() :
        scene(boost::make_shared<v3d::editor::scene::Scene>()),
        left(boost::make_shared<v3d::editor::scene::item::Mesh>(v3d::brep::cube())),
        right(boost::make_shared<v3d::editor::scene::item::Mesh>(v3d::brep::cube())),
        history(boost::make_shared<v3d::editor::command::Stack>()),
        transformTool(tool(scene)) {
        left->translation(glm::vec3(-0.5F, 0.0F, 0.0F));
        right->translation(glm::vec3(0.5F, 0.0F, 0.0F));
        left->selected(true);
        right->selected(true);
        scene->add(left);
        scene->add(right);
        transformTool->commands(history);
    }

    /**
     * Grab at one point, drag to another and let go, then check that the gesture is one
     * command that undoes and redoes both cubes exactly.
     **/
    void gesture(v3d::editor::tool::Transform::Mode mode, const glm::vec2& from, const glm::vec2& to) const {
        transformTool->mode(mode);
        const v3d::type::Transform leftBefore = left->placement();
        const v3d::type::Transform rightBefore = right->placement();
        const std::size_t depth = history->undoDepth();

        transformTool->motion(from);
        transformTool->button(1, true, from);
        transformTool->motion(to);
        transformTool->button(1, false, to);
        BOOST_REQUIRE_EQUAL(history->undoDepth(), depth + 1);

        const v3d::type::Transform leftAfter = left->placement();
        const v3d::type::Transform rightAfter = right->placement();
        BOOST_CHECK(!v3d::editor::command::same(leftAfter, leftBefore));
        BOOST_CHECK(!v3d::editor::command::same(rightAfter, rightBefore));

        BOOST_CHECK_EQUAL(history->undo()->name(), v3d::editor::tool::transformModeName(mode));
        BOOST_CHECK(v3d::editor::command::same(left->placement(), leftBefore));
        BOOST_CHECK(v3d::editor::command::same(right->placement(), rightBefore));
        history->redo();
        BOOST_CHECK(v3d::editor::command::same(left->placement(), leftAfter));
        BOOST_CHECK(v3d::editor::command::same(right->placement(), rightAfter));
    }

    boost::shared_ptr<v3d::editor::scene::Scene> scene;
    boost::shared_ptr<v3d::editor::scene::item::Mesh> left;
    boost::shared_ptr<v3d::editor::scene::item::Mesh> right;
    boost::shared_ptr<v3d::editor::command::Stack> history;
    boost::shared_ptr<v3d::editor::tool::Transform> transformTool;
};

/**
 * Every point and face normal of a mesh, to compare a mesh with itself exactly.
 **/
struct Snapshot {
    std::vector<glm::vec3> points;
    std::vector<glm::vec3> normals;

    explicit Snapshot(const v3d::brep::BRep& mesh) {
        for (v3d::brep::Index id = 0; id < mesh.vertexCount(); id++) {
            points.push_back(mesh.vertex(id)->point());
        }
        for (v3d::brep::Index id = 0; id < mesh.faceCount(); id++) {
            normals.push_back(mesh.face(id)->normal());
        }
    }

    bool operator==(const Snapshot& other) const {
        return points == other.points && normals == other.normals;
    }
};

/**
 * A selected cube with some of its front components selected, a tool following the mask,
 * and a stack recording what the tool does.
 **/
struct Components {
    explicit Components(v3d::editor::selection::SelectMask mask) :
        scene(boost::make_shared<v3d::editor::scene::Scene>()),
        cube(boost::make_shared<v3d::editor::scene::item::Mesh>(v3d::brep::cube())),
        history(boost::make_shared<v3d::editor::command::Stack>()),
        transformTool(tool(scene)) {
        cube->selected(true);
        scene->add(cube);
        transformTool->commands(history);
        transformTool->mask(mask);
        transformTool->mode(v3d::editor::tool::Transform::Mode::Translate);
    }

    /**
     * Grab the x handle beside the pivot and drag it a hundred pixels right, which is half a
     * world unit.
     **/
    void drag() const {
        const glm::vec2 handle = screen(*transformTool->view(), transformTool->target().pivot()) + glm::vec2(45.0F, 0.0F);
        transformTool->motion(handle);
        transformTool->button(1, true, handle);
        transformTool->motion(handle + glm::vec2(100.0F, 0.0F));
        transformTool->button(1, false, handle + glm::vec2(100.0F, 0.0F));
    }

    /**
     * Drag, then check that only the given vertices moved, each by half a unit along x,
     * that the transform did not move, and that undo and redo restore the mesh exactly.
     **/
    void check(const std::vector<v3d::brep::Index>& moved) const {
        const Snapshot before(*cube->geometry());
        const v3d::type::Transform placed = cube->placement();
        drag();
        BOOST_REQUIRE_EQUAL(history->undoDepth(), 1U);
        const Snapshot after(*cube->geometry());

        for (v3d::brep::Index id = 0; id < cube->geometry()->vertexCount(); id++) {
            const bool chosen = std::find(moved.begin(), moved.end(), id) != moved.end();
            const glm::vec3 shift = after.points[id] - before.points[id];
            BOOST_CHECK_CLOSE(shift.x + 1.0F, chosen ? 1.5F : 1.0F, 1.0F);
            BOOST_CHECK_SMALL(shift.y, 0.0001F);
            BOOST_CHECK_SMALL(shift.z, 0.0001F);
        }
        BOOST_CHECK(v3d::editor::command::same(cube->placement(), placed));
        BOOST_CHECK(cube->translation() == placed.position);
        for (v3d::brep::Index face = 0; face < cube->geometry()->faceCount(); face++) {
            BOOST_CHECK_SMALL(glm::distance(cube->geometry()->face(face)->normal(), v3d::brep::newellNormal(*cube->geometry(), face)), 0.0001F);
        }

        // undo writes back what was stored, so the mesh is the same to the last bit
        history->undo();
        BOOST_CHECK(Snapshot(*cube->geometry()) == before);
        history->redo();
        BOOST_CHECK(Snapshot(*cube->geometry()) == after);
    }

    /**
     * The index of the cube's vertex at a corner.
     **/
    v3d::brep::Index corner(const glm::vec3& point) const {
        for (v3d::brep::Index id = 0; id < cube->geometry()->vertexCount(); id++) {
            if (glm::distance(cube->geometry()->vertex(id)->point(), point) < 0.0001F) {
                return id;
            }
        }
        return v3d::brep::INVALID_ID;
    }

    boost::shared_ptr<v3d::editor::scene::Scene> scene;
    boost::shared_ptr<v3d::editor::scene::item::Mesh> cube;
    boost::shared_ptr<v3d::editor::command::Stack> history;
    boost::shared_ptr<v3d::editor::tool::Transform> transformTool;
};

/**
 * An item a curve drives along x, which shows it a quarter unit along at frame 12, with auto key
 * on. The translate handles sit on it there.
 **/
struct Driven {
    explicit Driven(const boost::shared_ptr<v3d::editor::scene::item::Item>& driven) :
        scene(boost::make_shared<v3d::editor::scene::Scene>()),
        item(driven),
        history(boost::make_shared<v3d::editor::command::Stack>()),
        transformTool(tool(scene)) {
        item->selected(true);
        scene->add(item);
        v3d::animation::Curve curve;
        curve.set(1.0F, 0.25F);
        BOOST_REQUIRE(scene->curve(item->id(), "translation.x", curve));
        autoKey(true);
        transformTool->commands(history);
        transformTool->mode(v3d::editor::tool::Transform::Mode::Translate);
    }

    /** Turn auto key on or off, and set the frame, which drops every pending edit. **/
    void autoKey(bool on) const {
        scene->timeline({ .frame = 12, .autoKey = on });
        scene->frame(12);
    }

    /**
     * Drag a handle along an axis, through each of a list of distances from where it was grabbed.
     * @param grabbed how far from the pivot that is, in pixels. At 0 it is the centre handle
     **/
    void drag(const glm::vec2& axis, const std::vector<float>& pixels, float grabbed = 45.0F) const {
        const glm::vec2 handle = screen(*transformTool->view(), glm::vec3(0.25F, 0.0F, 0.0F)) + (grabbed * axis);
        transformTool->button(1, true, handle);
        BOOST_REQUIRE(transformTool->dragging());
        glm::vec2 last = handle;
        for (const float along : pixels) {
            last = handle + (along * axis);
            transformTool->motion(last);
        }
        transformTool->button(1, false, last);
    }

    /** The paths of the curves that have a key on frame 12. **/
    std::set<std::string> keyed() const {
        std::set<std::string> found;
        for (const auto& [path, curve] : scene->curves(item->id())) {
            if (curve.keys().back().frame == 12.0F) {
                found.insert(path);
            }
        }
        return found;
    }

    boost::shared_ptr<v3d::editor::scene::Scene> scene;
    boost::shared_ptr<v3d::editor::scene::item::Item> item;
    boost::shared_ptr<v3d::editor::command::Stack> history;
    boost::shared_ptr<v3d::editor::tool::Transform> transformTool;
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
 * A tool over a scene, in a front view, with no logger.
 **/
boost::shared_ptr<v3d::editor::tool::Transform> tool(const boost::shared_ptr<v3d::editor::scene::Scene>& scene) {
    boost::shared_ptr<v3d::editor::tool::Transform> transform =
        boost::make_shared<v3d::editor::tool::Transform>(scene, boost::shared_ptr<v3d::log::Logger>());
    transform->view(frontView());
    return transform;
}

/**
 * Where a world point lands in the front view.
 **/
glm::vec2 screen(const v3d::editor::view::ViewPort& view, const glm::vec3& point) {
    const boost::shared_ptr<v3d::type::camera::Camera> camera = view.camera();
    camera->createProjection();
    camera->createView();
    int viewport[4] = { 0, 0, 400, 400 };
    const glm::vec3 projected = camera->project(point, viewport);
    return glm::vec2(projected[0], projected[1]);
}

BOOST_AUTO_TEST_CASE(transform_tool_mode_test) {
    const boost::shared_ptr<v3d::editor::scene::Scene> scene = boost::make_shared<v3d::editor::scene::Scene>();
    const boost::shared_ptr<v3d::editor::tool::Transform> transform = tool(scene);

    // nothing is drawn until a mode asks for it, and the tool starts in the one that draws
    // nothing
    BOOST_CHECK(transform->mode() == v3d::editor::tool::Transform::Mode::None);
    BOOST_CHECK(!transform->manipulator());

    transform->mode(v3d::editor::tool::Transform::Mode::Translate);
    BOOST_CHECK(transform->mode() == v3d::editor::tool::Transform::Mode::Translate);
    BOOST_CHECK(transform->manipulator());

    transform->mode(v3d::editor::tool::Transform::Mode::Rotate);
    BOOST_CHECK(transform->mode() == v3d::editor::tool::Transform::Mode::Rotate);

    transform->mode(v3d::editor::tool::Transform::Mode::Scale);
    BOOST_CHECK(transform->mode() == v3d::editor::tool::Transform::Mode::Scale);

    transform->mode(v3d::editor::tool::Transform::Mode::None);
    BOOST_CHECK(transform->mode() == v3d::editor::tool::Transform::Mode::None);
}

BOOST_AUTO_TEST_CASE(transform_tool_mode_names_test) {
    // every mode has one name, which no other mode has, and the one with no manipulator selects
    std::set<std::string> names;
    std::set<v3d::editor::tool::Transform::Mode> modes;
    for (const v3d::editor::tool::Transform::NamedMode& named : v3d::editor::tool::transformModes()) {
        BOOST_CHECK(names.insert(named.name).second);
        BOOST_CHECK(modes.insert(named.mode).second);
        BOOST_CHECK_EQUAL(std::string(v3d::editor::tool::transformModeName(named.mode)), named.name);
    }
    BOOST_CHECK_EQUAL(modes.size(), 4U);
    BOOST_CHECK_EQUAL(std::string(v3d::editor::tool::transformModeName(v3d::editor::tool::Transform::Mode::None)), "select");
}

BOOST_AUTO_TEST_CASE(transform_tool_drag_test) {
    const boost::shared_ptr<v3d::editor::scene::Scene> scene = boost::make_shared<v3d::editor::scene::Scene>();
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> cube = boost::make_shared<v3d::editor::scene::item::Mesh>(v3d::brep::cube());
    cube->selected(true);
    scene->add(cube);

    const boost::shared_ptr<v3d::editor::tool::Transform> transform = tool(scene);
    transform->mode(v3d::editor::tool::Transform::Mode::Translate);

    // a press on the x handle grabs it, and the press goes to this tool rather than to the
    // one that selects
    transform->button(1, true, glm::vec2(centre.x + 45.0F, centre.y));
    BOOST_CHECK_EQUAL(transform->dragging(), true);
    BOOST_CHECK(transform->manipulator()->axis() == v3d::editor::manipulator::Manipulator::Axis::X);

    transform->motion(glm::vec2(centre.x + 145.0F, centre.y));
    BOOST_CHECK_CLOSE(cube->translation().x, 0.5F, 0.5F);

    // and the release ends it
    transform->button(1, false, glm::vec2(centre.x + 145.0F, centre.y));
    BOOST_CHECK_EQUAL(transform->dragging(), false);

    // a motion after the release moves nothing
    transform->motion(glm::vec2(centre.x, centre.y));
    BOOST_CHECK_CLOSE(cube->translation().x, 0.5F, 0.5F);
}

BOOST_AUTO_TEST_CASE(transform_tool_miss_test) {
    const boost::shared_ptr<v3d::editor::scene::Scene> scene = boost::make_shared<v3d::editor::scene::Scene>();
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> cube = boost::make_shared<v3d::editor::scene::item::Mesh>(v3d::brep::cube());
    cube->selected(true);
    scene->add(cube);

    const boost::shared_ptr<v3d::editor::tool::Transform> transform = tool(scene);
    transform->mode(v3d::editor::tool::Transform::Mode::Translate);

    // a press away from every handle is not a drag, so the same press can go on to select
    transform->button(1, true, glm::vec2(30.0F, 370.0F));
    BOOST_CHECK_EQUAL(transform->dragging(), false);
    transform->motion(glm::vec2(60.0F, 340.0F));
    BOOST_CHECK_SMALL(cube->translation().x, 0.001F);

    // neither is a press with nothing selected, however good the aim
    scene->deselect();
    transform->button(1, true, centre);
    BOOST_CHECK_EQUAL(transform->dragging(), false);
}

/**
 * The tool takes a press on a handle of the selection, and no other, so a router offers the
 * rest to the select tool. Asking changes nothing: no drag starts.
 **/
BOOST_AUTO_TEST_CASE(transform_tool_takes_a_press_on_a_handle_test) {
    const boost::shared_ptr<v3d::editor::scene::Scene> scene = boost::make_shared<v3d::editor::scene::Scene>();
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> cube = boost::make_shared<v3d::editor::scene::item::Mesh>(v3d::brep::cube());
    cube->selected(true);
    scene->add(cube);

    const boost::shared_ptr<v3d::editor::tool::Transform> transform = tool(scene);
    transform->mode(v3d::editor::tool::Transform::Mode::Translate);

    BOOST_CHECK(transform->takes(glm::vec2(centre.x + 45.0F, centre.y)));
    BOOST_CHECK(!transform->takes(glm::vec2(30.0F, 370.0F)));
    BOOST_CHECK(!transform->dragging());

    // with no mode there are no handles, and with nothing selected there is nothing to move
    transform->mode(v3d::editor::tool::Transform::Mode::None);
    BOOST_CHECK(!transform->takes(glm::vec2(centre.x + 45.0F, centre.y)));
    transform->mode(v3d::editor::tool::Transform::Mode::Translate);
    scene->deselect();
    BOOST_CHECK(!transform->takes(glm::vec2(centre.x + 45.0F, centre.y)));
}

/**
 * A view that hides handles has none to press, hover or drag.
 **/
BOOST_AUTO_TEST_CASE(transform_tool_hidden_handles_test) {
    const boost::shared_ptr<v3d::editor::scene::Scene> scene = boost::make_shared<v3d::editor::scene::Scene>();
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> cube = boost::make_shared<v3d::editor::scene::item::Mesh>(v3d::brep::cube());
    cube->selected(true);
    scene->add(cube);

    const boost::shared_ptr<v3d::editor::tool::Transform> transform = tool(scene);
    transform->mode(v3d::editor::tool::Transform::Mode::Translate);
    transform->view()->show(v3d::editor::view::ViewPort::SHOW_HANDLE, false);

    const glm::vec2 handle(centre.x + 45.0F, centre.y);
    BOOST_CHECK(!transform->takes(handle));
    transform->button(1, true, handle);
    BOOST_CHECK(!transform->dragging());
    transform->motion(glm::vec2(handle.x + 40.0F, handle.y));
    BOOST_CHECK_SMALL(cube->translation().x, 0.001F);
}

BOOST_AUTO_TEST_CASE(transform_tool_mode_change_test) {
    const boost::shared_ptr<v3d::editor::scene::Scene> scene = boost::make_shared<v3d::editor::scene::Scene>();
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> cube = boost::make_shared<v3d::editor::scene::item::Mesh>(v3d::brep::cube());
    cube->selected(true);
    scene->add(cube);

    const boost::shared_ptr<v3d::editor::tool::Transform> transform = tool(scene);
    transform->mode(v3d::editor::tool::Transform::Mode::Translate);
    transform->button(1, true, glm::vec2(centre.x + 45.0F, centre.y));
    BOOST_CHECK_EQUAL(transform->dragging(), true);

    // the handle being dragged is about to stop existing, so the drag goes with it
    transform->mode(v3d::editor::tool::Transform::Mode::Rotate);
    BOOST_CHECK_EQUAL(transform->dragging(), false);
    transform->motion(glm::vec2(centre.x + 145.0F, centre.y));
    BOOST_CHECK_SMALL(cube->translation().x, 0.001F);
}

BOOST_AUTO_TEST_CASE(transform_tool_history_test) {
    const boost::shared_ptr<v3d::editor::scene::Scene> scene = boost::make_shared<v3d::editor::scene::Scene>();
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> cube = boost::make_shared<v3d::editor::scene::item::Mesh>(v3d::brep::cube());
    cube->selected(true);
    scene->add(cube);

    const boost::shared_ptr<v3d::editor::command::Stack> history = boost::make_shared<v3d::editor::command::Stack>();
    const boost::shared_ptr<v3d::editor::tool::Transform> transform = tool(scene);
    transform->commands(history);
    transform->mode(v3d::editor::tool::Transform::Mode::Translate);

    // one gesture is one undoable unit, however many motion events it took
    transform->button(1, true, glm::vec2(centre.x + 45.0F, centre.y));
    transform->motion(glm::vec2(centre.x + 95.0F, centre.y));
    transform->motion(glm::vec2(centre.x + 145.0F, centre.y));
    BOOST_CHECK_EQUAL(history->undoDepth(), 0U);

    transform->button(1, false, glm::vec2(centre.x + 145.0F, centre.y));
    BOOST_CHECK_EQUAL(history->undoDepth(), 1U);
    BOOST_CHECK_CLOSE(cube->translation().x, 0.5F, 0.5F);

    const boost::shared_ptr<v3d::editor::command::Command> undone = history->undo();
    BOOST_CHECK(undone);
    BOOST_CHECK_EQUAL(undone->name(), "translate");
    BOOST_CHECK_SMALL(cube->translation().x, 0.001F);

    history->redo();
    BOOST_CHECK_CLOSE(cube->translation().x, 0.5F, 0.5F);
}

BOOST_AUTO_TEST_CASE(transform_tool_auto_key_test) {
    const boost::shared_ptr<v3d::editor::scene::Scene> scene = boost::make_shared<v3d::editor::scene::Scene>();
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> cube = boost::make_shared<v3d::editor::scene::item::Mesh>(v3d::brep::cube());
    cube->selected(true);
    scene->add(cube);
    scene->timeline({ .frame = 12, .autoKey = true });

    const boost::shared_ptr<v3d::editor::command::Stack> history = boost::make_shared<v3d::editor::command::Stack>();
    const boost::shared_ptr<v3d::editor::tool::Transform> transform = tool(scene);
    transform->commands(history);
    transform->mode(v3d::editor::tool::Transform::Mode::Translate);

    // with auto key on, a gesture keys what it moved at the current frame, in the same change
    transform->button(1, true, glm::vec2(centre.x + 45.0F, centre.y));
    transform->motion(glm::vec2(centre.x + 145.0F, centre.y));
    transform->button(1, false, glm::vec2(centre.x + 145.0F, centre.y));
    BOOST_CHECK_EQUAL(history->undoDepth(), 1U);
    const v3d::editor::scene::Curves curves = scene->curves(cube->id());
    BOOST_REQUIRE(curves.contains("translation.x"));
    BOOST_CHECK(!curves.contains("scale.x"));
    BOOST_CHECK_EQUAL(curves.at("translation.x").keys()[0].frame, 12.0F);
    BOOST_CHECK_CLOSE(curves.at("translation.x").keys()[0].value, 0.5F, 0.5F);

    // one undo takes back the key and the move
    BOOST_CHECK_EQUAL(history->undo()->name(), "translate");
    BOOST_CHECK(scene->curves(cube->id()).empty());
    BOOST_CHECK_SMALL(cube->translation().x, 0.001F);
}

/**
 * @return an unplaced cube and an unplaced 2D joint, which a drag handles in different ways
 **/
std::vector<boost::shared_ptr<v3d::editor::scene::item::Item>> bothKinds() {
    return { boost::make_shared<v3d::editor::scene::item::Mesh>(v3d::brep::cube()), boost::make_shared<v3d::editor::scene::item::flat::Joint>() };
}

/**
 * A drag along one axis keys that axis alone. It keys neither the axis a curve drives, though the
 * item holds another number there, nor a turn or a scale that rounding could reach.
 **/
BOOST_AUTO_TEST_CASE(transform_tool_keys_the_dragged_axis_test) {
    const glm::vec2 up(0.0F, -1.0F);
    for (const boost::shared_ptr<v3d::editor::scene::item::Item>& item : bothKinds()) {
        const Driven driven(item);
        item->rotation(glm::normalize(glm::angleAxis(0.7F, glm::normalize(glm::vec3(1.0F, 2.0F, 3.0F)))));
        driven.autoKey(true);
        driven.drag(up, { 30.0F, 70.0F, 100.0F });
        BOOST_CHECK(driven.keyed() == std::set<std::string>({ "translation.y" }));
        BOOST_CHECK_CLOSE(driven.scene->curves(item->id()).at("translation.y").keys()[0].value, 0.5F, 0.5F);
        BOOST_CHECK_EQUAL(driven.history->undoDepth(), 1U);

        // the centre handle moves both ways, and here the cursor goes up alone
        driven.history->undo();
        driven.drag(up, { 13.0F, 71.0F, 100.0F }, 0.0F);
        BOOST_CHECK(driven.keyed() == std::set<std::string>({ "translation.y" }));
    }

    // beneath a parent turned a quarter, a drag up the world is along the item's own x
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> cube = boost::make_shared<v3d::editor::scene::item::Mesh>(v3d::brep::cube());
    const Driven driven(cube);
    const boost::shared_ptr<v3d::editor::scene::item::Group> group = boost::make_shared<v3d::editor::scene::item::Group>();
    group->rotation(glm::angleAxis(-glm::half_pi<float>(), glm::vec3(0.0F, 0.0F, 1.0F)));
    group->translation(glm::vec3(0.25F, 0.25F, 0.0F));
    driven.scene->add(group);
    BOOST_REQUIRE(driven.scene->parent(cube->id(), group->id()));
    driven.autoKey(true);
    driven.drag(glm::vec2(1.0F, 0.0F), { 30.0F, 70.0F, 100.0F });
    BOOST_CHECK(driven.keyed() == std::set<std::string>({ "translation.y" }));
    BOOST_CHECK_CLOSE(driven.scene->curves(cube->id()).at("translation.y").keys()[0].value, 0.5F, 0.5F);
}

/**
 * A drag that ends exactly where the item was held has moved it from where a curve showed it, and
 * is keyed. With auto key off nothing is left of it, so there is no step to undo.
 **/
BOOST_AUTO_TEST_CASE(transform_tool_drags_to_where_it_was_held_test) {
    const glm::vec2 right(1.0F, 0.0F);
    for (const boost::shared_ptr<v3d::editor::scene::item::Item>& item : bothKinds()) {
        const Driven driven(item);
        driven.drag(right, { 100.0F });
        const v3d::editor::command::Stand end = v3d::editor::command::standOf(*item);
        driven.history->undo();
        v3d::editor::command::stand(item.get(), end);

        driven.autoKey(false);
        driven.drag(right, { 100.0F });
        BOOST_CHECK_EQUAL(driven.history->undoDepth(), 0U);
        BOOST_CHECK(driven.keyed().empty());

        driven.autoKey(true);
        driven.drag(right, { 100.0F });
        BOOST_CHECK_EQUAL(driven.history->undoDepth(), 1U);
        BOOST_CHECK(driven.keyed() == std::set<std::string>({ "translation.x" }));
        BOOST_CHECK_CLOSE(driven.scene->curves(item->id()).at("translation.x").sample(12.0F), 0.75F, 0.5F);
    }
}

/**
 * A drag that comes back to where it began is no change, though a curve shows the item elsewhere
 * than it is held. The item is given back what it held.
 **/
BOOST_AUTO_TEST_CASE(transform_tool_drags_back_to_where_it_was_shown_test) {
    for (const boost::shared_ptr<v3d::editor::scene::item::Item>& item : bothKinds()) {
        const Driven driven(item);
        const v3d::editor::command::Stand held = v3d::editor::command::standOf(*item);
        for (const std::vector<float>& pixels : { std::vector<float>(), std::vector<float>({ 60.0F, 0.0F }) }) {
            driven.drag(glm::vec2(1.0F, 0.0F), pixels);
            BOOST_CHECK_EQUAL(driven.history->undoDepth(), 0U);
            BOOST_CHECK(driven.keyed().empty());
            const v3d::editor::command::Stand now = v3d::editor::command::standOf(*item);
            BOOST_CHECK(now.placement.position == held.placement.position);
            BOOST_CHECK(now.flat == held.flat);
        }
    }
}

BOOST_AUTO_TEST_CASE(transform_tool_no_gesture_test) {
    const boost::shared_ptr<v3d::editor::scene::Scene> scene = boost::make_shared<v3d::editor::scene::Scene>();
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> cube = boost::make_shared<v3d::editor::scene::item::Mesh>(v3d::brep::cube());
    cube->selected(true);
    scene->add(cube);

    const boost::shared_ptr<v3d::editor::command::Stack> history = boost::make_shared<v3d::editor::command::Stack>();
    const boost::shared_ptr<v3d::editor::tool::Transform> transform = tool(scene);
    transform->commands(history);
    transform->mode(v3d::editor::tool::Transform::Mode::Translate);

    // a handle grabbed and let go without moving changed nothing, so there is nothing to undo
    transform->button(1, true, glm::vec2(centre.x + 45.0F, centre.y));
    transform->button(1, false, glm::vec2(centre.x + 45.0F, centre.y));
    BOOST_CHECK_EQUAL(history->undoDepth(), 0U);

    // neither does a press that took no handle
    transform->button(1, true, glm::vec2(30.0F, 370.0F));
    transform->button(1, false, glm::vec2(30.0F, 370.0F));
    BOOST_CHECK_EQUAL(history->undoDepth(), 0U);
}

BOOST_AUTO_TEST_CASE(transform_tool_abandoned_gesture_test) {
    const boost::shared_ptr<v3d::editor::scene::Scene> scene = boost::make_shared<v3d::editor::scene::Scene>();
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> cube = boost::make_shared<v3d::editor::scene::item::Mesh>(v3d::brep::cube());
    cube->selected(true);
    scene->add(cube);

    const boost::shared_ptr<v3d::editor::command::Stack> history = boost::make_shared<v3d::editor::command::Stack>();
    const boost::shared_ptr<v3d::editor::tool::Transform> transform = tool(scene);
    transform->commands(history);
    transform->mode(v3d::editor::tool::Transform::Mode::Translate);

    transform->button(1, true, glm::vec2(centre.x + 45.0F, centre.y));
    transform->motion(glm::vec2(centre.x + 145.0F, centre.y));

    // the mode change drops the drag, but what it already wrote to the mesh stays, so it
    // has to be recorded in the history
    transform->mode(v3d::editor::tool::Transform::Mode::Rotate);
    BOOST_CHECK_EQUAL(history->undoDepth(), 1U);
    BOOST_CHECK_EQUAL(history->undo()->name(), "translate");
    BOOST_CHECK_SMALL(cube->translation().x, 0.001F);
}

BOOST_AUTO_TEST_CASE(transform_tool_set_translate_test) {
    const TwoCubes cubes;
    cubes.gesture(v3d::editor::tool::Transform::Mode::Translate, glm::vec2(centre.x + 45.0F, centre.y), glm::vec2(centre.x + 145.0F, centre.y));
    BOOST_CHECK_SMALL(cubes.left->translation().x, 0.01F);
    BOOST_CHECK_CLOSE(cubes.right->translation().x, 1.0F, 1.0F);
}

BOOST_AUTO_TEST_CASE(transform_tool_set_rotate_test) {
    const TwoCubes cubes;
    // the z ring, which faces this view, is ninety pixels round the pivot
    cubes.gesture(v3d::editor::tool::Transform::Mode::Rotate, glm::vec2(centre.x + 90.0F, centre.y), glm::vec2(centre.x, centre.y + 90.0F));
    BOOST_CHECK_CLOSE(cubes.left->translation().y, 0.5F, 0.5F);
    BOOST_CHECK_CLOSE(cubes.right->translation().y, -0.5F, 0.5F);
}

/**
 * Turning a joint at a turned rest with the z ring swings the joint beneath it round, as one change
 * that undo takes back.
 **/
BOOST_AUTO_TEST_CASE(transform_tool_turns_a_joint_test) {
    const boost::shared_ptr<v3d::editor::scene::Scene> scene = boost::make_shared<v3d::editor::scene::Scene>();
    const boost::shared_ptr<v3d::editor::scene::item::Joint> joint = boost::make_shared<v3d::editor::scene::item::Joint>();
    const boost::shared_ptr<v3d::editor::scene::item::Joint> beneath = boost::make_shared<v3d::editor::scene::item::Joint>();
    joint->rest({ .position = glm::vec3(0.25F, 0.0F, 0.0F), .rotation = glm::angleAxis(glm::half_pi<float>(), glm::vec3(0.0F, 1.0F, 0.0F)) });
    beneath->rest({ .position = glm::vec3(0.0F, 0.5F, 0.0F) });
    scene->add(joint);
    scene->add(beneath);
    BOOST_REQUIRE(scene->parent(beneath->id(), joint->id()));
    joint->selected(true);
    const auto place = [&scene](const boost::shared_ptr<v3d::editor::scene::item::Joint>& of) {
        return glm::vec3(scene->evaluate().placed(of->id()).world[3]);
    };
    BOOST_CHECK_SMALL(glm::distance(place(beneath), glm::vec3(0.25F, 0.5F, 0.0F)), 0.0001F);

    const boost::shared_ptr<v3d::editor::command::Stack> history = boost::make_shared<v3d::editor::command::Stack>();
    const boost::shared_ptr<v3d::editor::tool::Transform> transform = tool(scene);
    transform->commands(history);
    transform->mode(v3d::editor::tool::Transform::Mode::Rotate);
    // the ring is ninety pixels round the joint, and the drag is a quarter turn clockwise
    const glm::vec2 pivot = screen(*transform->view(), place(joint));
    transform->button(1, true, pivot + glm::vec2(90.0F, 0.0F));
    transform->motion(pivot + glm::vec2(0.0F, 90.0F));
    transform->button(1, false, pivot + glm::vec2(0.0F, 90.0F));
    BOOST_REQUIRE_EQUAL(history->undoDepth(), 1U);
    BOOST_CHECK_SMALL(glm::distance(place(joint), glm::vec3(0.25F, 0.0F, 0.0F)), 0.001F);
    BOOST_CHECK_SMALL(glm::distance(place(beneath), glm::vec3(0.75F, 0.0F, 0.0F)), 0.001F);

    history->undo();
    BOOST_CHECK_SMALL(glm::distance(place(beneath), glm::vec3(0.25F, 0.5F, 0.0F)), 0.0001F);
}

/**
 * Turning a 2D joint is one change of its own angle, which auto key keys alone. A number a curve
 * drives and the drag leaves is not keyed.
 **/
BOOST_AUTO_TEST_CASE(transform_tool_turns_a_flat_joint_test) {
    namespace flat = v3d::editor::scene::item::flat;
    const boost::shared_ptr<v3d::editor::scene::Scene> scene = boost::make_shared<v3d::editor::scene::Scene>();
    const boost::shared_ptr<flat::Joint> joint = boost::make_shared<flat::Joint>();
    const flat::Pose held{ .own = { .rotation = 350.0F, .shear = glm::vec2(0.0F, 5.0F) }, .rest = { .rotation = 10.0F } };
    joint->pose(held);
    joint->selected(true);
    scene->add(joint);
    v3d::animation::Curve curve;
    curve.set(1.0F, 0.25F);
    BOOST_REQUIRE(scene->curve(joint->id(), "translation.x", curve));
    scene->timeline({ .frame = 12, .autoKey = true });

    const boost::shared_ptr<v3d::editor::command::Stack> history = boost::make_shared<v3d::editor::command::Stack>();
    const boost::shared_ptr<v3d::editor::tool::Transform> transform = tool(scene);
    transform->commands(history);
    transform->mode(v3d::editor::tool::Transform::Mode::Rotate);
    // the curve puts the joint a quarter unit along, and its ring is ninety pixels round it there
    const glm::vec2 pivot = screen(*transform->view(), glm::vec3(0.25F, 0.0F, 0.0F));

    // a press and a release with no drag change nothing
    transform->button(1, true, pivot + glm::vec2(90.0F, 0.0F));
    transform->button(1, false, pivot + glm::vec2(90.0F, 0.0F));
    BOOST_CHECK_EQUAL(history->undoDepth(), 0U);
    BOOST_CHECK(joint->pose() == held);

    // up the screen is counter-clockwise, and the angle goes on past the turn it held
    transform->button(1, true, pivot + glm::vec2(90.0F, 0.0F));
    transform->motion(pivot + glm::vec2(64.0F, -64.0F));
    transform->motion(pivot + glm::vec2(0.0F, -90.0F));
    transform->button(1, false, pivot + glm::vec2(0.0F, -90.0F));
    BOOST_REQUIRE_EQUAL(history->undoDepth(), 1U);
    BOOST_CHECK_CLOSE(joint->pose().own.rotation, 440.0F, 0.01F);
    BOOST_CHECK(joint->pose().own.scale == held.own.scale);
    BOOST_CHECK(joint->pose().own.shear == held.own.shear);
    BOOST_CHECK(joint->pose().rest == held.rest);
    const v3d::editor::scene::Curves curves = scene->curves(joint->id());
    BOOST_CHECK_EQUAL(curves.size(), 2U);
    BOOST_REQUIRE(curves.contains("rotation"));
    BOOST_CHECK_EQUAL(curves.at("rotation").keys()[0].frame, 12.0F);
    BOOST_CHECK_CLOSE(curves.at("rotation").keys()[0].value, 440.0F, 0.01F);
    BOOST_CHECK_EQUAL(curves.at("translation.x").keys().size(), 1U);

    BOOST_CHECK_EQUAL(history->undo()->name(), "rotate");
    BOOST_CHECK(joint->pose() == held);
    BOOST_CHECK(!scene->curves(joint->id()).contains("rotation"));
    history->redo();
    BOOST_CHECK_CLOSE(joint->pose().own.rotation, 440.0F, 0.01F);
}

BOOST_AUTO_TEST_CASE(transform_tool_set_scale_test) {
    const TwoCubes cubes;
    cubes.gesture(v3d::editor::tool::Transform::Mode::Scale, glm::vec2(centre.x + 45.0F, centre.y), glm::vec2(centre.x + 135.0F, centre.y));
    BOOST_CHECK_CLOSE(cubes.left->translation().x, -1.0F, 1.0F);
    BOOST_CHECK_CLOSE(cubes.right->translation().x, 1.0F, 1.0F);
}

BOOST_AUTO_TEST_CASE(transform_tool_set_kept_test) {
    const TwoCubes cubes;
    cubes.transformTool->mode(v3d::editor::tool::Transform::Mode::Translate);

    // a drag moves the set it grabbed, whatever happens to the selection mid gesture
    cubes.transformTool->button(1, true, glm::vec2(centre.x + 45.0F, centre.y));
    cubes.right->selected(false);
    cubes.transformTool->motion(glm::vec2(centre.x + 145.0F, centre.y));
    cubes.transformTool->button(1, false, glm::vec2(centre.x + 145.0F, centre.y));
    BOOST_CHECK_CLOSE(cubes.right->translation().x, 1.0F, 1.0F);
    cubes.history->undo();
    BOOST_CHECK_CLOSE(cubes.right->translation().x, 0.5F, 0.5F);
}

BOOST_AUTO_TEST_CASE(transform_tool_vertex_test) {
    const Components components(v3d::editor::selection::SelectMask::Vertex);
    const v3d::brep::Index vertex = components.corner(glm::vec3(0.5F, 0.5F, -0.5F));
    components.scene->components().select(components.cube->id(), v3d::editor::scene::item::Component::Vertex, vertex, true);
    components.check({vertex});
}

BOOST_AUTO_TEST_CASE(transform_tool_edge_test) {
    const Components components(v3d::editor::selection::SelectMask::Edge);
    const v3d::brep::Index from = components.corner(glm::vec3(0.5F, -0.5F, -0.5F));
    const v3d::brep::Index to = components.corner(glm::vec3(0.5F, 0.5F, -0.5F));
    // the half edge that ends at one corner and follows one that ends at the other
    bool found = false;
    for (v3d::brep::Index id = 0; id < components.cube->geometry()->edgeCount() && !found; id++) {
        const v3d::brep::HalfEdge* edge = components.cube->geometry()->edge(id);
        if (edge->vertex() == from && components.cube->geometry()->edge(edge->next())->vertex() == to) {
            components.scene->components().select(components.cube->id(), v3d::editor::scene::item::Component::Edge, edge->next(), true);
            found = true;
        }
    }
    BOOST_REQUIRE(found);
    components.check({from, to});
}

BOOST_AUTO_TEST_CASE(transform_tool_face_test) {
    const Components components(v3d::editor::selection::SelectMask::Face);
    std::vector<v3d::brep::Index> front;
    for (v3d::brep::Index face = 0; face < components.cube->geometry()->faceCount() && front.empty(); face++) {
        std::vector<v3d::brep::Index> corners;
        for (const v3d::brep::Index edge : v3d::brep::faceLoop(*components.cube->geometry(), face)) {
            const v3d::brep::Index vertex = components.cube->geometry()->edge(edge)->vertex();
            if (components.cube->geometry()->vertex(vertex)->point().z < -0.49F) {
                corners.push_back(vertex);
            }
        }
        if (corners.size() == 4) {
            components.scene->components().select(components.cube->id(), v3d::editor::scene::item::Component::Face, face, true);
            front = corners;
        }
    }
    BOOST_REQUIRE_EQUAL(front.size(), 4U);
    components.check(front);
}

BOOST_AUTO_TEST_CASE(transform_tool_component_no_gesture_test) {
    const Components components(v3d::editor::selection::SelectMask::Vertex);
    components.scene->components().select(components.cube->id(), v3d::editor::scene::item::Component::Vertex, components.corner(glm::vec3(0.5F, 0.5F, -0.5F)), true);

    // a handle grabbed and let go without moving changed nothing
    const glm::vec2 handle = screen(*components.transformTool->view(), components.transformTool->target().pivot()) +
        glm::vec2(45.0F, 0.0F);
    components.transformTool->motion(handle);
    components.transformTool->button(1, true, handle);
    components.transformTool->button(1, false, handle);
    BOOST_CHECK_EQUAL(components.history->undoDepth(), 0U);

    // with no component selected there are no handles to grab
    components.scene->components().clear(components.cube->id());
    BOOST_CHECK(components.transformTool->target().empty());
}

BOOST_AUTO_TEST_CASE(transform_tool_mask_change_test) {
    const Components components(v3d::editor::selection::SelectMask::Vertex);
    const v3d::brep::Index vertex = components.corner(glm::vec3(0.5F, 0.5F, -0.5F));
    components.scene->components().select(components.cube->id(), v3d::editor::scene::item::Component::Vertex, vertex, true);
    const glm::vec3 start = components.cube->geometry()->vertex(vertex)->point();

    const glm::vec2 handle = screen(*components.transformTool->view(), components.transformTool->target().pivot()) +
        glm::vec2(45.0F, 0.0F);
    components.transformTool->motion(handle);
    components.transformTool->button(1, true, handle);
    components.transformTool->motion(handle + glm::vec2(100.0F, 0.0F));

    // a mask change ends the drag, and what it already moved is recorded
    components.transformTool->mask(v3d::editor::selection::SelectMask::Object);
    BOOST_CHECK_EQUAL(components.transformTool->dragging(), false);
    BOOST_REQUIRE_EQUAL(components.history->undoDepth(), 1U);
    components.history->undo();
    BOOST_CHECK(components.cube->geometry()->vertex(vertex)->point() == start);

    // and the handles now move the object
    BOOST_CHECK_EQUAL(components.transformTool->target().components(), false);
}

BOOST_AUTO_TEST_CASE(transform_tool_curve_handle_test) {
    // one selected Bezier curve of two points with automatic handles, and its first point's
    // right handle selected
    v3d::curve::Bezier bezier;
    bezier.points.push_back({ .position = { -0.5F, 0.0F, 0.0F } });
    bezier.points.push_back({ .position = { 0.5F, 0.0F, 0.0F } });
    const boost::shared_ptr<v3d::curve::Curves> curves = boost::make_shared<v3d::curve::Curves>();
    BOOST_REQUIRE(curves->add({ .shape = bezier }).has_value());
    const boost::shared_ptr<v3d::editor::scene::Scene> scene = boost::make_shared<v3d::editor::scene::Scene>();
    const boost::shared_ptr<v3d::editor::scene::item::Curve> curve = boost::make_shared<v3d::editor::scene::item::Curve>(curves);
    curve->selected(true);
    scene->add(curve);
    scene->components().select(curve->id(), v3d::editor::scene::item::Component::Handle, 1, true);
    const boost::shared_ptr<v3d::editor::command::Stack> history = boost::make_shared<v3d::editor::command::Stack>();
    const boost::shared_ptr<v3d::editor::tool::Transform> transformTool = tool(scene);
    transformTool->commands(history);
    transformTool->mask(v3d::editor::selection::SelectMask::Handle);
    transformTool->mode(v3d::editor::tool::Transform::Mode::Translate);
    const v3d::curve::Curve before = curves->curve(0);
    const glm::vec3 grabbed = std::get<v3d::curve::Bezier>(before.shape).points[0].right;

    // the handles sit on the selected handle, and a drag of the x handle moves it half a unit
    BOOST_CHECK_SMALL(glm::distance(transformTool->target().pivot(), grabbed), 0.0001F);
    const glm::vec2 handle = screen(*transformTool->view(), grabbed) + glm::vec2(45.0F, 0.0F);
    transformTool->motion(handle);
    transformTool->button(1, true, handle);
    transformTool->motion(handle + glm::vec2(100.0F, 0.0F));
    transformTool->button(1, false, handle + glm::vec2(100.0F, 0.0F));
    BOOST_REQUIRE_EQUAL(history->undoDepth(), 1U);
    const v3d::curve::Curve after = curves->curve(0);
    const v3d::curve::BezierPoint& moved = std::get<v3d::curve::Bezier>(after.shape).points[0];
    BOOST_CHECK_CLOSE(moved.right.x - grabbed.x + 1.0F, 1.5F, 1.0F);
    BOOST_CHECK(moved.rightType == v3d::curve::Handle::Aligned);
    BOOST_CHECK(moved.position == glm::vec3(-0.5F, 0.0F, 0.0F));

    // undo puts back the curve as it was, with the handle's type
    history->undo();
    BOOST_CHECK(curves->curve(0) == before);
    history->redo();
    BOOST_CHECK(curves->curve(0) == after);
}

/**
 * With joints moved alone, a drag moves the joint and neither the mesh that follows it nor the
 * joint beneath it. It is one change, it leaves the joint's own numbers, and it sets no key.
 **/
BOOST_AUTO_TEST_CASE(transform_tool_moves_joints_alone_test) {
    const boost::shared_ptr<v3d::editor::scene::Scene> scene = boost::make_shared<v3d::editor::scene::Scene>();
    const v3d::editor::test::Limb limb(scene);
    // the elbow is in the middle of the view
    limb.spine->translation(-limb.at(*limb.elbow));
    v3d::editor::scene::Timeline timeline = scene->timeline();
    timeline.autoKey = true;
    scene->timeline(timeline);
    limb.elbow->selected(true);
    const std::vector<glm::vec3> shown = limb.points();
    const glm::vec3 wrist = limb.at(*limb.wrist);
    const v3d::type::Transform own = limb.elbow->placement();
    const boost::shared_ptr<v3d::editor::command::Stack> history = boost::make_shared<v3d::editor::command::Stack>();
    const boost::shared_ptr<v3d::editor::tool::Transform> transformTool = tool(scene);
    transformTool->commands(history);
    transformTool->mode(v3d::editor::tool::Transform::Mode::Translate);
    transformTool->alone(true);

    const glm::vec2 handle = centre + glm::vec2(45.0F, 0.0F);
    transformTool->motion(handle);
    transformTool->button(1, true, handle);
    for (const float along : { 30.0F, 70.0F, 100.0F }) {
        transformTool->motion(handle + glm::vec2(along, 0.0F));
        BOOST_CHECK_SMALL(v3d::editor::test::apart(limb.points(), shown), 2e-5F);
    }
    transformTool->button(1, false, handle + glm::vec2(100.0F, 0.0F));
    const glm::vec3 there = limb.at(*limb.elbow);
    BOOST_CHECK_SMALL(glm::distance(there, glm::vec3(0.5F, 0.0F, 0.0F)), 0.01F);
    BOOST_CHECK_SMALL(glm::distance(limb.at(*limb.wrist), wrist), 1e-5F);
    BOOST_CHECK(v3d::editor::command::same(limb.elbow->placement(), own));
    BOOST_CHECK(scene->curves(limb.elbow->id()).empty());

    BOOST_REQUIRE_EQUAL(history->undoDepth(), 1U);
    history->undo();
    BOOST_CHECK_SMALL(glm::distance(limb.at(*limb.elbow), glm::vec3(0.0F)), 1e-5F);
    BOOST_CHECK(limb.points() == shown);
    history->redo();
    BOOST_CHECK(limb.at(*limb.elbow) == there);

    // a mesh selected with the joint is moved as it always is, and so is the joint
    limb.sleeve->selected(true);
    transformTool->motion(handle);
    transformTool->button(1, true, screen(*transformTool->view(), transformTool->target().pivot()) + glm::vec2(45.0F, 0.0F));
    transformTool->motion(screen(*transformTool->view(), transformTool->target().pivot()) + glm::vec2(95.0F, 0.0F));
    transformTool->button(1, false, handle);
    BOOST_CHECK(!v3d::editor::command::same(limb.elbow->placement(), own));
}

/**
 * A drag of a joint alone moves the rest of one that a constraint holds by as much as the cursor
 * goes, though the joint is shown where the constraint holds it.
 **/
BOOST_AUTO_TEST_CASE(transform_tool_moves_a_posed_joint_alone_test) {
    const boost::shared_ptr<v3d::editor::scene::Scene> scene = boost::make_shared<v3d::editor::scene::Scene>();
    const v3d::editor::test::Limb limb(scene);
    const boost::shared_ptr<v3d::editor::scene::item::Group> goal = boost::make_shared<v3d::editor::scene::item::Group>();
    scene->add(goal);
    v3d::editor::test::hold(scene.get(), *limb.elbow, *goal);
    limb.elbow->selected(true);
    const auto own = [&]() {
        return glm::vec3(v3d::editor::scene::evaluation::unsolved(*scene, scene->evaluate()).placed(limb.elbow->id()).world[3]);
    };
    const glm::vec3 before = own();
    const v3d::type::Transform rest = limb.elbow->rest();
    const boost::shared_ptr<v3d::editor::command::Stack> history = boost::make_shared<v3d::editor::command::Stack>();
    const boost::shared_ptr<v3d::editor::tool::Transform> transformTool = tool(scene);
    transformTool->commands(history);
    transformTool->mode(v3d::editor::tool::Transform::Mode::Translate);
    transformTool->alone(true);
    const glm::vec2 handle = centre + glm::vec2(45.0F, 0.0F);
    transformTool->motion(handle);
    transformTool->button(1, true, handle);
    transformTool->motion(handle + glm::vec2(100.0F, 0.0F));
    transformTool->button(1, false, handle + glm::vec2(100.0F, 0.0F));
    BOOST_REQUIRE_EQUAL(history->undoDepth(), 1U);
    BOOST_CHECK_SMALL(glm::distance(own(), before + glm::vec3(0.5F, 0.0F, 0.0F)), 0.01F);
    BOOST_CHECK_SMALL(glm::distance(limb.at(*limb.elbow), glm::vec3(0.0F)), 1e-5F);
    history->undo();
    BOOST_CHECK(v3d::editor::command::same(limb.elbow->rest(), rest));
}

};  // namespace
