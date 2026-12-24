/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Curve.h>
#include <api/brep/Assign.h>
#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/HalfEdge.h>
#include <api/brep/Index.h>
#include <api/brep/Layer.h>
#include <api/brep/Primitives.h>
#include <api/log/Logger.h>
#include <api/render/realtime/canvas/Canvas.h>
#include <api/ui/Immediate.h>
#include <api/ui/tests/support/Typeset.h>
#include <vertical3d/src/command/Command.h>
#include <vertical3d/src/command/Edit.h>
#include <vertical3d/src/command/Stack.h>
#include <vertical3d/src/control/PropertiesEditor.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/document/Outcome.h>
#include <vertical3d/src/scene/item/Camera.h>
#include <vertical3d/src/scene/item/Components.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/Pose.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Properties.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/scene/Units.h>

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace {

using v3d::editor::command::Edit;
using v3d::editor::control::PropertiesEditor;

/**
 * What the editor wrote, and where.
 **/
using Written = v3d::ui::typeset::Written;

/**
 * A properties editor over a document of a cube and a camera, drawn into a 300 by 600 region at
 * the canvas's corner. The layer measures ten pixels a character and records what it writes.
 * What each operation it asks the document for did is kept.
 **/
struct Panel {
    Panel() :
        document(boost::make_shared<v3d::editor::document::Document>(boost::make_shared<v3d::log::Logger>(),
            boost::filesystem::temp_directory_path() / "v3d_properties_editor")),
        history(document->history()),
        scene(document->scene()),
        cube(boost::make_shared<v3d::editor::scene::item::Mesh>(v3d::brep::cube())),
        camera(boost::make_shared<v3d::editor::scene::item::Camera>()),
        layer(v3d::ui::typeset::mono(&written)),
        editor(document, [this](const v3d::editor::document::Outcome& outcome) { reported.push_back(outcome); }) {
        cube->name("Cube");
        scene->add(cube);
        scene->add(camera);
        canvas.resize(glm::uvec2(400, 700));
    }

    /**
     * Draw one frame of the editor under some input.
     **/
    void frame(const v3d::ui::Immediate::Input& input) {
        written.clear();
        layer.begin(&canvas, input);
        editor.draw(&layer, 1, glm::vec4(0.0F, 0.0F, 300.0F, 600.0F));
        layer.end();
    }

    /**
     * @return a point inside the field whose label was written, the first of that label
     **/
    std::optional<glm::vec2> at(const std::string& label) const {
        for (const Written& each : written) {
            if (each.text == label) {
                return each.pen + glm::vec2(2.0F, -4.0F);
            }
        }
        return std::nullopt;
    }

    bool wrote(const std::string& text) const {
        return at(text).has_value();
    }

    static v3d::ui::Immediate::Input input(const glm::vec2& cursor, bool down, bool pressed, bool released) {
        v3d::ui::Immediate::Input made;
        made.cursor = cursor;
        made.down = down;
        made.pressed = pressed;
        made.released = released;
        return made;
    }

    /**
     * Drag across a number from a point, by a distance in two moves: one within the distance
     * that starts a drag, and the rest.
     **/
    void drag(const glm::vec2& from, float across) {
        frame(input(from, false, false, false));
        frame(input(from, true, true, false));
        frame(input(from + glm::vec2(2.0F, 0.0F), true, false, false));
        frame(input(from + glm::vec2(2.0F + across, 0.0F), true, false, false));
        frame(input(from + glm::vec2(2.0F + across, 0.0F), false, false, true));
    }

    boost::shared_ptr<v3d::editor::document::Document> document;
    boost::shared_ptr<v3d::editor::command::Stack> history;
    boost::shared_ptr<v3d::editor::scene::Scene> scene;
    std::vector<v3d::editor::document::Outcome> reported;
    boost::shared_ptr<v3d::editor::scene::item::Mesh> cube;
    boost::shared_ptr<v3d::editor::scene::item::Camera> camera;
    v3d::render::realtime::canvas::Canvas canvas;
    std::vector<Written> written;
    v3d::ui::Immediate layer;
    PropertiesEditor editor;
};

BOOST_AUTO_TEST_SUITE(properties_editor_test)

/**
 * Each path is shown under its heading, and an angle moves half a degree a pixel where a
 * distance moves a hundredth of a unit.
 **/
BOOST_AUTO_TEST_CASE(a_path_is_shown_under_its_heading) {
    const PropertiesEditor::Field turn = PropertiesEditor::field("rotation.y");
    BOOST_CHECK_EQUAL(turn.group, "Rotation");
    BOOST_CHECK_EQUAL(turn.label, "Y");
    BOOST_CHECK_EQUAL(turn.speed, 0.5F);
    BOOST_CHECK_EQUAL(PropertiesEditor::field("translation.x").speed, 0.01F);
    BOOST_CHECK_EQUAL(PropertiesEditor::field("lens.fov").label, "Field of View");
    BOOST_CHECK_EQUAL(PropertiesEditor::field("unknown").label, "unknown");
}

/**
 * An edit command writes either end of an edit back whole, and two sets of values that differ
 * only in the last bits of a placement are the same.
 **/
BOOST_AUTO_TEST_CASE(an_edit_command_puts_either_end_back) {
    const boost::shared_ptr<v3d::editor::scene::item::Camera> camera = boost::make_shared<v3d::editor::scene::item::Camera>();
    const Edit::Values before = Edit::of(*camera);
    Edit::Values after = before;
    after.name = "Shot";
    after.pose.placement.position = glm::vec3(1.0F, 2.0F, 3.0F);
    after.pose.lens.fov = 30.0F;
    Edit::apply(camera.get(), after);
    BOOST_CHECK(Edit::same(Edit::of(*camera), after));
    BOOST_CHECK(!Edit::same(before, after));

    // the command reads where the edit ended from the item
    Edit command(camera, before, "edit lens");
    command.undo();
    BOOST_CHECK(camera->name().empty());
    BOOST_CHECK_EQUAL(camera->lens().fov, before.pose.lens.fov);
    BOOST_CHECK(camera->translation() == glm::vec3(0.0F));
    command.redo();
    BOOST_CHECK_EQUAL(camera->name(), "Shot");
    BOOST_CHECK_EQUAL(command.name(), "edit lens");

    Edit::Values nudged = before;
    nudged.pose.placement.position.x += 1e-8F;
    BOOST_CHECK(Edit::same(before, nudged));
}

/**
 * With nothing selected the editor shows the scene's settings, with more than one item it says
 * so, and with one it shows that item.
 **/
BOOST_FIXTURE_TEST_CASE(it_shows_one_selected_item, Panel) {
    frame({});
    BOOST_CHECK(wrote("Scene"));
    BOOST_CHECK(wrote("Metres"));
    BOOST_CHECK(!wrote("Translation"));
    cube->selected(true);
    camera->selected(true);
    frame({});
    BOOST_CHECK(wrote("2 items are selected"));
    BOOST_CHECK(!wrote("Translation"));

    camera->selected(false);
    frame({});
    BOOST_CHECK(wrote("Mesh"));
    BOOST_CHECK(wrote("Translation"));
    BOOST_CHECK(wrote("Rotation"));
    BOOST_CHECK(wrote("Scale"));
    BOOST_CHECK(!wrote("Lens"));
}

/**
 * A group along x, y and z is one row of three. A distance is shown in the scene's unit, which
 * follows the scene, and an angle with a degree sign.
 **/
BOOST_FIXTURE_TEST_CASE(a_placement_is_a_row_of_three_in_its_units, Panel) {
    cube->selected(true);
    frame({});
    const std::optional<glm::vec2> x = at("X");
    const std::optional<glm::vec2> y = at("Y");
    const std::optional<glm::vec2> z = at("Z");
    BOOST_REQUIRE(x.has_value());
    BOOST_REQUIRE(y.has_value());
    BOOST_REQUIRE(z.has_value());
    const glm::vec2 first = x.value_or(glm::vec2(0.0F));
    const glm::vec2 second = y.value_or(glm::vec2(0.0F));
    const glm::vec2 third = z.value_or(glm::vec2(0.0F));
    BOOST_CHECK_EQUAL(first.y, second.y);
    BOOST_CHECK_EQUAL(second.y, third.y);
    BOOST_CHECK_LT(first.x, second.x);
    BOOST_CHECK_LT(second.x, third.x);
    BOOST_CHECK(wrote("0 m"));
    BOOST_CHECK(wrote("0°"));

    scene->length(v3d::editor::scene::Length::Centimetre);
    frame({});
    BOOST_CHECK(wrote("0 cm"));
    BOOST_CHECK(!wrote("0 m"));
}

/**
 * Each path is shown with its unit: a distance in the scene's, an angle in degrees, a cone in
 * radians, and a scale with none.
 **/
BOOST_AUTO_TEST_CASE(a_path_is_shown_with_its_unit) {
    BOOST_CHECK_EQUAL(PropertiesEditor::unit("translation.y", v3d::editor::scene::Length::Foot), " ft");
    BOOST_CHECK_EQUAL(PropertiesEditor::unit("lens.near", v3d::editor::scene::Length::Metre), " m");
    BOOST_CHECK_EQUAL(PropertiesEditor::unit("rotation.z", v3d::editor::scene::Length::Metre), "°");
    BOOST_CHECK_EQUAL(PropertiesEditor::unit("lens.fov", v3d::editor::scene::Length::Metre), "°");
    BOOST_CHECK_EQUAL(PropertiesEditor::unit("emission.cone", v3d::editor::scene::Length::Metre), " rad");
    BOOST_CHECK(PropertiesEditor::unit("scale.x", v3d::editor::scene::Length::Metre).empty());
}

/**
 * The Keys tab lists each curve the item has, by the property it drives, with its count of keys.
 * A mesh has a Mesh tab that counts its vertices and faces.
 **/
BOOST_FIXTURE_TEST_CASE(the_tabs_show_keys_and_counts, Panel) {
    v3d::animation::Curve curve;
    curve.set(1.0F, 0.0F);
    curve.set(10.0F, 2.0F);
    BOOST_REQUIRE(scene->curve(cube->id(), "translation.x", curve));
    cube->selected(true);
    // the tabs share the strip's width from the second frame, once the first has counted them
    frame({});
    frame({});
    BOOST_CHECK(wrote("Item"));
    BOOST_CHECK(wrote("Mesh"));
    const std::optional<glm::vec2> keysTab = at("Keys");
    BOOST_REQUIRE(keysTab.has_value());
    const glm::vec2 onKeys = keysTab.value_or(glm::vec2(0.0F));
    frame(input(onKeys, false, false, false));
    frame(input(onKeys, true, true, false));
    frame(input(onKeys, false, false, true));
    frame({});
    BOOST_CHECK(wrote("Translation X  2 keys"));
    BOOST_CHECK(!wrote("Name"));
}

/**
 * A camera shows its lens, and a drag of its field of view moves it.
 **/
BOOST_FIXTURE_TEST_CASE(a_camera_shows_its_lens, Panel) {
    camera->selected(true);
    frame({});
    BOOST_CHECK(wrote("Lens"));
    const std::optional<glm::vec2> fov = at("Field of View");
    BOOST_REQUIRE(fov);
    const float was = camera->lens().fov;
    drag(*fov, 20.0F);
    BOOST_CHECK_CLOSE(camera->lens().fov, was + 2.0F, 0.01F);
}

/**
 * A drag of a number moves the item as it goes, and is one change in the history when it is let
 * go, which undo takes back whole.
 **/
BOOST_FIXTURE_TEST_CASE(a_drag_is_one_change, Panel) {
    cube->selected(true);
    frame({});
    // the first X is the translation's
    const std::optional<glm::vec2> x = at("X");
    BOOST_REQUIRE(x);
    drag(*x, 50.0F);
    BOOST_CHECK_CLOSE(cube->translation().x, 0.5F, 0.01F);
    BOOST_CHECK_EQUAL(history->undoDepth(), 1U);

    history->undo()->undo();
    BOOST_CHECK(cube->translation() == glm::vec3(0.0F));
}

/**
 * A value that would make a lens invalid is not written.
 **/
BOOST_FIXTURE_TEST_CASE(an_invalid_lens_is_not_written, Panel) {
    camera->selected(true);
    frame({});
    const std::optional<glm::vec2> near = at("Near");
    BOOST_REQUIRE(near);
    const float was = camera->lens().clipping.x;
    drag(*near, -1000.0F);
    BOOST_CHECK_EQUAL(camera->lens().clipping.x, was);
    BOOST_CHECK_EQUAL(history->undoDepth(), 0U);
}

/**
 * Typing a name renames the item as it is typed, and is one change when the field lets go.
 **/
BOOST_FIXTURE_TEST_CASE(a_rename_is_one_change, Panel) {
    cube->selected(true);
    frame({});
    // a press past the end of the name puts the caret there
    const std::optional<glm::vec2> start = at("Cube");
    BOOST_REQUIRE(start);
    const std::optional<glm::vec2> name = *start + glm::vec2(60.0F, 0.0F);
    frame(input(*name, false, false, false));
    frame(input(*name, true, true, false));
    frame(input(*name, false, false, true));
    BOOST_REQUIRE(layer.typing());
    BOOST_CHECK(layer.typed("s"));
    frame(input(*name, false, false, false));
    BOOST_CHECK_EQUAL(cube->name(), "Cubes");
    BOOST_CHECK_EQUAL(history->undoDepth(), 0U);
    BOOST_CHECK(layer.press("return"));
    frame(input(*name, false, false, false));
    BOOST_REQUIRE_EQUAL(history->undoDepth(), 1U);

    const boost::shared_ptr<v3d::editor::command::Command> undone = history->undo();
    BOOST_CHECK_EQUAL(undone->name(), "rename");
    undone->undo();
    BOOST_CHECK_EQUAL(cube->name(), "Cube");
}

/**
 * A name may match another item's while it is typed, and is made unique when the edit ends.
 **/
BOOST_FIXTURE_TEST_CASE(a_rename_ends_with_a_unique_name, Panel) {
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> other = boost::make_shared<v3d::editor::scene::item::Mesh>(v3d::brep::cube());
    other->name("Cubes");
    scene->add(other);
    cube->selected(true);
    frame({});
    const std::optional<glm::vec2> start = at("Cube");
    BOOST_REQUIRE(start);
    const std::optional<glm::vec2> name = *start + glm::vec2(60.0F, 0.0F);
    frame(input(*name, false, false, false));
    frame(input(*name, true, true, false));
    frame(input(*name, false, false, true));
    BOOST_REQUIRE(layer.typing());
    BOOST_CHECK(layer.typed("s"));
    frame(input(*name, false, false, false));
    BOOST_CHECK_EQUAL(cube->name(), "Cubes");
    BOOST_CHECK(layer.press("return"));
    frame(input(*name, false, false, false));
    BOOST_CHECK_EQUAL(cube->name(), "Cubes.001");
    BOOST_CHECK_EQUAL(other->name(), "Cubes");

    BOOST_REQUIRE_EQUAL(history->undoDepth(), 1U);
    history->undo()->undo();
    BOOST_CHECK_EQUAL(cube->name(), "Cube");
}

/**
 * A rename still open when its item stops being the one shown is one change, under its own
 * name, as soon as the editor is drawn without it.
 **/
BOOST_FIXTURE_TEST_CASE(a_rename_ends_when_its_item_is_no_longer_shown, Panel) {
    cube->selected(true);
    frame({});
    const std::optional<glm::vec2> start = at("Cube");
    BOOST_REQUIRE(start);
    const std::optional<glm::vec2> name = *start + glm::vec2(60.0F, 0.0F);
    frame(input(*name, false, false, false));
    frame(input(*name, true, true, false));
    frame(input(*name, false, false, true));
    BOOST_REQUIRE(layer.typing());
    BOOST_CHECK(layer.typed("s"));
    frame(input(*name, false, false, false));
    BOOST_CHECK_EQUAL(cube->name(), "Cubes");
    BOOST_CHECK_EQUAL(history->undoDepth(), 0U);

    cube->selected(false);
    frame({});
    BOOST_REQUIRE_EQUAL(history->undoDepth(), 1U);
    BOOST_CHECK_EQUAL(history->undo()->name(), "rename");
}

/**
 * A rename still open when the history is cleared, as opening a project clears it, was made to
 * the scene that was replaced. It is dropped, and the new history stays empty and saved.
 **/
BOOST_FIXTURE_TEST_CASE(a_rename_open_when_a_project_opens_is_dropped, Panel) {
    cube->selected(true);
    frame({});
    const std::optional<glm::vec2> start = at("Cube");
    BOOST_REQUIRE(start);
    const std::optional<glm::vec2> name = *start + glm::vec2(60.0F, 0.0F);
    frame(input(*name, false, false, false));
    frame(input(*name, true, true, false));
    frame(input(*name, false, false, true));
    BOOST_REQUIRE(layer.typing());
    BOOST_CHECK(layer.typed("s"));
    frame(input(*name, false, false, false));
    BOOST_CHECK_EQUAL(cube->name(), "Cubes");

    // what opening a project does to the scene and the history
    scene->clear();
    scene->add(boost::make_shared<v3d::editor::scene::item::Camera>());
    history->clear();
    frame({});
    BOOST_CHECK_EQUAL(history->undoDepth(), 0U);
    BOOST_CHECK(!history->dirty());
}

/**
 * The Item tab has three headings: Transform over the placement, Camera over what a camera has
 * of its own, and Item over the name and parent. A click on a heading folds what is under it,
 * and leaves the rest. A fold stays when another item is shown.
 **/
BOOST_FIXTURE_TEST_CASE(the_item_tab_is_under_headings_that_fold, Panel) {
    camera->selected(true);
    frame({});
    BOOST_CHECK(wrote("Transform"));
    BOOST_CHECK(wrote("Camera"));
    BOOST_CHECK(wrote("Name"));
    BOOST_CHECK(wrote("Parent"));
    BOOST_CHECK(wrote("Translation"));

    const std::optional<glm::vec2> heading = at("Transform");
    BOOST_REQUIRE(heading);
    frame(input(*heading, false, false, false));
    frame(input(*heading, true, true, false));
    frame(input(*heading, false, false, true));
    frame({});
    BOOST_CHECK(wrote("Transform"));
    BOOST_CHECK(!wrote("Translation"));
    BOOST_CHECK(wrote("Lens"));
    BOOST_CHECK(wrote("Name"));

    // a mesh has nothing of its own to head
    camera->selected(false);
    cube->selected(true);
    frame({});
    BOOST_CHECK(!wrote("Lens"));
    BOOST_CHECK(!wrote("Translation"));
}

/**
 * The Parent combo offers None and every item but the one shown and what is beneath it. A choice
 * puts the item beneath the one chosen as one of the document's operations. The operation says
 * so, and undo takes it back.
 **/
BOOST_FIXTURE_TEST_CASE(a_new_parent_is_one_change, Panel) {
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> child = boost::make_shared<v3d::editor::scene::item::Mesh>(v3d::brep::cube());
    child->name("Child");
    scene->add(child);
    scene->parent(child->id(), cube->id());
    cube->selected(true);
    frame({});
    BOOST_CHECK(wrote("None"));

    const std::optional<glm::vec2> combo = at("Parent");
    BOOST_REQUIRE(combo);
    frame(input(*combo, false, false, false));
    frame(input(*combo, true, true, false));
    frame(input(*combo, false, false, true));
    frame({});
    BOOST_CHECK(wrote("Camera"));
    BOOST_CHECK(!wrote("Child"));

    const std::optional<glm::vec2> choice = at("Camera");
    BOOST_REQUIRE(choice);
    frame(input(*choice, false, false, false));
    frame(input(*choice, true, true, false));
    frame(input(*choice, false, false, true));
    frame({});
    BOOST_CHECK(scene->parent(cube->id()) == camera);
    BOOST_CHECK(scene->parent(child->id()) == cube);
    BOOST_REQUIRE_EQUAL(history->undoDepth(), 1U);
    BOOST_REQUIRE_EQUAL(reported.size(), 1U);
    BOOST_REQUIRE(reported.back().has_value());
    BOOST_CHECK_EQUAL(reported.back()->message, "put Cube beneath Camera");

    const boost::shared_ptr<v3d::editor::command::Command> undone = history->undo();
    BOOST_CHECK_EQUAL(undone->name(), "parent");
    undone->undo();
    BOOST_CHECK(!scene->parent(cube->id()));
}

/**
 * The rotation's order is a list beside its angles. A choice from it gives the item the order as
 * one of the document's operations, which keeps its angles, and undo takes it back.
 **/
BOOST_FIXTURE_TEST_CASE(a_rotation_order_is_chosen_from_a_list, Panel) {
    const glm::vec3 angles(30.0F, 40.0F, 50.0F);
    cube->rotation(v3d::editor::scene::fromEuler(angles, v3d::editor::scene::item::Item::Order::XYZ));
    cube->selected(true);
    frame({});
    BOOST_CHECK(wrote("XYZ"));
    const std::optional<glm::vec2> rotation = at("Rotation");
    const std::optional<glm::vec2> combo = at("Order");
    BOOST_REQUIRE(rotation);
    BOOST_REQUIRE(combo);
    BOOST_CHECK_GT(combo.value_or(glm::vec2(0.0F)).y, rotation.value_or(glm::vec2(0.0F)).y);
    frame(input(*combo, false, false, false));
    frame(input(*combo, true, true, false));
    frame(input(*combo, false, false, true));
    frame({});
    const std::optional<glm::vec2> choice = at("ZXY");
    BOOST_REQUIRE(choice);
    frame(input(*choice, false, false, false));
    frame(input(*choice, true, true, false));
    frame(input(*choice, false, false, true));
    frame({});
    BOOST_CHECK(cube->order() == v3d::editor::scene::item::Item::Order::ZXY);
    const glm::vec3 kept = v3d::editor::scene::eulerNear(cube->rotation(), glm::vec3(0.0F), v3d::editor::scene::item::Item::Order::ZXY);
    BOOST_CHECK_CLOSE(kept.x, angles.x, 0.01F);
    BOOST_CHECK_CLOSE(kept.y, angles.y, 0.01F);
    BOOST_CHECK_CLOSE(kept.z, angles.z, 0.01F);
    BOOST_CHECK(wrote("ZXY"));
    BOOST_REQUIRE_EQUAL(history->undoDepth(), 1U);
    BOOST_REQUIRE_EQUAL(reported.size(), 1U);
    BOOST_REQUIRE(reported.back().has_value());
    BOOST_CHECK_EQUAL(reported.back()->message, "gave 1 item the rotation order ZXY, keeping the angles");

    const boost::shared_ptr<v3d::editor::command::Command> undone = history->undo();
    BOOST_CHECK_EQUAL(undone->name(), "rotation order");
    undone->undo();
    BOOST_CHECK(cube->order() == v3d::editor::scene::item::Item::Order::XYZ);
}

/**
 * The Shown in renders check takes the item out of renders as one of the document's operations,
 * which says so, and leaves it in the views.
 **/
BOOST_FIXTURE_TEST_CASE(shown_in_renders_is_one_change, Panel) {
    cube->selected(true);
    frame({});
    const std::optional<glm::vec2> check = at("Shown in renders");
    BOOST_REQUIRE(check);
    frame(input(*check, false, false, false));
    frame(input(*check, true, true, false));
    frame(input(*check, false, false, true));
    BOOST_CHECK(!cube->shown().renders);
    BOOST_CHECK(cube->shown().views);
    BOOST_REQUIRE_EQUAL(history->undoDepth(), 1U);
    BOOST_REQUIRE_EQUAL(reported.size(), 1U);
    BOOST_REQUIRE(reported.back().has_value());
    BOOST_CHECK_EQUAL(reported.back()->message, "left out 1 item of renders");
    const boost::shared_ptr<v3d::editor::command::Command> undone = history->undo();
    BOOST_CHECK_EQUAL(undone->name(), "shown in renders");
    undone->undo();
    BOOST_CHECK(cube->shown().renders);
}

/**
 * A mesh whose geometry another item shows says how many items share it on its Mesh tab, and
 * Make Unique there gives it a copy of its own as one change.
 **/
BOOST_FIXTURE_TEST_CASE(a_shared_mesh_is_made_unique_from_its_tab, Panel) {
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> twin = boost::make_shared<v3d::editor::scene::item::Mesh>(cube->geometry());
    scene->add(twin);
    cube->selected(true);
    const auto tab = [this]() {
        frame({});
        frame({});
        const std::optional<glm::vec2> mesh = at("Mesh");
        BOOST_REQUIRE(mesh);
        frame(input(*mesh, false, false, false));
        frame(input(*mesh, true, true, false));
        frame(input(*mesh, false, false, true));
        frame({});
    };
    tab();
    BOOST_CHECK(wrote("Vertices 8"));
    BOOST_CHECK(wrote("Shared by 2 items"));
    const std::optional<glm::vec2> button = at("Make Unique");
    BOOST_REQUIRE(button);
    frame(input(*button, false, false, false));
    frame(input(*button, true, true, false));
    frame(input(*button, false, false, true));
    BOOST_CHECK(cube->geometry() != twin->geometry());
    BOOST_REQUIRE_EQUAL(history->undoDepth(), 1U);
    BOOST_REQUIRE_EQUAL(reported.size(), 1U);
    BOOST_CHECK(reported.back().has_value());

    frame({});
    BOOST_CHECK(wrote("Vertices 8"));
    BOOST_CHECK(!wrote("Shared by 2 items"));
    BOOST_CHECK(!wrote("Make Unique"));
}

/**
 * The Mesh tab shows the crease of the selected edges and the colour of the selected faces, each
 * the mean of the parts. A drag sets every selected part as it goes, and is one change when it is
 * let go, which undo takes back with the parts still selected.
 **/
BOOST_FIXTURE_TEST_CASE(a_drag_sets_the_selected_parts, Panel) {
    using Component = v3d::editor::scene::item::Component;
    const boost::shared_ptr<v3d::brep::BRep> mesh = cube->geometry();
    cube->selected(true);
    scene->components().select(cube->id(), Component::Edge, 0, true);
    frame({});
    frame({});
    const std::optional<glm::vec2> tab = at("Mesh");
    BOOST_REQUIRE(tab);
    frame(input(*tab, false, false, false));
    frame(input(*tab, true, true, false));
    frame(input(*tab, false, false, true));
    frame({});
    BOOST_CHECK(wrote("1 edge selected"));
    BOOST_CHECK(!wrote("Colour"));
    const std::optional<glm::vec2> crease = at("Crease");
    BOOST_REQUIRE(crease);
    drag(*crease, 100.0F);
    const v3d::brep::Index edge = mesh->edge(0)->fullEdge();
    BOOST_CHECK_CLOSE(v3d::brep::creaseOf(*mesh, v3d::brep::Domain::Edge, { edge }), 1.0F, 0.01F);
    BOOST_REQUIRE_EQUAL(history->undoDepth(), 1U);
    BOOST_CHECK_EQUAL(history->undo()->name(), "crease");
    BOOST_CHECK_EQUAL(v3d::brep::creaseOf(*mesh, v3d::brep::Domain::Edge, { edge }), 0.0F);
    BOOST_CHECK(scene->components().selected(cube->id(), Component::Edge, 0));

    scene->deselectComponents();
    scene->components().select(cube->id(), Component::Face, 3, true);
    frame({});
    BOOST_CHECK(wrote("1 face selected"));
    BOOST_CHECK(wrote("Colour"));
    BOOST_CHECK(!wrote("Crease"));
    const std::optional<glm::vec2> red = at("Red");
    BOOST_REQUIRE(red);
    drag(*red, -100.0F);
    BOOST_CHECK((v3d::brep::colorOf(*mesh, v3d::brep::Domain::Face, { 3 }) == glm::vec4(0.5F, 1.0F, 1.0F, 1.0F)));
    BOOST_CHECK((v3d::brep::colorOf(*mesh, v3d::brep::Domain::Face, { 0 }) == v3d::brep::UNPAINTED));
    BOOST_REQUIRE_EQUAL(history->undoDepth(), 1U);
    history->undo();
    BOOST_CHECK(mesh->attributes().find(v3d::brep::Attributes::COLOR) == nullptr);
}

/**
 * A properties editor that closes takes its folds with it.
 **/
BOOST_FIXTURE_TEST_CASE(a_closed_properties_editor_is_forgotten, Panel) {
    camera->selected(true);
    frame({});
    const std::optional<glm::vec2> heading = at("Transform");
    BOOST_REQUIRE(heading);
    frame(input(*heading, false, false, false));
    frame(input(*heading, true, true, false));
    frame(input(*heading, false, false, true));
    frame({});
    BOOST_REQUIRE(!wrote("Translation"));

    editor.forget(1);
    frame({});
    BOOST_CHECK(wrote("Translation"));
}

/**
 * A 2D joint shows its own numbers: one angle, a shear, and no rotation order. A drag of the angle
 * past a turn is one edit.
 **/
BOOST_AUTO_TEST_CASE(properties_flat_joint_test) {
    Panel panel;
    const boost::shared_ptr<v3d::editor::scene::item::flat::Joint> joint = boost::make_shared<v3d::editor::scene::item::flat::Joint>();
    joint->pose({ .own = { .rotation = 350.0F } });
    panel.scene->add(joint);
    joint->selected(true);
    panel.frame({});
    BOOST_CHECK(panel.wrote("Shear"));
    BOOST_CHECK(!panel.wrote("Order"));
    BOOST_CHECK(!panel.wrote("Z"));
    const std::optional<glm::vec2> angle = panel.at("Angle");
    BOOST_REQUIRE(angle);
    panel.drag(*angle, 60.0F);
    BOOST_CHECK_GT(joint->pose().own.rotation, 360.0F);
    BOOST_CHECK_EQUAL(panel.history->undoDepth(), 1U);
    panel.history->undo();
    BOOST_CHECK_EQUAL(joint->pose().own.rotation, 350.0F);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
