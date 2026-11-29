/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Curve.h>
#include <api/curve/Curve.h>
#include <api/curve/Curves.h>
#include <api/curve/Nurbs.h>
#include <api/log/Logger.h>
#include <api/type/Failure.h>
#include <api/type/camera/Profile.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/document/Outcome.h>
#include <vertical3d/src/scene/item/Camera.h>
#include <vertical3d/src/scene/item/CreateItem.h>
#include <vertical3d/src/scene/item/Curve.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/RenderSettings.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/scene/Timeline.h>
#include <vertical3d/src/scene/Units.h>
#include <vertical3d/src/store/Project.h>

#include <cstddef>
#include <expected>
#include <string>
#include <tuple>
#include <variant>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/make_shared.hpp>
#include <boost/system/error_code.hpp>
#include <boost/test/unit_test.hpp>

namespace {


/**
 * A project directory in the temporary directory, removed before and after the case.
 **/
class Scratch final {
 public:
    explicit Scratch(const std::string& name) :
        path_(boost::filesystem::temp_directory_path() / ("v3d_document_" + name)) {
        boost::filesystem::remove_all(path_);
    }

    ~Scratch() {
        boost::system::error_code error;
        boost::filesystem::remove_all(path_, error);
    }

    Scratch(const Scratch&) = delete;
    Scratch& operator=(const Scratch&) = delete;

    const boost::filesystem::path& path() const {
        return path_;
    }

 private:
    boost::filesystem::path path_;
};

v3d::editor::document::Document document(const boost::filesystem::path& project) {
    return v3d::editor::document::Document(boost::make_shared<v3d::log::Logger>(), project);
}

/**
 * What an outcome tells the user: its message, or the reason it refused.
 **/
std::string said(const v3d::editor::document::Outcome& outcome) {
    return outcome ? outcome->message : outcome.error().reason;
}

/**
 * Whether an outcome is a change undo takes back.
 **/
bool undoable(const v3d::editor::document::Outcome& outcome) {
    return outcome && outcome->undoable;
}

BOOST_AUTO_TEST_SUITE(document_test)

/**
 * An operation applies itself and records itself, so the change it made is one undo away, and
 * it says what it did. Undo and redo say what they stepped over.
 **/
BOOST_AUTO_TEST_CASE(an_operation_applies_and_records_itself) {
    const Scratch scratch("records");
    v3d::editor::document::Document edited = document(scratch.path());
    BOOST_CHECK(!edited.dirty());

    const v3d::editor::document::Outcome made = edited.createPrimitive(v3d::editor::document::Document::Primitive::Cube);
    BOOST_CHECK(made.has_value());
    BOOST_CHECK(undoable(made));
    BOOST_CHECK_EQUAL(said(made), "created a cube - 1 item");
    BOOST_CHECK_EQUAL(edited.scene()->count(), 1U);
    BOOST_CHECK_EQUAL(edited.scene()->items()[0]->name(), "Cube");
    BOOST_CHECK_EQUAL(edited.history()->undoDepth(), 1U);
    BOOST_CHECK(edited.dirty());

    // an undo is not itself undone, and a redo is
    const v3d::editor::document::Outcome undone = edited.undo();
    BOOST_CHECK(undone.has_value());
    BOOST_CHECK(!undoable(undone));
    BOOST_CHECK_EQUAL(said(undone), "undo create cube");
    BOOST_CHECK_EQUAL(edited.scene()->count(), 0U);
    BOOST_CHECK(!edited.dirty());

    const v3d::editor::document::Outcome redone = edited.redo();
    BOOST_CHECK(redone.has_value());
    BOOST_CHECK(undoable(redone));
    BOOST_CHECK_EQUAL(edited.scene()->count(), 1U);
    const v3d::editor::document::Outcome nothing = edited.redo();
    BOOST_CHECK(!nothing.has_value());
    BOOST_CHECK(!undoable(nothing));
}

/**
 * Hide takes items out of the views, show all brings every one back, and each is one change. An
 * isolation shows the items and what is above them, leaves what is beneath them as it is, and
 * hides the rest. None of them touches where an item is rendered.
 **/
BOOST_AUTO_TEST_CASE(items_are_hidden_shown_and_isolated) {
    const Scratch scratch("shown");
    v3d::editor::document::Document edited = document(scratch.path());
    const boost::shared_ptr<v3d::editor::scene::Scene> scene = edited.scene();
    for (int made = 0; made < 4; made++) {
        std::ignore = edited.createPrimitive(v3d::editor::document::Document::Primitive::Cube);
    }
    const v3d::editor::scene::Items items = scene->items();
    // the first holds the second, which holds the third. The fourth stands alone
    scene->parent(items[1]->id(), items[0]->id());
    scene->parent(items[2]->id(), items[1]->id());
    const std::size_t depth = edited.history()->undoDepth();

    const v3d::editor::document::Outcome hid = edited.hide({ items[3] });
    BOOST_CHECK(hid.has_value());
    BOOST_CHECK(undoable(hid));
    BOOST_CHECK(!items[3]->shown().views);
    BOOST_CHECK(items[3]->shown().renders);
    BOOST_CHECK(!edited.hide({ items[3] }).has_value());
    BOOST_CHECK(edited.showAll().has_value());
    BOOST_CHECK(items[3]->shown().views);
    BOOST_CHECK(!edited.showAll().has_value());
    BOOST_CHECK_EQUAL(edited.history()->undoDepth(), depth + 2);

    items[2]->shown({ .views = false, .renders = true });
    BOOST_CHECK(edited.isolate({ items[1] }).has_value());
    BOOST_CHECK(items[0]->shown().views);
    BOOST_CHECK(items[1]->shown().views);
    BOOST_CHECK(!items[2]->shown().views);
    BOOST_CHECK(!items[3]->shown().views);
    BOOST_CHECK(!edited.isolate({}).has_value());

    std::ignore = edited.undo();
    BOOST_CHECK(items[3]->shown().views);
    BOOST_CHECK(edited.show({ items[2] }).has_value());
    BOOST_CHECK(items[2]->shown().views);
}

/**
 * A curve is made at the origin, of the type asked for, as one change.
 **/
BOOST_AUTO_TEST_CASE(a_curve_is_created_as_one_change) {
    const Scratch scratch("curve");
    v3d::editor::document::Document edited = document(scratch.path());
    const v3d::editor::document::Outcome made = edited.createCurve(v3d::editor::scene::item::CurveType::Nurbs);
    BOOST_CHECK(made.has_value());
    BOOST_CHECK_EQUAL(said(made), "created a NURBS curve - 1 item");
    BOOST_REQUIRE_EQUAL(edited.scene()->count(), 1U);
    // a new item is named for its kind, each word begun in capitals
    BOOST_CHECK_EQUAL(edited.scene()->items()[0]->name(), "NURBS Curve");
    const boost::shared_ptr<v3d::editor::scene::item::Curve> curve = v3d::editor::scene::item::as<v3d::editor::scene::item::Curve>(edited.scene()->items()[0]);
    BOOST_REQUIRE(curve);
    BOOST_REQUIRE_EQUAL(curve->geometry()->size(), 1U);
    BOOST_CHECK(std::holds_alternative<v3d::curve::Nurbs>(curve->geometry()->curve(0).shape));
    BOOST_CHECK(!curve->style().renders);

    BOOST_CHECK(edited.undo().has_value());
    BOOST_CHECK_EQUAL(edited.scene()->count(), 0U);
}

/**
 * An operation that cannot run changes nothing, records nothing, and says why.
 **/
BOOST_AUTO_TEST_CASE(an_operation_that_cannot_run_says_why) {
    const Scratch scratch("refuses");
    v3d::editor::document::Document edited = document(scratch.path());

    const v3d::editor::document::Outcome grouped = edited.group({});
    BOOST_CHECK(!grouped.has_value());
    BOOST_CHECK(!said(grouped).empty());

    const v3d::editor::document::Outcome split = edited.splitEdges();
    BOOST_CHECK(!split.has_value());
    BOOST_CHECK_EQUAL(said(split), "split edge: no edge is selected");

    BOOST_CHECK(!edited.undo().has_value());
    BOOST_CHECK_EQUAL(said(edited.undo()), "nothing to undo");
    BOOST_CHECK_EQUAL(edited.history()->undoDepth(), 0U);
    BOOST_CHECK(!edited.dirty());
}

/**
 * A project that was never saved has no directory yet. Exporting it still writes the RIB file,
 * into the project's directory.
 **/
BOOST_AUTO_TEST_CASE(an_export_before_the_first_save_makes_the_project_directory) {
    const Scratch scratch("export");
    v3d::editor::document::Document edited = document(scratch.path() / "project");
    std::ignore = edited.createPrimitive(v3d::editor::document::Document::Primitive::Cube);
    const boost::filesystem::path file = edited.project()->directory() / "export.rib";

    const v3d::editor::document::Outcome exported =
        edited.exportRib(file, v3d::type::camera::Profile("Perspective"), (edited.project()->directory() / "export.png").generic_string());

    BOOST_CHECK(exported.has_value());
    BOOST_CHECK(boost::filesystem::exists(file));
}

/**
 * The items an operation acts on are its arguments, not what is selected. Settings the
 * document already has are no change.
 **/
BOOST_AUTO_TEST_CASE(an_operation_acts_on_what_it_is_given) {
    const Scratch scratch("arguments");
    v3d::editor::document::Document edited = document(scratch.path());
    const v3d::type::camera::Profile at("Perspective");
    std::ignore = edited.createCamera(at, v3d::editor::scene::item::Camera::Projection::Perspective);
    std::ignore = edited.createPrimitive(v3d::editor::document::Document::Primitive::Plane);
    const v3d::editor::scene::Items items = edited.scene()->items();
    BOOST_REQUIRE_EQUAL(items.size(), 2U);

    // nothing is selected, and the group still gathers the two items it was given
    BOOST_CHECK(edited.group(items).has_value());
    BOOST_CHECK_EQUAL(edited.scene()->count(), 3U);

    const v3d::editor::document::Outcome keyed = edited.key({ items.front() }, 12);
    BOOST_CHECK(keyed.has_value());
    BOOST_CHECK_EQUAL(said(keyed), "set a key at frame 12");

    BOOST_CHECK(!edited.settings(edited.scene()->renderSettings()).has_value());
    v3d::editor::scene::RenderSettings changed = edited.scene()->renderSettings();
    changed.samples += 1;
    BOOST_CHECK(edited.settings(changed).has_value());
    BOOST_CHECK(edited.scene()->renderSettings() == changed);
    std::ignore = edited.undo();
    BOOST_CHECK(!(edited.scene()->renderSettings() == changed));
}

/**
 * A save marks the document saved. Opening a project clears the history, so what came before it
 * cannot be undone, and the document opened counts as saved.
 **/
BOOST_AUTO_TEST_CASE(saving_and_opening_set_the_saved_position) {
    const Scratch scratch("saves");
    v3d::editor::document::Document edited = document(scratch.path());
    std::ignore = edited.createPrimitive(v3d::editor::document::Document::Primitive::Cone);
    BOOST_REQUIRE(edited.save().has_value());
    BOOST_CHECK(!edited.dirty());

    std::ignore = edited.createPrimitive(v3d::editor::document::Document::Primitive::Cube);
    BOOST_CHECK(edited.dirty());
    BOOST_REQUIRE(edited.open(edited.project()->directory() / v3d::editor::store::Project::MANIFEST).has_value());
    BOOST_CHECK(!edited.dirty());
    BOOST_CHECK_EQUAL(edited.scene()->count(), 1U);
    BOOST_CHECK(!edited.undo().has_value());
}

/**
 * A project that cannot be opened says why, naming its manifest, and leaves the document as it
 * was.
 **/
BOOST_AUTO_TEST_CASE(a_failed_open_says_why) {
    const Scratch scratch("unopened");
    v3d::editor::document::Document edited = document(scratch.path());
    std::ignore = edited.createPrimitive(v3d::editor::document::Document::Primitive::Cone);

    const boost::filesystem::path manifest = scratch.path() / "elsewhere" / v3d::editor::store::Project::MANIFEST;
    const std::expected<void, v3d::type::Failure> opened = edited.open(manifest);
    BOOST_REQUIRE(!opened.has_value());
    BOOST_CHECK_EQUAL(opened.error().reason, "No project manifest to read at " + manifest.string());
    BOOST_CHECK(edited.dirty());
    BOOST_CHECK_EQUAL(edited.scene()->count(), 1U);
    BOOST_CHECK(edited.undo().has_value());
}

/**
 * An autosave runs once a minute while the document has changes, and none runs while it has
 * none. Recovering it leaves the document dirty, because the project does not hold it.
 **/
BOOST_AUTO_TEST_CASE(a_dirty_document_autosaves_on_the_interval) {
    const Scratch scratch("autosaves");
    v3d::editor::document::Document edited = document(scratch.path());

    edited.tick(v3d::editor::document::Document::autosaveInterval);
    BOOST_CHECK(!edited.recoverable());

    std::ignore = edited.createPrimitive(v3d::editor::document::Document::Primitive::Cylinder);
    edited.tick(v3d::editor::document::Document::autosaveInterval - 1);
    BOOST_CHECK(!edited.recoverable());
    edited.tick(1);
    BOOST_CHECK(edited.recoverable());

    v3d::editor::document::Document reopened = document(scratch.path());
    BOOST_REQUIRE(reopened.recover().has_value());
    BOOST_CHECK_EQUAL(reopened.scene()->count(), 1U);
    BOOST_CHECK(reopened.dirty());
}

/**
 * Going to a frame holds it within the timeline's range.
 **/
BOOST_AUTO_TEST_CASE(going_to_a_frame_holds_it_in_the_range) {
    const Scratch scratch("frames");
    v3d::editor::document::Document edited = document(scratch.path());
    edited.goTo(500);
    BOOST_CHECK_EQUAL(edited.scene()->timeline().frame, v3d::editor::scene::Timeline::DEFAULT_END);
    edited.goTo(-3);
    BOOST_CHECK_EQUAL(edited.scene()->timeline().frame, 1);
    // a frame is not a change to the document
    BOOST_CHECK(!edited.dirty());
}

/**
 * Auto key is turned on and off as a change to the document, which undo takes back. Asking for
 * it as it is changes nothing.
 **/
BOOST_AUTO_TEST_CASE(auto_key_is_a_change) {
    const Scratch scratch("auto_key");
    v3d::editor::document::Document edited = document(scratch.path());
    BOOST_CHECK(!edited.scene()->timeline().autoKey);

    const v3d::editor::document::Outcome on = edited.autoKey(true);
    BOOST_CHECK(on.has_value());
    BOOST_CHECK(undoable(on));
    BOOST_CHECK_EQUAL(said(on), "turned auto key on");
    BOOST_CHECK(edited.scene()->timeline().autoKey);
    BOOST_CHECK(edited.dirty());

    const v3d::editor::document::Outcome again = edited.autoKey(true);
    BOOST_CHECK(!again.has_value());
    BOOST_CHECK_EQUAL(edited.history()->undoDepth(), 1U);

    std::ignore = edited.undo();
    BOOST_CHECK(!edited.scene()->timeline().autoKey);
}

/**
 * A new parent, what renders and the unit of length are each one change, said and undone, and
 * one that changes nothing is refused.
 **/
BOOST_AUTO_TEST_CASE(the_properties_are_operations) {
    const Scratch scratch("properties");
    v3d::editor::document::Document edited = document(scratch.path());
    std::ignore = edited.createPrimitive(v3d::editor::document::Document::Primitive::Cube);
    std::ignore = edited.createPrimitive(v3d::editor::document::Document::Primitive::Plane);
    const boost::shared_ptr<v3d::editor::scene::item::Item> cube = edited.scene()->named("Cube");
    const boost::shared_ptr<v3d::editor::scene::item::Item> plane = edited.scene()->named("Plane");
    BOOST_REQUIRE(cube && plane);
    const std::size_t depth = edited.history()->undoDepth();

    const v3d::editor::document::Outcome moved = edited.reparent(plane, cube);
    BOOST_CHECK(undoable(moved));
    BOOST_CHECK_EQUAL(said(moved), "put Plane beneath Cube");
    BOOST_CHECK(edited.scene()->parent(plane->id()) == cube);
    BOOST_CHECK(!edited.reparent(plane, cube).has_value());
    BOOST_CHECK(!edited.reparent(cube, plane).has_value());
    BOOST_CHECK_EQUAL(said(edited.reparent(plane, nullptr)), "took Plane from its parent");

    BOOST_CHECK_EQUAL(said(edited.renders({ cube }, false)), "left out 1 item of renders");
    BOOST_CHECK(!cube->shown().renders);
    BOOST_CHECK(cube->shown().views);
    BOOST_CHECK(!edited.renders({ cube }, false).has_value());

    BOOST_CHECK_EQUAL(said(edited.units(v3d::editor::scene::Length::Foot)), "set the unit of length to Feet");
    BOOST_CHECK(edited.scene()->length() == v3d::editor::scene::Length::Foot);
    BOOST_CHECK(!edited.units(v3d::editor::scene::Length::Foot).has_value());
    BOOST_CHECK_EQUAL(edited.history()->undoDepth(), depth + 4);

    std::ignore = edited.undo();
    BOOST_CHECK(edited.scene()->length() != v3d::editor::scene::Length::Foot);
}

/**
 * The rate and range are set as one change, and one that cannot be a timeline is refused. A frame
 * the range still holds stays where it is.
 **/
BOOST_AUTO_TEST_CASE(the_range_is_a_change) {
    const Scratch scratch("timing");
    v3d::editor::document::Document edited = document(scratch.path());
    edited.goTo(30);

    const v3d::editor::document::Outcome set = edited.timing(30.0F, 10, 50);
    BOOST_CHECK(set.has_value());
    BOOST_CHECK(undoable(set));
    BOOST_CHECK_EQUAL(said(set), "set frames 10 to 50");
    BOOST_CHECK_EQUAL(edited.scene()->timeline().rate, 30.0F);
    BOOST_CHECK_EQUAL(edited.scene()->timeline().frame, 30);

    BOOST_CHECK(!edited.timing(30.0F, 10, 50).has_value());
    BOOST_CHECK(!edited.timing(30.0F, 50, 10).has_value());
    BOOST_CHECK(!edited.timing(0.0F, 1, 10).has_value());
    BOOST_CHECK_EQUAL(edited.history()->undoDepth(), 1U);

    std::ignore = edited.undo();
    BOOST_CHECK_EQUAL(edited.scene()->timeline().end, v3d::editor::scene::Timeline::DEFAULT_END);
}

/**
 * Keys are moved and deleted as one change each, and with nothing to act on nothing changes.
 **/
BOOST_AUTO_TEST_CASE(keys_are_moved_and_deleted) {
    const Scratch scratch("keys");
    v3d::editor::document::Document edited = document(scratch.path());
    std::ignore = edited.createPrimitive(v3d::editor::document::Document::Primitive::Cube);
    const unsigned int cube = edited.scene()->items()[0]->id();
    std::ignore = edited.key(edited.scene()->items(), 5);

    const v3d::editor::document::Outcome moved = edited.moveKeys({ { .item = cube, .frame = 5.0F } }, -2);
    BOOST_CHECK(moved.has_value());
    BOOST_CHECK_EQUAL(said(moved), "moved 1 key 2 frames earlier");
    BOOST_CHECK(edited.scene()->keyedFrames(edited.scene()->items()) == std::vector<float>({ 3.0F }));
    BOOST_CHECK(!edited.moveKeys({ { .item = cube, .frame = 3.0F } }, 0).has_value());
    BOOST_CHECK(!edited.moveKeys({ { .item = cube, .frame = 9.0F } }, 1).has_value());

    const v3d::editor::document::Outcome deleted = edited.deleteKeys({ { .item = cube, .frame = 3.0F } });
    BOOST_CHECK(deleted.has_value());
    BOOST_CHECK(undoable(deleted));
    BOOST_CHECK(edited.scene()->curves(cube).empty());
    BOOST_CHECK(!edited.deleteKeys({}).has_value());

    std::ignore = edited.undo();
    BOOST_CHECK(edited.scene()->keyedFrames(edited.scene()->items()) == std::vector<float>({ 3.0F }));
}

/**
 * A curve is reshaped as one change, and a curve the same as the one there changes nothing.
 **/
BOOST_AUTO_TEST_CASE(a_curve_is_reshaped) {
    const Scratch scratch("reshape");
    v3d::editor::document::Document edited = document(scratch.path());
    std::ignore = edited.createPrimitive(v3d::editor::document::Document::Primitive::Cube);
    const unsigned int cube = edited.scene()->items()[0]->id();
    std::ignore = edited.key(edited.scene()->items(), 5);
    v3d::animation::Curve curve = edited.scene()->curves(cube).at("translation.y");
    curve.set(5.0F, 2.0F);

    const v3d::editor::document::Outcome reshaped = edited.reshape(cube, "translation.y", curve);
    BOOST_CHECK(reshaped.has_value());
    BOOST_CHECK(undoable(reshaped));
    BOOST_CHECK_EQUAL(said(reshaped), "edited translation.y");
    BOOST_CHECK(!edited.reshape(cube, "translation.y", curve).has_value());

    std::ignore = edited.undo();
    BOOST_CHECK_EQUAL(edited.scene()->curves(cube).at("translation.y").keys()[0].value, 0.0F);
}

/**
 * A glTF file comes in as one change: its nodes become items with their hierarchy, its
 * triangles are joined back into quads, and its keys become curves. Undo takes every item out,
 * and redo brings back the items with their parents and curves.
 **/
BOOST_AUTO_TEST_CASE(a_gltf_file_imports_as_one_change) {
    const Scratch scratch("import");
    v3d::editor::document::Document edited = document(scratch.path());

    const v3d::editor::document::Outcome imported = edited.importScene(boost::filesystem::path(V3D_INTERCHANGE_DATA) / "scene.glb");
    BOOST_REQUIRE_MESSAGE(imported.has_value(), said(imported));
    BOOST_CHECK_EQUAL(said(imported), "imported 4 items from scene.glb");
    BOOST_CHECK_EQUAL(edited.history()->undoDepth(), 1U);

    const auto check = [&edited]() {
        const boost::shared_ptr<v3d::editor::scene::Scene>& scene = edited.scene();
        BOOST_REQUIRE_EQUAL(scene->count(), 4U);
        boost::shared_ptr<v3d::editor::scene::item::Mesh> box;
        for (const boost::shared_ptr<v3d::editor::scene::item::Item>& item : scene->items()) {
            if (item->kind() == v3d::editor::scene::item::Item::Kind::Mesh) {
                box = v3d::editor::scene::item::as<v3d::editor::scene::item::Mesh>(item);
            }
        }
        BOOST_REQUIRE(box);
        BOOST_CHECK_EQUAL(box->geometry()->faceCount(), 6U);
        const boost::shared_ptr<v3d::editor::scene::item::Item> rig = scene->parent(box->id());
        BOOST_REQUIRE(rig);
        BOOST_CHECK(rig->kind() == v3d::editor::scene::item::Item::Kind::Group);
        BOOST_CHECK(rig->selected());
        BOOST_CHECK_EQUAL(scene->curves(box->id()).count("translation.x"), 1U);
    };
    check();

    BOOST_CHECK(edited.undo().has_value());
    BOOST_CHECK_EQUAL(edited.scene()->count(), 0U);
    BOOST_CHECK(edited.redo().has_value());
    check();
}

/**
 * A USD stage comes in the same way. Blender writes each object as a prim with its data
 * beneath it, so the box is a group holding a mesh of six quads. The stage's z up is turned to
 * y up at its top.
 **/
BOOST_AUTO_TEST_CASE(a_usd_stage_imports_as_one_change) {
    const Scratch scratch("usd");
    v3d::editor::document::Document edited = document(scratch.path());

    const v3d::editor::document::Outcome imported = edited.importScene(boost::filesystem::path(V3D_INTERCHANGE_DATA) / "scene.usda");
    BOOST_REQUIRE_MESSAGE(imported.has_value(), said(imported));
    BOOST_CHECK_EQUAL(said(imported), "imported 8 items from scene.usda");

    const boost::shared_ptr<v3d::editor::scene::Scene>& scene = edited.scene();
    boost::shared_ptr<v3d::editor::scene::item::Mesh> box;
    for (const boost::shared_ptr<v3d::editor::scene::item::Item>& item : scene->items()) {
        if (item->kind() == v3d::editor::scene::item::Item::Kind::Mesh) {
            box = v3d::editor::scene::item::as<v3d::editor::scene::item::Mesh>(item);
        }
    }
    BOOST_REQUIRE(box);
    BOOST_CHECK_EQUAL(box->geometry()->faceCount(), 6U);
    const boost::shared_ptr<v3d::editor::scene::item::Item> holder = scene->parent(box->id());
    BOOST_REQUIRE(holder);
    BOOST_CHECK_EQUAL(scene->curves(holder->id()).count("translation.x"), 1U);
    BOOST_CHECK(edited.undo().has_value());
    BOOST_CHECK_EQUAL(scene->count(), 0U);
}

/**
 * A file that is neither glTF nor USD, or cannot be read, is refused and changes nothing.
 **/
BOOST_AUTO_TEST_CASE(an_import_that_cannot_be_read_changes_nothing) {
    const Scratch scratch("refused");
    v3d::editor::document::Document edited = document(scratch.path());

    const v3d::editor::document::Outcome wrong = edited.importScene(boost::filesystem::path(V3D_INTERCHANGE_DATA) / "make_scene_fixture.py");
    const v3d::editor::document::Outcome missing = edited.importScene(boost::filesystem::path(V3D_INTERCHANGE_DATA) / "missing.glb");

    BOOST_CHECK(!wrong.has_value());
    BOOST_CHECK_NE(said(wrong).find("neither glTF nor USD"), std::string::npos);
    BOOST_CHECK(!missing.has_value());
    BOOST_CHECK_NE(said(missing).find("missing.glb"), std::string::npos);
    BOOST_CHECK_EQUAL(edited.scene()->count(), 0U);
    BOOST_CHECK_EQUAL(edited.history()->undoDepth(), 0U);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
