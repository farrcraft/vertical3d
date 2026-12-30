/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/brep/Primitives.h>
#include <api/type/camera/Camera.h>
#include <api/type/camera/Profile.h>
#include <vertical3d/src/command/Stack.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Joint.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/tool/JointDraw.h>
#include <vertical3d/src/view/ViewPort.h>
#include <vertical3d/tests/support/Limb.h>

#include <cstddef>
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

using v3d::editor::scene::item::Joint;
using v3d::editor::tool::JointDraw;
using v3d::editor::view::ViewPort;

/** How far a joint may be from where it was drawn. **/
constexpr float STILL = 2e-3F;

/**
 * The tool that draws joints, on, over an empty scene. The front view has an orthographic camera,
 * and its construction plane is that of x and y. The one from above has a perspective camera, and
 * its plane is the ground.
 **/
struct Bench {
    Bench() :
        scene(boost::make_shared<v3d::editor::scene::Scene>()),
        history(boost::make_shared<v3d::editor::command::Stack>()),
        draw({ .scene = scene, .commands = history, .refuse = [this](const std::string& reason) { refused.push_back(reason); } }),
        front(view(true, glm::vec3(0.0F, 0.0F, 10.0F))),
        above(view(false, glm::vec3(0.0F, 6.0F, 8.0F))) {
        draw.view(front);
        draw.on(true);
    }

    Bench(const Bench&) = delete;
    Bench& operator=(const Bench&) = delete;

    static boost::shared_ptr<ViewPort> view(bool orthographic, const glm::vec3& eye) {
        v3d::type::camera::Profile profile("view");
        profile.orthographic(orthographic);
        profile.fov(60.0F);
        profile.orthoZoom(8.0F);
        profile.eye(eye);
        profile.lookat(glm::vec3(0.0F));
        const boost::shared_ptr<ViewPort> made = boost::make_shared<ViewPort>("view", profile);
        made->resize(glm::vec4(0.0F, 0.0F, 400.0F, 400.0F));
        return made;
    }

    static glm::vec2 screen(const boost::shared_ptr<ViewPort>& view, const glm::vec3& place) {
        const boost::shared_ptr<v3d::type::camera::Camera> camera = view->camera();
        camera->createProjection();
        camera->createView();
        const int viewport[4] = { 0, 0, 400, 400 };
        return { camera->project(place, viewport) };
    }

    void click(const glm::vec3& place) {
        const boost::shared_ptr<ViewPort>& view = seen ? seen : front;
        draw.view(view);
        draw.button(1, true, screen(view, place));
        draw.update();
        draw.button(1, false, screen(view, place));
    }

    glm::vec3 at(const v3d::editor::scene::item::Item& item) const {
        return { scene->evaluate().placed(item.id()).world[3] };
    }

    boost::shared_ptr<Joint> last() const {
        return scene->selection().size() == 1 ? v3d::editor::scene::item::as<Joint>(scene->selection().front()) : nullptr;
    }

    boost::shared_ptr<v3d::editor::scene::Scene> scene;
    boost::shared_ptr<v3d::editor::command::Stack> history;
    std::vector<std::string> refused;
    JointDraw draw;
    boost::shared_ptr<ViewPort> front;
    boost::shared_ptr<ViewPort> above;
    boost::shared_ptr<ViewPort> seen;   /**< the view the clicks are in, or null for the front one **/
};

BOOST_AUTO_TEST_SUITE(joint_draw_test)

/**
 * Each click puts a joint on the construction plane beneath the last, whose bone then runs to it. A
 * press makes nothing, a drag moves what the release makes, and each click is one undo.
 **/
BOOST_FIXTURE_TEST_CASE(clicks_make_a_chain, Bench) {
    const std::vector<glm::vec3> places{ glm::vec3(-2.0F, 1.0F, 0.0F), glm::vec3(0.0F, 0.0F, 0.0F), glm::vec3(1.0F, 2.0F, 0.0F) };
    std::vector<boost::shared_ptr<Joint>> joints;
    for (const glm::vec3& place : places) {
        click(place);
        BOOST_REQUIRE(last());
        joints.push_back(last());
    }
    BOOST_CHECK_EQUAL(history->undoDepth(), 3U);
    for (std::size_t each = 0; each < joints.size(); each++) {
        BOOST_CHECK_SMALL(glm::distance(at(*joints[each]), places[each]), STILL);
        BOOST_CHECK(scene->parent(joints[each]->id()) == (each == 0 ? nullptr : joints[each - 1]));
        if (each + 1 < joints.size()) {
            const glm::vec3 tip(scene->evaluate().placed(joints[each]->id()).world * glm::vec4(joints[each]->tip(), 1.0F));
            BOOST_CHECK_SMALL(glm::distance(tip, places[each + 1]), STILL);
        }
    }
    BOOST_CHECK_EQUAL(joints.back()->length(), 0.0F);

    draw.button(1, true, screen(front, glm::vec3(3.0F, 0.0F, 0.0F)));
    BOOST_CHECK(draw.dragging());
    BOOST_CHECK_EQUAL(scene->count(), 3U);
    draw.motion(screen(front, glm::vec3(3.0F, 3.0F, 0.0F)));
    draw.update();
    BOOST_REQUIRE_EQUAL(draw.preview().size(), 2U);
    BOOST_CHECK_SMALL(glm::distance(draw.preview().front().ends.front(), glm::vec3(3.0F, 3.0F, 0.0F)), STILL);
    draw.button(1, false, screen(front, glm::vec3(3.0F, 3.0F, 0.0F)));
    BOOST_CHECK_SMALL(glm::distance(at(*last()), glm::vec3(3.0F, 3.0F, 0.0F)), STILL);
    BOOST_CHECK_EQUAL(history->undoDepth(), 4U);
    BOOST_CHECK_EQUAL(history->undo()->name(), "draw joint");
    BOOST_CHECK_EQUAL(scene->count(), 3U);
    BOOST_CHECK(refused.empty());
}

/**
 * Over a mesh a joint goes in its middle, half way through what the cursor's ray meets first, where
 * the mesh is shown. A perspective view puts one beside every mesh on the ground, and one above the
 * horizon nowhere.
 **/
BOOST_FIXTURE_TEST_CASE(a_joint_goes_in_the_middle_of_a_mesh, Bench) {
    const auto cube = [this](const glm::vec3& place) {
        const boost::shared_ptr<v3d::editor::scene::item::Mesh> made = boost::make_shared<v3d::editor::scene::item::Mesh>(v3d::brep::cube());
        made->translation(place);
        scene->add(made);
    };
    cube(glm::vec3(1.0F, 1.0F, 3.0F));
    cube(glm::vec3(1.0F, 1.0F, -4.0F));
    click(glm::vec3(1.1F, 0.9F, 0.0F));
    BOOST_CHECK_SMALL(glm::distance(at(*last()), glm::vec3(1.1F, 0.9F, 3.0F)), STILL);
    click(glm::vec3(-2.0F, 0.9F, 0.0F));
    BOOST_CHECK_SMALL(glm::distance(at(*last()), glm::vec3(-2.0F, 0.9F, 0.0F)), STILL);

    seen = above;
    click(glm::vec3(-3.0F, 0.0F, 1.0F));
    // a point far from a perspective camera is known less closely
    BOOST_CHECK_SMALL(glm::distance(at(*last()), glm::vec3(-3.0F, 0.0F, 1.0F)), 0.02F);
    const std::size_t count = scene->count();
    seen = view(false, glm::vec3(0.0F, -0.5F, 8.0F));
    seen->camera()->profile().lookat(glm::vec3(0.0F, -4.0F, 0.0F));
    click(glm::vec3(0.0F, -4.0F, 0.0F));
    BOOST_CHECK_EQUAL(scene->count(), count);
    BOOST_REQUIRE_EQUAL(refused.size(), 1U);
    BOOST_CHECK_EQUAL(refused.front(), "draw joint: the cursor is over no mesh, and not over the construction plane");
}

/**
 * A press on a joint selects it, and the chain goes on from there without moving what was beneath
 * it. A bound mesh does not move as the joint at the end of its chain is turned to the next.
 **/
BOOST_FIXTURE_TEST_CASE(a_chain_goes_on_from_a_joint_that_is_pressed, Bench) {
    const v3d::editor::test::Limb limb(scene);
    limb.sleeve->shown({ .views = false });
    const std::vector<glm::vec3> shown = limb.points();
    click(limb.at(*limb.wrist));
    BOOST_CHECK(last() == limb.wrist);
    BOOST_CHECK_EQUAL(history->undoDepth(), 0U);
    click(glm::vec3(0.0F, 3.5F, 0.0F));
    BOOST_REQUIRE(last());
    BOOST_CHECK(scene->parent(last()->id()) == limb.wrist);
    BOOST_CHECK_SMALL(v3d::editor::test::apart(limb.points(), shown), 2e-5F);

    const glm::vec3 wrist = limb.at(*limb.wrist);
    click(limb.at(*limb.elbow));
    click(glm::vec3(-3.0F, -3.0F, 0.0F));
    BOOST_CHECK(scene->parent(last()->id()) == limb.elbow);
    BOOST_CHECK_SMALL(glm::distance(limb.at(*limb.wrist), wrist), 1e-5F);
}

/**
 * Escape goes back a step at a time: it drops the joint that is held, ends the chain, and turns the
 * tool off. While the tool is off it takes no press.
 **/
BOOST_FIXTURE_TEST_CASE(escape_goes_back_a_step, Bench) {
    click(glm::vec3(0.0F));
    draw.button(1, true, screen(front, glm::vec3(1.0F, 0.0F, 0.0F)));
    BOOST_CHECK(draw.cancel());
    BOOST_CHECK(!draw.dragging() && last());
    draw.button(1, false, screen(front, glm::vec3(1.0F, 0.0F, 0.0F)));
    BOOST_CHECK_EQUAL(scene->count(), 1U);
    BOOST_CHECK(draw.cancel());
    BOOST_CHECK(draw.on() && !draw.above());
    click(glm::vec3(2.0F, 0.0F, 0.0F));
    BOOST_CHECK(!scene->parent(last()->id()));
    BOOST_CHECK(draw.cancel() && draw.cancel());
    BOOST_CHECK(!draw.on());
    BOOST_CHECK(!draw.cancel());
    BOOST_CHECK(!draw.takes(glm::vec2(200.0F)));
    draw.update();
    BOOST_CHECK(draw.preview().empty());
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
