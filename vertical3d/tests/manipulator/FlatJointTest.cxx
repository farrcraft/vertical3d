/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/brep/Primitives.h>
#include <api/render/realtime/canvas/Line.h>
#include <api/type/camera/Camera.h>
#include <api/type/camera/Profile.h>
#include <vertical3d/src/manipulator/Manipulator.h>
#include <vertical3d/src/manipulator/Motion.h>
#include <vertical3d/src/manipulator/Rotate.h>
#include <vertical3d/src/manipulator/Scale.h>
#include <vertical3d/src/manipulator/Screen.h>
#include <vertical3d/src/manipulator/Target.h>
#include <vertical3d/src/manipulator/Translate.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/item/flat/Inherit.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/Placement.h>
#include <vertical3d/src/scene/item/flat/Pose.h>
#include <vertical3d/src/scene/item/Group.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Properties.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/selection/SelectMask.h>
#include <vertical3d/src/view/ViewPort.h>

#include <algorithm>
#include <cmath>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/mat4x4.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace {

namespace flat = v3d::editor::scene::item::flat;
using v3d::editor::manipulator::Manipulator;
using v3d::editor::manipulator::Motion;
using v3d::editor::manipulator::Screen;
using v3d::editor::manipulator::Target;
using v3d::editor::selection::SelectMask;
using v3d::render::realtime::canvas::Line;

constexpr glm::quat NO_TURN(1.0F, 0.0F, 0.0F, 0.0F);

/**
 * A figure of two joints beneath a group. The lower joint is selected, and each of the two is
 * turned and sheared by its rest and its own numbers.
 **/
struct Figure {
    explicit Figure(flat::Inherit inherit = flat::Inherit::Normal, const glm::vec2& mirror = glm::vec2(1.0F)) :
        group(boost::make_shared<v3d::editor::scene::item::Group>()),
        upper(boost::make_shared<flat::Joint>()),
        lower(boost::make_shared<flat::Joint>()) {
        upper->pose({ .own = { .rotation = 25.0F }, .rest = { .translation = glm::vec2(0.1F, 0.0F), .rotation = 15.0F, .scale = glm::vec2(1.0F, 2.0F) * mirror,
            .shear = glm::vec2(0.0F, 10.0F) } });
        lower->pose({ .own = { .translation = glm::vec2(0.1F, 0.05F), .rotation = 400.0F, .scale = glm::vec2(1.0F, -1.5F), .shear = glm::vec2(8.0F, 3.0F) },
            .rest = { .translation = glm::vec2(0.2F, 0.0F), .rotation = -30.0F, .scale = glm::vec2(-1.0F, 2.0F) }, .inherit = inherit });
        scene.add(group);
        scene.add(upper);
        scene.add(lower);
        BOOST_REQUIRE(scene.parent(upper->id(), group->id()));
        BOOST_REQUIRE(scene.parent(lower->id(), upper->id()));
        lower->selected(true);
    }

    /**
     * Turn the figure away from a front view.
     **/
    void away(const glm::vec3& scale = glm::vec3(1.0F)) const {
        group->placement({ .position = glm::vec3(0.1F, -0.05F, 0.2F),
            .rotation = v3d::editor::scene::fromEuler(glm::vec3(35.0F, 50.0F, 0.0F), v3d::editor::scene::item::Item::Order::XYZ), .scale = scale });
    }

    glm::mat4 world() const {
        return scene.evaluate().placed(lower->id()).world;
    }

    glm::vec3 place() const {
        return glm::vec3(world()[3]);
    }

    /**
     * The direction of the lower joint's x axis, which its bone runs along.
     **/
    glm::vec3 along() const {
        return glm::normalize(glm::vec3(world()[0]));
    }

    /**
     * The direction the figure's plane faces.
     **/
    glm::vec3 normal() const {
        const glm::mat4 space = group->matrix();
        return glm::normalize(glm::cross(glm::vec3(space[0]), glm::vec3(space[1])));
    }

    /**
     * How far the lower joint is off its figure's plane, in place and in the turn of its axes.
     **/
    float off() const {
        const glm::mat4 inFigure = glm::inverse(group->matrix()) * world();
        return std::max({ std::abs(inFigure[0].z), std::abs(inFigure[1].z), std::abs(inFigure[3].z) });
    }

    Target target() const {
        return Target::selected(scene, SelectMask::Object);
    }

    v3d::editor::scene::Scene scene;
    boost::shared_ptr<v3d::editor::scene::item::Group> group;
    boost::shared_ptr<flat::Joint> upper;
    boost::shared_ptr<flat::Joint> lower;
};

/**
 * A view of 400 pixels a side, looking at the middle of the scene.
 **/
Screen seen(const glm::vec3& eye, bool orthographic) {
    v3d::type::camera::Profile profile("view");
    profile.orthographic(orthographic);
    profile.eye(eye);
    profile.lookat(glm::vec3(0.0F));
    v3d::editor::view::ViewPort view("view", profile);
    view.resize(glm::vec4(0.0F, 0.0F, 400.0F, 400.0F));
    view.camera()->createProjection();
    view.camera()->createView();
    return Screen{ .camera = view.camera(), .region = view.region() };
}

Screen front() {
    return seen(glm::vec3(0.0F, 0.0F, 1.0F), true);
}

Screen perspective() {
    return seen(glm::vec3(1.0F, 1.5F, 4.0F), false);
}

glm::vec2 onScreen(const Screen& screen, const glm::vec3& point) {
    const int viewport[4] = { 0, 0, 400, 400 };
    return glm::vec2(screen.camera->project(point, viewport));
}

/**
 * How far into the view a point is, which rises away from the viewer.
 **/
float depth(const Screen& screen, const glm::vec3& point) {
    const int viewport[4] = { 0, 0, 400, 400 };
    return screen.camera->project(point, viewport).z;
}

float angleBetween(const glm::vec3& first, const glm::vec3& second, const glm::vec3& about) {
    return std::atan2(glm::dot(glm::cross(first, second), about), glm::dot(first, second));
}

BOOST_AUTO_TEST_SUITE(flat_joint_target_test)

/**
 * A turn turns the joint's bone in the world by the part of it about the plane's normal, whatever
 * the joint inherits and however its parent and its figure are sheared, mirrored and scaled. It
 * changes the joint's angle and nothing else.
 **/
BOOST_AUTO_TEST_CASE(a_turn_changes_the_angle_alone) {
    for (const flat::Inherit inherit : flat::INHERITS) {
        for (const glm::vec2 mirror : { glm::vec2(1.0F), glm::vec2(-1.0F, 1.0F) }) {
            for (const glm::vec3 scale : { glm::vec3(1.0F), glm::vec3(-2.0F, 2.0F, 2.0F) }) {
                BOOST_TEST_CONTEXT(flat::name(inherit) << " " << mirror.x << " " << scale.x) {
                    const Figure figure(inherit, mirror);
                    figure.away(scale);
                    const flat::Pose before = figure.lower->pose();
                    const glm::vec3 along = figure.along();
                    const glm::vec3 place = figure.place();
                    Target target = figure.target();
                    BOOST_REQUIRE(target.flat());
                    BOOST_CHECK_SMALL(glm::distance(target.pivot(), place), 1e-4F);

                    // several small turns, as a drag gives
                    const glm::quat turn = glm::angleAxis(0.25F, figure.normal());
                    for (int step = 0; step < 4; step++) {
                        target.move({ .turn = turn }, target.pivot(), target.plane());
                    }
                    BOOST_CHECK_SMALL(angleBetween(along, figure.along(), figure.normal()) - 1.0F, 1e-3F);
                    BOOST_CHECK_SMALL(glm::distance(figure.place(), place), 1e-4F);
                    BOOST_CHECK_SMALL(figure.off(), 1e-4F);
                    flat::Pose after = figure.lower->pose();
                    BOOST_CHECK_LT(std::abs(after.own.rotation - before.own.rotation), 180.0F);
                    after.own.rotation = before.own.rotation;
                    BOOST_CHECK(after == before);
                }
            }
        }
    }
}

/**
 * A turn about an axis in the plane cannot be held by the joint, and changes nothing.
 **/
BOOST_AUTO_TEST_CASE(a_turn_out_of_the_plane_is_left) {
    const Figure figure;
    figure.away();
    const flat::Pose before = figure.lower->pose();
    Target target = figure.target();
    target.move({ .turn = glm::angleAxis(1.0F, target.plane() * glm::vec3(1.0F, 0.0F, 0.0F)) }, target.pivot(), target.plane());
    BOOST_CHECK_SMALL(figure.lower->pose().own.rotation - before.own.rotation, 1e-3F);
    BOOST_CHECK(figure.lower->pose().own.translation == before.own.translation);
}

/**
 * An offset moves the joint by the part of it in the plane, and changes its translation alone. One
 * along an axis of its parent changes one number.
 **/
BOOST_AUTO_TEST_CASE(an_offset_moves_the_joint_in_its_plane) {
    for (const flat::Inherit inherit : flat::INHERITS) {
        BOOST_TEST_CONTEXT(flat::name(inherit)) {
            const Figure figure(inherit);
            figure.away(glm::vec3(1.0F, 3.0F, 0.5F));
            flat::Pose before = figure.lower->pose();
            const glm::vec3 place = figure.place();
            const glm::vec3 offset(0.3F, 0.1F, -0.2F);
            Target target = figure.target();
            target.move({ .offset = offset }, target.pivot(), target.plane());
            const glm::vec3 inside = offset - (figure.normal() * glm::dot(offset, figure.normal()));
            BOOST_CHECK_SMALL(glm::distance(figure.place(), place + inside), 1e-4F);
            BOOST_CHECK_SMALL(glm::distance(target.pivot(), place + inside), 1e-4F);
            BOOST_CHECK_SMALL(figure.off(), 1e-4F);
            before.own.translation = figure.lower->pose().own.translation;
            BOOST_CHECK(figure.lower->pose() == before);

            const glm::vec3 across(figure.scene.evaluate().placed(figure.upper->id()).world[0]);
            const float held = before.own.translation.y;
            for (int step = 0; step < 50; step++) {
                target.move({ .offset = across * 0.01F }, target.pivot(), target.plane());
            }
            BOOST_CHECK_CLOSE(figure.lower->pose().own.translation.x, before.own.translation.x + 0.5F, 0.01F);
            BOOST_CHECK_EQUAL(figure.lower->pose().own.translation.y, held);
        }
    }
}

/**
 * A stretch multiplies the joint's own scale. A scale that mirrors goes on mirroring, however far
 * the drag goes.
 **/
BOOST_AUTO_TEST_CASE(a_stretch_keeps_the_side_a_scale_is_on) {
    const Figure figure;
    flat::Pose before = figure.lower->pose();
    Target target = figure.target();
    target.move({ .stretch = glm::vec3(1.0F, 2.0F, 5.0F) }, target.pivot(), target.axes());
    BOOST_CHECK(figure.lower->pose().own.scale == glm::vec2(1.0F, -3.0F));
    target.move({ .stretch = glm::vec3(1.0F, -4.0F, 1.0F) }, target.pivot(), target.axes());
    BOOST_CHECK(figure.lower->pose().own.scale == glm::vec2(1.0F, -Target::minimum));
    before.own.scale = figure.lower->pose().own.scale;
    BOOST_CHECK(figure.lower->pose() == before);
}

/**
 * The handles of 2D joints lie in the figure's plane, and those that would leave it are neither
 * drawn nor grabbed.
 **/
BOOST_AUTO_TEST_CASE(the_handles_stay_in_the_plane) {
    const Figure figure;
    figure.away();
    const Screen screen = perspective();
    const Target target = figure.target();
    const glm::vec3 normal = figure.normal();
    const v3d::editor::manipulator::Translate translate;
    const v3d::editor::manipulator::Rotate rotate;
    const v3d::editor::manipulator::Scale scale;

    const Manipulator::Placement seat = translate.placement(target, screen);
    BOOST_REQUIRE(seat.valid);
    BOOST_CHECK(seat.flat);
    BOOST_CHECK_SMALL(glm::distance(seat.orientation * glm::vec3(0.0F, 0.0F, 1.0F), normal), 1e-4F);
    BOOST_CHECK_SMALL(glm::distance(seat.orientation * glm::vec3(1.0F, 0.0F, 0.0F), glm::normalize(glm::vec3(figure.group->matrix()[0]))), 1e-4F);
    const Manipulator::Placement own = scale.placement(target, screen);
    BOOST_CHECK_SMALL(glm::distance(own.orientation * glm::vec3(1.0F, 0.0F, 0.0F), figure.along()), 1e-4F);
    BOOST_CHECK_GT(glm::dot(own.orientation * glm::vec3(0.0F, 1.0F, 0.0F), glm::vec3(figure.world()[1])), 0.0F);

    const auto grabbed = [&](const Manipulator& manipulator, const glm::vec3& direction, Manipulator::Axis* axis) {
        return manipulator.grab(target, screen, onScreen(screen, seat.origin + (direction * seat.size)), axis);
    };
    Manipulator::Axis axis = Manipulator::Axis::None;
    BOOST_CHECK(!grabbed(translate, normal, &axis));
    BOOST_CHECK(!grabbed(scale, normal, &axis));
    BOOST_CHECK(grabbed(translate, seat.orientation * glm::vec3(0.0F, 1.0F, 0.0F), &axis));
    BOOST_CHECK(axis == Manipulator::Axis::Y);
    // the ring in the plane is there, and the tumble at the centre is not
    BOOST_CHECK(grabbed(rotate, seat.orientation * glm::vec3(0.0F, 1.0F, 0.0F), &axis));
    BOOST_CHECK(axis == Manipulator::Axis::Z);
    BOOST_CHECK(!grabbed(rotate, glm::vec3(0.0F), &axis));

    // the ring alone is drawn, and every point of it is in the plane
    Line canvas;
    rotate.draw(target, screen, &canvas);
    BOOST_REQUIRE(!canvas.vertices().empty());
    BOOST_CHECK(std::ranges::all_of(canvas.vertices(), [&](const Line::Vertex& vertex) {
        return std::abs(glm::dot(vertex.position - seat.origin, normal)) < 1e-4F && std::abs(glm::distance(vertex.position, seat.origin) - seat.size) < 1e-3F;
    }));
    // no arrow runs out of the plane further than its own head is wide
    Line arrows;
    translate.draw(target, screen, &arrows);
    scale.draw(target, screen, &arrows);
    BOOST_CHECK(std::ranges::all_of(arrows.vertices(), [&](const Line::Vertex& vertex) {
        return std::abs(glm::dot(vertex.position - seat.origin, normal)) < seat.size * 0.2F;
    }));

    // a drag along a handle the target does not have does nothing
    v3d::editor::manipulator::Translate held;
    held.axis(Manipulator::Axis::Z);
    const flat::Pose before = figure.lower->pose();
    Target moved = figure.target();
    held.apply(&moved, screen, glm::vec2(200.0F), glm::vec2(260.0F, 150.0F));
    BOOST_CHECK(figure.lower->pose() == before);
}

/**
 * A drag of the ring turns the joint by the angle the cursor sweeps, the way the cursor goes, in a
 * front view, a perspective view, and with the figure turned away from both. A figure seen from
 * behind turns the other way in its own plane.
 **/
BOOST_AUTO_TEST_CASE(a_drag_of_the_ring_turns_the_joint_in_each_view) {
    const Screen behind = seen(glm::vec3(0.0F, 0.0F, -1.0F), true);
    for (const Screen& screen : { front(), perspective(), behind }) {
        for (const bool turned : { false, true }) {
            for (const flat::Inherit inherit : { flat::Inherit::Normal, flat::Inherit::NoRotationOrReflection }) {
                const Figure figure(inherit);
                if (turned) {
                    figure.away();
                }
                const glm::vec3 along = figure.along();
                const glm::vec3 place = figure.place();
                const float angle = figure.lower->pose().own.rotation;
                v3d::editor::manipulator::Rotate rotate;
                rotate.axis(Manipulator::Axis::Z);
                Target target = figure.target();
                const glm::vec2 pivot = onScreen(screen, place);
                // a sixth of a turn counter-clockwise as seen, whose y runs down
                rotate.apply(&target, screen, pivot + glm::vec2(80.0F, 0.0F), pivot + glm::vec2(40.0F, -69.282F));
                const bool viewer = depth(screen, place + (figure.normal() * 0.01F)) < depth(screen, place);
                BOOST_TEST_CONTEXT(flat::name(inherit) << " " << turned << " " << viewer) {
                    const float expected = viewer ? glm::radians(60.0F) : -glm::radians(60.0F);
                    BOOST_CHECK_SMALL(angleBetween(along, figure.along(), figure.normal()) - expected, 1e-3F);
                    BOOST_CHECK_SMALL(glm::distance(figure.place(), place), 1e-4F);
                    BOOST_CHECK_SMALL(figure.off(), 1e-4F);
                    BOOST_CHECK_GT(std::abs(figure.lower->pose().own.rotation - angle), 1.0F);
                }
            }
        }
    }
}

/**
 * The centre handle moves the joint under the cursor on its figure's plane. With the plane edge on
 * it follows the cursor along the line the plane shows as.
 **/
BOOST_AUTO_TEST_CASE(the_centre_handle_follows_the_cursor_on_the_plane) {
    const v3d::editor::manipulator::Translate translate;
    const Figure figure;
    figure.away();
    const Screen screen = perspective();
    Target target = figure.target();
    const glm::vec2 from = onScreen(screen, figure.place());
    const glm::vec2 to = from + glm::vec2(37.0F, -21.0F);
    translate.apply(&target, screen, from, to);
    BOOST_CHECK_SMALL(glm::distance(onScreen(screen, figure.place()), to), 0.05F);
    BOOST_CHECK_SMALL(figure.off(), 1e-4F);

    const Figure edge;
    edge.group->rotation(glm::angleAxis(glm::half_pi<float>(), glm::vec3(0.0F, 1.0F, 0.0F)));
    const glm::vec3 place = edge.place();
    Target held = edge.target();
    translate.apply(&held, front(), glm::vec2(200.0F), glm::vec2(260.0F, 100.0F));
    BOOST_CHECK_SMALL(glm::distance(edge.place(), place + glm::vec3(0.0F, 0.5F, 0.0F)), 1e-3F);
}

/**
 * 2D joints move about one pivot, each in its own plane. With an item of another kind among them
 * every handle is there, and a 2D joint takes the part of a motion it can hold.
 **/
BOOST_AUTO_TEST_CASE(a_set_moves_each_joint_in_its_own_plane) {
    const Figure figure;
    const boost::shared_ptr<flat::Joint> other = boost::make_shared<flat::Joint>();
    other->pose({ .own = { .translation = glm::vec2(1.0F, 0.0F) } });
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> mesh = boost::make_shared<v3d::editor::scene::item::Mesh>(v3d::brep::cube());
    mesh->translation(glm::vec3(0.0F, 0.0F, 2.0F));
    figure.away();
    v3d::editor::scene::Scene scene;
    scene.add(other);
    scene.add(mesh);
    other->selected(true);
    mesh->selected(true);
    Target mixed = Target::selected(scene, SelectMask::Object);
    BOOST_CHECK_EQUAL(mixed.items().size(), 2U);
    BOOST_CHECK(!mixed.flat());
    BOOST_CHECK(mixed.plane() == NO_TURN);
    mixed.move({ .offset = glm::vec3(0.0F, 1.0F, 1.0F) }, mixed.pivot(), NO_TURN);
    BOOST_CHECK(mesh->translation() == glm::vec3(0.0F, 1.0F, 3.0F));
    BOOST_CHECK(other->pose().own.translation == glm::vec2(1.0F, 1.0F));

    const v3d::editor::scene::evaluation::Evaluation shown = figure.scene.evaluate();
    Target both = Target::objects({ figure.upper, figure.lower }, shown);
    BOOST_CHECK(both.flat());
    const glm::vec3 pivot = both.pivot();
    const glm::vec3 upper(shown.placed(figure.upper->id()).world[3]);
    const glm::quat turn = glm::angleAxis(0.5F, figure.normal());
    both.move({ .turn = turn }, pivot, both.plane());
    BOOST_CHECK_SMALL(glm::distance(glm::vec3(figure.scene.evaluate().placed(figure.upper->id()).world[3]), pivot + (turn * (upper - pivot))), 1e-4F);
    BOOST_CHECK_SMALL(figure.off(), 1e-4F);
}

/**
 * A joint whose parent or whose figure is scaled to nothing holds its numbers through a drag.
 **/
BOOST_AUTO_TEST_CASE(a_joint_with_no_plane_to_move_in_is_left) {
    const Motion motion{ .offset = glm::vec3(1.0F), .turn = glm::angleAxis(1.0F, glm::vec3(0.0F, 0.0F, 1.0F)) };
    const Figure figure;
    const flat::Pose before = figure.lower->pose();
    flat::Pose parent = figure.upper->pose();
    parent.own.scale = glm::vec2(0.0F);
    figure.upper->pose(parent);
    Target target = figure.target();
    target.move(motion, target.pivot(), target.plane());
    BOOST_CHECK(figure.lower->pose() == before);

    const Figure squashed;
    squashed.group->scale(glm::vec3(0.0F, 1.0F, 1.0F));
    Target nothing = squashed.target();
    BOOST_CHECK(nothing.plane() == NO_TURN);
    BOOST_CHECK(std::isfinite(nothing.pivot().x));
    nothing.move(motion, nothing.pivot(), nothing.plane());
    BOOST_CHECK(squashed.lower->pose() == before);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
