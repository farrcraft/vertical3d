/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/brep/Primitives.h>
#include <api/type/camera/Camera.h>
#include <api/type/camera/Profile.h>
#include <vertical3d/src/command/figure/Change.h>
#include <vertical3d/src/command/figure/Meshes.h>
#include <vertical3d/src/command/figure/Slots.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/selection/SelectMask.h>
#include <vertical3d/src/tool/Picker.h>
#include <vertical3d/src/tool/Select.h>
#include <vertical3d/src/view/Glyphs.h>
#include <vertical3d/src/view/Shading.h>
#include <vertical3d/src/view/ViewPort.h>
#include <vertical3d/tests/support/CutOut.h>

#include <string>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace {

namespace flat = v3d::editor::scene::item::flat;
using v3d::editor::selection::SelectMask;
using v3d::editor::test::CutOut;
using v3d::editor::test::half;
using v3d::editor::test::plain;
using v3d::editor::tool::Picker;
using v3d::editor::view::Shading;
using v3d::editor::view::ViewPort;

/**
 * A body with an arm before it, whose image is clear above the line from its upper left corner to
 * its lower right. The front view of it is four units across, and draws no joint until a case
 * turns them on.
 **/
struct Scene : CutOut {
    Scene() :
        CutOut("pick"),
        arm(joint("arm", root)) {
        image("body.png", plain(glm::u8vec4(255U)));
        image("arm.png", half(glm::u8vec4(255U)));
        arm->pose({ .own = { .translation = glm::vec2(0.5F, 0.0F) } });
        slot("body", *root, "body.png", { .size = glm::vec2(1.6F) });
        slot("arm", *arm, "arm.png", { .size = glm::vec2(1.0F) });
        picker.figures(figures);

        v3d::type::camera::Profile profile("front");
        profile.orthographic(true);
        profile.orthoZoom(2.0F);
        profile.eye(glm::vec3(0.0F, 0.0F, 5.0F));
        profile.lookat(glm::vec3(0.0F));
        profile.clipping(glm::vec2(0.1F, 100.0F));
        view = boost::make_shared<ViewPort>("front", profile);
        view->resize(glm::vec4(0.0F, 0.0F, 400.0F, 400.0F));
        view->show(ViewPort::SHOW_JOINT, false);
    }

    glm::vec2 screen(const glm::vec3& point) const {
        view->camera()->createProjection();
        view->camera()->createView();
        int viewport[4] = { 0, 0, 400, 400 };
        return glm::vec2(view->camera()->project(point, viewport));
    }

    Picker::Hit pick(float across, float up, SelectMask mask = SelectMask::Object) {
        return picker.pick(scene, *view, screen(glm::vec3(across, up, 0.0F)), mask);
    }

    /**
     * The id of the item a click hits, or 0.
     **/
    unsigned int picked(float across, float up) {
        const Picker::Hit hit = pick(across, up);
        return hit.valid ? hit.item : 0;
    }

    boost::shared_ptr<flat::Joint> arm;
    boost::shared_ptr<ViewPort> view;
    Picker picker;
};

BOOST_AUTO_TEST_SUITE(figure_pick_test)

/**
 * A click finds the joint of the part in front, and names its slot. Where that part's image is
 * clear it goes on to the part behind, and then past the figure.
 **/
BOOST_FIXTURE_TEST_CASE(a_click_passes_through_a_clear_corner, Scene) {
    const Picker::Hit hit = pick(0.3F, -0.3F);
    BOOST_REQUIRE(hit.valid);
    BOOST_CHECK_EQUAL(hit.item, arm->id());
    BOOST_CHECK_EQUAL(hit.slot, figure->setup().slots[1].id);
    BOOST_CHECK_EQUAL(picked(0.6F, 0.3F), root->id());
    BOOST_CHECK_EQUAL(pick(0.6F, 0.3F).slot, figure->setup().slots[0].id);
    BOOST_CHECK_EQUAL(picked(0.95F, 0.4F), 0U);
    BOOST_CHECK_EQUAL(picked(-1.2F, 0.0F), 0U);
}

/**
 * The select tool selects the joint a part is on. Turned, the joint takes its part with it, and the
 * next click finds the part where it went.
 **/
BOOST_FIXTURE_TEST_CASE(the_joint_that_is_picked_can_be_turned, Scene) {
    v3d::editor::tool::Select select(boost::shared_ptr<v3d::editor::scene::Scene>(boost::shared_ptr<void>(), &scene), nullptr);
    select.figures(figures);
    select.view(view);
    select.button(1, true, screen(glm::vec3(0.8F, -0.4F, 0.0F)));
    BOOST_REQUIRE_EQUAL(scene.selection().size(), 1U);
    BOOST_CHECK(scene.selection().front() == arm);

    BOOST_CHECK_EQUAL(picked(0.9F, 0.4F), 0U);
    arm->pose({ .own = { .translation = glm::vec2(0.5F, 0.0F), .rotation = 90.0F } });
    BOOST_CHECK_EQUAL(picked(0.9F, 0.4F), arm->id());
    BOOST_CHECK_EQUAL(picked(0.1F, 0.4F), root->id());
}

/**
 * A figure's mesh is hit where its triangles and its image cover the point, and where they go when
 * a joint bends it. A linked mesh is hit as its source is.
 **/
BOOST_FIXTURE_TEST_CASE(a_bent_mesh_is_hit_where_it_went, Scene) {
    namespace command = v3d::editor::command::figure;
    // the case's scene, which outlives the commands
    const boost::shared_ptr<v3d::editor::scene::Scene> held(boost::shared_ptr<void>(), &scene);
    const auto done = [](const command::Change::Made& made) {
        BOOST_REQUIRE_MESSAGE(made.has_value(), (made ? std::string() : made.error().reason));
        (*made)->redo();
    };
    const command::Change::Subject subject{ .scene = held, .figure = figure, .slot = "arm", .region = "arm" };
    done(command::makeMesh(subject, {}));
    BOOST_CHECK_EQUAL(picked(0.3F, -0.3F), arm->id());
    BOOST_CHECK_EQUAL(pick(0.3F, -0.3F).slot, figure->setup().slots[1].id);
    BOOST_CHECK_EQUAL(picked(0.95F, 0.4F), 0U);

    done(command::bindMesh(subject, { root, arm }));
    done(command::weighMesh(subject, { .points = { 0, 1, 2, 3 }, .joint = root, .weight = 1.0F }));
    done(command::weighMesh(subject, { .points = { 1 }, .joint = arm, .weight = 1.0F }));
    done(command::linkMesh(subject, {}, { .slot = "arm", .name = "glove" }));
    // the lower right corner goes with the arm, and the other three stay
    arm->pose({ .own = { .translation = glm::vec2(1.0F, -0.5F) } });
    for (const char* const shown : { "arm", "glove" }) {
        BOOST_TEST_CONTEXT(shown) {
            done(command::showInSlot(subject, shown));
            BOOST_CHECK_EQUAL(picked(1.35F, -0.9F), arm->id());
            BOOST_CHECK_EQUAL(picked(1.4F, -0.4F), 0U);
        }
    }
}

/**
 * A mesh before the figure is hit first and one behind it is not. A mesh whose surface is in the
 * figure's plane is covered by it.
 **/
BOOST_FIXTURE_TEST_CASE(the_nearer_of_a_mesh_and_a_part_is_hit, Scene) {
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> cube = boost::make_shared<v3d::editor::scene::item::Mesh>(v3d::brep::cube());
    scene.add(cube);
    cube->translation(glm::vec3(0.0F, 0.0F, 1.0F));
    BOOST_CHECK_EQUAL(picked(-0.4F, 0.2F), cube->id());
    BOOST_CHECK_EQUAL(pick(-0.4F, 0.2F).slot, 0);
    BOOST_CHECK_EQUAL(picked(-0.7F, 0.2F), root->id());
    for (const float depth : { -0.5F, -2.0F }) {
        cube->translation(glm::vec3(0.0F, 0.0F, depth));
        BOOST_CHECK_EQUAL(picked(-0.4F, 0.2F), root->id());
    }
}

/**
 * What a view does not draw of a figure cannot be clicked in it: a figure or a joint that is
 * hidden, or any part where the view shows no figures or a render's picture.
 **/
BOOST_FIXTURE_TEST_CASE(only_what_is_drawn_is_hit, Scene) {
    view->show(ViewPort::SHOW_FIGURE, false);
    BOOST_CHECK_EQUAL(picked(0.3F, -0.3F), 0U);
    view->show(ViewPort::SHOW_FIGURE, true);
    view->display().shading = Shading::Rendered;
    BOOST_CHECK_EQUAL(picked(0.3F, -0.3F), 0U);
    view->display().shading = Shading::Flat;
    arm->shown({ .views = false });
    BOOST_CHECK_EQUAL(picked(0.3F, -0.3F), root->id());
    figure->shown({ .views = false });
    BOOST_CHECK_EQUAL(picked(0.3F, -0.3F), 0U);
    figure->shown({});
    // a mask that takes parts of meshes takes no part of a figure
    BOOST_CHECK(!pick(-0.3F, 0.2F, SelectMask::Face).valid);
}

/**
 * The figure's own glyph is over its parts and selects the figure, as the joints' bones select
 * them.
 **/
BOOST_FIXTURE_TEST_CASE(the_glyph_and_the_bones_are_over_the_parts, Scene) {
    BOOST_CHECK_EQUAL(picked(-v3d::editor::view::GROUP_REACH, 0.1F), figure->id());
    root->pose({ .own = { .translation = glm::vec2(-0.5F, 0.5F) } });
    view->show(ViewPort::SHOW_JOINT, true);
    for (const bool front : { true, false }) {
        view->show(ViewPort::JOINT_IN_FRONT, front);
        // the bone from the body to the arm crosses the arm's part
        BOOST_CHECK_EQUAL(picked(-0.25F, 0.5F), root->id());
        BOOST_CHECK_EQUAL(pick(-0.25F, 0.5F).slot, 0);
        // away from the bones, the part
        BOOST_CHECK_EQUAL(picked(-0.4F, 0.1F), arm->id());
    }
}

/**
 * Of two figures, the one nearer the eye is hit.
 **/
BOOST_FIXTURE_TEST_CASE(the_nearer_figure_is_hit, Scene) {
    const boost::shared_ptr<flat::Figure> first = figure;
    figure = boost::make_shared<flat::Figure>();
    scene.add(figure);
    const boost::shared_ptr<flat::Joint> other = joint("other", figure);
    slot("other", *other, "body.png", { .size = glm::vec2(1.6F) });
    figure->translation(glm::vec3(0.0F, 0.0F, 1.0F));
    BOOST_CHECK_EQUAL(picked(-0.4F, 0.2F), other->id());
    first->translation(glm::vec3(0.0F, 0.0F, 2.0F));
    BOOST_CHECK_EQUAL(picked(-0.4F, 0.2F), root->id());
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
