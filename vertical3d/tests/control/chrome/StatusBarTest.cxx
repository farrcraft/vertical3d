/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/Primitives.h>
#include <api/brep/weight/brush/Brush.h>
#include <api/log/Logger.h>
#include <api/ui/paint/Type.h>
#include <api/ui/tests/support/Typeset.h>
#include <vertical3d/src/command/figure/Meshes.h>
#include <vertical3d/src/command/Stack.h>
#include <vertical3d/src/control/chrome/Status.h>
#include <vertical3d/src/control/chrome/StatusBar.h>
#include <vertical3d/src/document/Counted.h>
#include <vertical3d/src/scene/item/Components.h>
#include <vertical3d/src/scene/item/Joint.h>
#include <vertical3d/src/scene/constraint/Constraint.h>
#include <vertical3d/src/scene/constraint/Kinds.h>
#include <vertical3d/src/scene/constraint/List.h>
#include <vertical3d/src/scene/item/Light.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/scene/Timeline.h>
#include <vertical3d/src/selection/SelectMask.h>
#include <vertical3d/src/tool/CameraControl.h>
#include <vertical3d/src/tool/JointDraw.h>
#include <vertical3d/src/tool/MeshEdit.h>
#include <vertical3d/src/tool/Select.h>
#include <vertical3d/src/tool/Transform.h>
#include <vertical3d/src/tool/WeightBrush.h>
#include <vertical3d/src/view/weight/Shown.h>
#include <vertical3d/tests/support/constraint/Hold.h>
#include <vertical3d/tests/support/CutOut.h>

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec2.hpp>

namespace {

using v3d::editor::control::chrome::Status;
using v3d::editor::control::chrome::StatusBar;

/**
 * A scene holding one cube, and the three tools over it.
 **/
struct Tools {
    Tools() :
        scene(boost::make_shared<v3d::editor::scene::Scene>()),
        cube(boost::make_shared<v3d::editor::scene::item::Mesh>(v3d::brep::cube())),
        select(scene, boost::make_shared<v3d::log::Logger>()),
        handles(scene, boost::make_shared<v3d::log::Logger>()) {
        scene->add(cube);
    }

    /**
     * @return what the left button does
     **/
    std::string left(bool perspective = true) const {
        const std::vector<Status::Button> buttons = StatusBar::buttons(camera, handles, select, perspective);
        BOOST_REQUIRE(!buttons.empty());
        BOOST_CHECK_EQUAL(buttons.front().name, "Left");
        return buttons.front().action;
    }

    boost::shared_ptr<v3d::editor::scene::Scene> scene;
    boost::shared_ptr<v3d::editor::scene::item::Mesh> cube;
    v3d::editor::tool::CameraControl camera;
    v3d::editor::tool::Select select;
    v3d::editor::tool::Transform handles;
};

BOOST_AUTO_TEST_SUITE(status_bar_test)

/**
 * The left button selects, adds to the selection and takes from it while that is held, and says
 * what the transform mode's handles do.
 **/
BOOST_FIXTURE_TEST_CASE(the_left_button_selects_or_moves, Tools) {
    BOOST_CHECK_EQUAL(left(), "Select");
    select.adding(true);
    BOOST_CHECK_EQUAL(left(), "Add or remove");
    select.adding(false);
    handles.mode(v3d::editor::tool::Transform::Mode::Rotate);
    BOOST_CHECK_EQUAL(left(), "Select, or drag a handle to rotate");
    handles.mode(v3d::editor::tool::Transform::Mode::Translate);
    BOOST_CHECK_EQUAL(left(), "Select, or drag a handle to move");
}

/**
 * A camera move held or latched takes the left button, and a held one wins over a latched one.
 **/
BOOST_FIXTURE_TEST_CASE(a_camera_move_takes_the_left_button, Tools) {
    camera.latch(v3d::editor::tool::CameraControl::CAMERA_MODE_DOLLY);
    BOOST_CHECK_EQUAL(left(), "Dolly");
    camera.hold(v3d::editor::tool::CameraControl::CAMERA_MODE_TRUCK);
    BOOST_CHECK_EQUAL(left(), "Truck");
    camera.release(v3d::editor::tool::CameraControl::CAMERA_MODE_TRUCK);
    BOOST_CHECK_EQUAL(left(), "Dolly");
    camera.unlatch();
    camera.hold(v3d::editor::tool::CameraControl::CAMERA_MODE_PAN);
    BOOST_CHECK_EQUAL(left(), "Orbit");
}

/**
 * The middle button turns a perspective camera, and is left out of an orthographic view.
 **/
BOOST_FIXTURE_TEST_CASE(the_middle_button_orbits_a_perspective_view, Tools) {
    const std::vector<Status::Button> perspective = StatusBar::buttons(camera, handles, select, true);
    BOOST_REQUIRE(!perspective.empty());
    BOOST_CHECK_EQUAL(perspective.back().name, "Middle");
    BOOST_CHECK_EQUAL(perspective.back().action, "Orbit");
    BOOST_CHECK_EQUAL(perspective.back().icon, "icon:mouse-middle");
    for (const Status::Button& button : StatusBar::buttons(camera, handles, select, false)) {
        BOOST_CHECK_NE(button.name, "Middle");
    }
}

/**
 * While the brush is on and a figure's joint holds several meshes, the left button says to choose
 * the slot of one.
 **/
BOOST_FIXTURE_TEST_CASE(the_left_button_says_to_choose_a_slot, Tools) {
    namespace figure = v3d::editor::command::figure;
    v3d::editor::test::CutOut cut("status_brush");
    const boost::shared_ptr<v3d::editor::scene::Scene> held(boost::shared_ptr<void>(), &cut.scene);
    for (const std::string& name : std::vector<std::string>{ "one", "two" }) {
        cut.slot(name, *cut.root, name + ".png", { .size = glm::vec2(1.0F) });
        const auto made = figure::makeMesh({ .scene = held, .figure = cut.figure, .slot = name, .region = name }, {});
        BOOST_REQUIRE(made.has_value());
        (*made)->redo();
    }
    v3d::editor::tool::WeightBrush brush({ .scene = held, .commands = boost::make_shared<v3d::editor::command::Stack>(),
        .shown = boost::make_shared<v3d::editor::view::weight::Shown>(), .refuse = {}, .figures = cut.figures });
    brush.on(true);
    cut.root->selected(true);
    BOOST_CHECK_EQUAL(StatusBar::buttons(camera, handles, select, false, &brush).front().action, "Choose the slot of a mesh to paint");
}

/**
 * While the left button only selects, the keys held with it follow it, each with what it does.
 * While one of them is held, or a camera move takes the button, none follows.
 **/
BOOST_FIXTURE_TEST_CASE(the_keys_held_with_the_left_button_follow_it, Tools) {
    const std::vector<Status::Button> idle = StatusBar::buttons(camera, handles, select, false);
    BOOST_REQUIRE_EQUAL(idle.size(), 4U);
    BOOST_CHECK(idle[0].modifier.empty());
    BOOST_CHECK_EQUAL(idle[0].icon, "icon:mouse-left");
    BOOST_CHECK_EQUAL(idle[1].modifier, "Shift");
    BOOST_CHECK_EQUAL(idle[1].action, "Add or remove");
    BOOST_CHECK_EQUAL(idle[2].modifier, "Alt");
    BOOST_CHECK_EQUAL(idle[2].action, "Dolly");
    BOOST_CHECK_EQUAL(idle[3].modifier, "Ctrl");
    BOOST_CHECK_EQUAL(idle[3].action, "Truck");

    select.adding(true);
    BOOST_CHECK_EQUAL(StatusBar::buttons(camera, handles, select, false).size(), 1U);
    select.adding(false);
    camera.latch(v3d::editor::tool::CameraControl::CAMERA_MODE_DOLLY);
    BOOST_CHECK_EQUAL(StatusBar::buttons(camera, handles, select, false).size(), 1U);
}

/**
 * While the brush is on, the left button paints, with the brush's radius and strength after it.
 * With no mesh to paint it selects one. A camera move takes the button from it.
 **/
BOOST_FIXTURE_TEST_CASE(the_left_button_paints_with_a_brush_on, Tools) {
    using v3d::brep::weight::brush::Brush;
    using v3d::editor::tool::WeightBrush;
    WeightBrush brush({ .scene = scene, .commands = boost::make_shared<v3d::editor::command::Stack>(),
        .shown = boost::make_shared<v3d::editor::view::weight::Shown>(), .refuse = {} });
    brush.painting({ .brush = { .kind = Brush::Kind::Smooth, .radius = 0.25F, .strength = 0.4F } });
    const auto shown = [&]() { return StatusBar::buttons(camera, handles, select, false, &brush); };
    BOOST_CHECK_EQUAL(shown().front().action, "Select");
    brush.on(true);
    BOOST_CHECK_EQUAL(shown().front().action, "Select a mesh to paint");
    cube->selected(true);
    BOOST_REQUIRE_EQUAL(shown().size(), 3U);
    BOOST_CHECK_EQUAL(shown()[0].action.find("Smooth weight"), 0U);
    BOOST_CHECK_NE(shown()[0].action.find("Radius 0.25"), std::string::npos);
    BOOST_CHECK_NE(shown()[0].action.find("Strength 0.4"), std::string::npos);
    BOOST_CHECK_EQUAL(shown()[1].modifier, "Alt");
    BOOST_CHECK_EQUAL(shown()[2].modifier, "Ctrl");
    camera.latch(v3d::editor::tool::CameraControl::CAMERA_MODE_DOLLY);
    BOOST_CHECK_EQUAL(shown().front().action, "Dolly");
}

/**
 * While joints are drawn, the left button says what the next one goes beneath.
 **/
BOOST_FIXTURE_TEST_CASE(the_left_button_draws_joints_with_their_tool_on, Tools) {
    v3d::editor::tool::JointDraw joints({ .scene = scene, .commands = boost::make_shared<v3d::editor::command::Stack>(), .refuse = {} });
    const auto shown = [&]() { return StatusBar::buttons(camera, handles, select, false, nullptr, &joints); };
    BOOST_CHECK_EQUAL(shown().front().action, "Select");
    joints.on(true);
    BOOST_REQUIRE_EQUAL(shown().size(), 3U);
    BOOST_CHECK_EQUAL(shown().front().action, "Draw the first joint of a chain");
    const boost::shared_ptr<v3d::editor::scene::item::Joint> hip = boost::make_shared<v3d::editor::scene::item::Joint>();
    hip->name("hip");
    scene->add(hip);
    scene->deselect();
    hip->selected(true);
    BOOST_CHECK_EQUAL(shown().front().action, "Draw a joint beneath hip");
    camera.latch(v3d::editor::tool::CameraControl::CAMERA_MODE_DOLLY);
    BOOST_CHECK_EQUAL(shown().front().action, "Dolly");
}

/**
 * While a mesh is edited, the left button says what it does to one, or to open one first.
 **/
BOOST_FIXTURE_TEST_CASE(the_left_button_edits_a_mesh_with_its_tool_on, Tools) {
    v3d::editor::test::CutOut cut("status_mesh");
    cut.slot("sheet", *cut.root, "sheet.png", {});
    // the case's scene, which outlives the tool
    const boost::shared_ptr<v3d::editor::scene::Scene> held(boost::shared_ptr<void>(), &cut.scene);
    const auto made = v3d::editor::command::figure::makeMesh({ .scene = held, .figure = cut.figure, .slot = "sheet", .region = "sheet" }, {});
    BOOST_REQUIRE(made.has_value());
    (*made)->redo();
    held->deselect();
    v3d::editor::tool::MeshEdit mesh({ .scene = held, .figures = cut.figures, .change = {}, .refuse = {} });
    const auto shown = [&]() { return StatusBar::buttons(camera, handles, select, false, nullptr, nullptr, &mesh); };
    BOOST_CHECK_EQUAL(shown().front().action, "Select");
    mesh.mode(v3d::editor::tool::MeshEdit::Mode::Draw);
    BOOST_REQUIRE_EQUAL(shown().size(), 3U);
    BOOST_CHECK_EQUAL(shown().front().action, "Select a figure or a joint with a mesh first");
    cut.root->selected(true);
    BOOST_CHECK_EQUAL(shown().front().action, "Add a point, or drag from one to draw an edge");
    mesh.mode(v3d::editor::tool::MeshEdit::Mode::Erase);
    BOOST_CHECK_EQUAL(shown().front().action, "Remove a point or a fixed edge");
}

/**
 * The frame is given against the timeline's last, and the frame rate's health against the
 * monitor's rate, or against 60 when that is not known.
 **/
BOOST_AUTO_TEST_CASE(the_frame_and_the_rates_health_read_plainly) {
    v3d::editor::scene::Timeline timeline;
    timeline.frame = 24;
    timeline.end = 120;
    BOOST_CHECK_EQUAL(StatusBar::frame(timeline), "Frame 24 of 120");

    BOOST_CHECK(StatusBar::health({ .mean = 16'666'667, .refresh = 60.0 }) == Status::Health::Good);
    BOOST_CHECK(StatusBar::health({ .mean = 25'000'000, .refresh = 60.0 }) == Status::Health::Low);
    BOOST_CHECK(StatusBar::health({ .mean = 50'000'000, .refresh = 60.0 }) == Status::Health::Poor);
    BOOST_CHECK(StatusBar::health({ .mean = 8'333'333, .refresh = 144.0 }) == Status::Health::Low);
    BOOST_CHECK(StatusBar::health({ .mean = 25'000'000, .refresh = 0.0 }) == Status::Health::Low);
    BOOST_CHECK(StatusBar::health({ .mean = 0, .refresh = 60.0 }) == Status::Health::Good);
}

/**
 * One selected item is shown with the constraints that pose it, in order. A constraint that is off,
 * or whose target is not there, is not named, and neither is one that only reads the item.
 **/
BOOST_FIXTURE_TEST_CASE(a_posed_item_names_its_constraints, Tools) {
    using v3d::editor::selection::SelectMask;
    const boost::shared_ptr<v3d::editor::scene::item::Light> light = boost::make_shared<v3d::editor::scene::item::Light>();
    scene->add(light);
    const auto parented = [this](const std::string& name, std::int64_t target) {
        return v3d::editor::test::constrain(scene.get(), { .name = name, .kind = v3d::editor::scene::constraint::kindNamed("parent"),
            .items = { cube->documentId() }, .target = target });
    };
    const std::int64_t held = parented("Held", light->documentId());
    parented("Lost", 999);
    parented("Carried", light->documentId());
    v3d::editor::scene::constraint::List list = scene->constraints();
    light->selected(true);
    BOOST_CHECK_EQUAL(StatusBar::selection(*scene, SelectMask::Object).find("Posed"), std::string::npos);
    light->selected(false);
    cube->selected(true);
    BOOST_CHECK_EQUAL(StatusBar::selection(*scene, SelectMask::Object), "Mesh · Vertices 8 · Faces 6 · Posed by Held and Carried");
    v3d::editor::scene::constraint::Constraint off = *list.at(held);
    off.on = false;
    BOOST_REQUIRE(list.replace(off));
    BOOST_REQUIRE(scene->constraints(list).has_value());
    BOOST_CHECK_EQUAL(StatusBar::selection(*scene, SelectMask::Object), "Mesh · Vertices 8 · Faces 6 · Posed by Carried");
}

/**
 * Under a mask that selects whole items, one item is named, with a mesh's vertices and faces, and
 * several are counted by kind. Under one that selects parts the count is of those parts. An edge
 * counts once whichever of its halves are selected.
 **/
BOOST_FIXTURE_TEST_CASE(the_selection_is_counted_under_the_mask, Tools) {
    BOOST_CHECK_EQUAL(StatusBar::selection(*scene, v3d::editor::selection::SelectMask::Object), "Nothing selected");
    cube->selected(true);
    BOOST_CHECK_EQUAL(StatusBar::selection(*scene, v3d::editor::selection::SelectMask::Object), "Mesh · Vertices 8 · Faces 6");
    cube->name("Box");
    BOOST_CHECK_EQUAL(StatusBar::selection(*scene, v3d::editor::selection::SelectMask::Object), "Box · Vertices 8 · Faces 6");
    const boost::shared_ptr<v3d::editor::scene::item::Light> light = boost::make_shared<v3d::editor::scene::item::Light>();
    scene->add(light);
    light->selected(true);
    BOOST_CHECK_EQUAL(StatusBar::selection(*scene, v3d::editor::selection::SelectMask::Object), "1 mesh · 1 light");
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> second = boost::make_shared<v3d::editor::scene::item::Mesh>(v3d::brep::cube());
    scene->add(second);
    second->selected(true);
    BOOST_CHECK_EQUAL(StatusBar::selection(*scene, v3d::editor::selection::SelectMask::Object), "2 meshes · 1 light");

    v3d::editor::scene::item::Components& parts = scene->components();
    BOOST_CHECK_EQUAL(StatusBar::selection(*scene, v3d::editor::selection::SelectMask::Face), "Nothing selected");
    parts.select(cube->id(), v3d::editor::scene::item::Component::Face, 0, true);
    BOOST_CHECK_EQUAL(StatusBar::selection(*scene, v3d::editor::selection::SelectMask::Face), "1 face");
    parts.select(cube->id(), v3d::editor::scene::item::Component::Vertex, 0, true);
    parts.select(cube->id(), v3d::editor::scene::item::Component::Vertex, 1, true);
    BOOST_CHECK_EQUAL(StatusBar::selection(*scene, v3d::editor::selection::SelectMask::Vertex), "2 vertices");

    const v3d::brep::BRep& mesh = *cube->geometry();
    const v3d::brep::Index pair = mesh.edge(0)->pair();
    BOOST_REQUIRE(pair != v3d::brep::INVALID_ID);
    parts.select(cube->id(), v3d::editor::scene::item::Component::Edge, pair, true);
    BOOST_CHECK_EQUAL(StatusBar::selection(*scene, v3d::editor::selection::SelectMask::Edge), "1 edge");
    parts.select(cube->id(), v3d::editor::scene::item::Component::Edge, 0, true);
    BOOST_CHECK_EQUAL(StatusBar::selection(*scene, v3d::editor::selection::SelectMask::Edge), "1 edge");
    const v3d::brep::Index next = mesh.edge(0)->next();
    parts.select(cube->id(), v3d::editor::scene::item::Component::Edge, next, true);
    BOOST_CHECK_EQUAL(StatusBar::selection(*scene, v3d::editor::selection::SelectMask::Edge), "2 edges");
}

/**
 * A count names one thing in the singular, and the frame rate is rounded to a whole number.
 **/
BOOST_AUTO_TEST_CASE(counts_and_rates_read_plainly) {
    BOOST_CHECK_EQUAL(v3d::editor::document::counted(1, "vertex", "vertices"), "1 vertex");
    BOOST_CHECK_EQUAL(v3d::editor::document::counted(0, "vertex", "vertices"), "0 vertices");
    BOOST_CHECK_EQUAL(StatusBar::rate(16'666'667), "60 fps");
    BOOST_CHECK_EQUAL(StatusBar::rate(0), "");
}

/**
 * The frame rate's slot is as wide as three digits, whatever the rate is now, and grows only for
 * a rate wider than that.
 **/
BOOST_AUTO_TEST_CASE(the_rates_slot_does_not_follow_the_rate) {
    const v3d::ui::paint::Type figures = v3d::ui::typeset::body().tabular();
    const float slot = StatusBar::rateRoom(figures, "9 fps");
    BOOST_CHECK_EQUAL(slot, figures.width("000 fps"));
    BOOST_CHECK_EQUAL(StatusBar::rateRoom(figures, "60 fps"), slot);
    BOOST_CHECK_EQUAL(StatusBar::rateRoom(figures, "111 fps"), slot);
    BOOST_CHECK_EQUAL(StatusBar::rateRoom(figures, "888 fps"), slot);
    BOOST_CHECK_GT(StatusBar::rateRoom(figures, "8888 fps"), slot);
    BOOST_CHECK_EQUAL(StatusBar::rateRoom(v3d::ui::paint::Type(), "60 fps"), 0.0F);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
