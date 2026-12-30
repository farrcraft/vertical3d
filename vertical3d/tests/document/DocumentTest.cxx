/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Curve.h>
#include <api/brep/BRep.h>
#include <api/brep/HalfEdge.h>
#include <api/brep/Index.h>
#include <api/brep/Primitives.h>
#include <api/brep/Topology.h>
#include <api/curve/Curve.h>
#include <api/curve/Curves.h>
#include <api/curve/Nurbs.h>
#include <api/interchange/gltf/Gltf.h>
#include <api/interchange/Imported.h>
#include <api/interchange/Mesh.h>
#include <api/interchange/usd/Usd.h>
#include <api/log/Logger.h>
#include <api/material/Id.h>
#include <api/material/Material.h>
#include <api/type/Failure.h>
#include <api/type/camera/Profile.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/document/Outcome.h>
#include <vertical3d/src/scene/deform/Stack.h>
#include <vertical3d/src/scene/item/Camera.h>
#include <vertical3d/src/scene/item/Components.h>
#include <vertical3d/src/scene/item/CreateItem.h>
#include <vertical3d/src/scene/item/Curve.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/RenderSettings.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/scene/Timeline.h>
#include <vertical3d/src/scene/Units.h>
#include <vertical3d/src/store/Project.h>
#include <vertical3d/tests/support/Deformers.h>
#include <vertical3d/tests/support/Figures.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <fstream>
#include <functional>
#include <ios>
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
 * Write a glTF file of one square mesh, which two nodes each place, with its buffer beside it.
 * @return the file
 **/
boost::filesystem::path twoNodesOneMesh(const boost::filesystem::path& directory) {
    boost::filesystem::create_directories(directory);
    // two triangles of a square, then its four corners
    const std::array<std::uint16_t, 6> indices{ 0, 1, 2, 0, 2, 3 };
    const std::array<float, 12> points{ 0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 1.0F, 1.0F, 0.0F, 0.0F, 1.0F, 0.0F };
    std::ofstream buffer((directory / "square.bin").string(), std::ios::binary);
    buffer.write(reinterpret_cast<const char*>(indices.data()), sizeof(indices));
    buffer.write(reinterpret_cast<const char*>(points.data()), sizeof(points));
    buffer.close();
    const boost::filesystem::path file = directory / "shared.gltf";
    std::ofstream(file.string()) << R"({
  "asset": { "version": "2.0" },
  "scene": 0,
  "scenes": [ { "nodes": [ 0, 1 ] } ],
  "nodes": [ { "name": "Left", "mesh": 0 }, { "name": "Right", "mesh": 0, "translation": [ 2.0, 0.0, 0.0 ] } ],
  "meshes": [ { "name": "Square", "primitives": [ { "attributes": { "POSITION": 1 }, "indices": 0 } ] } ],
  "buffers": [ { "uri": "square.bin", "byteLength": 60 } ],
  "bufferViews": [ { "buffer": 0, "byteOffset": 0, "byteLength": 12 }, { "buffer": 0, "byteOffset": 12, "byteLength": 48 } ],
  "accessors": [
    { "bufferView": 0, "componentType": 5123, "count": 6, "type": "SCALAR" },
    { "bufferView": 1, "componentType": 5126, "count": 4, "type": "VEC3", "min": [ 0.0, 0.0, 0.0 ], "max": [ 1.0, 1.0, 0.0 ] }
  ]
})";
    return file;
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
 * A joint that slots stand on cannot leave for no figure or a group, and the refusal names the
 * slots. Within its figure it can move.
 **/
BOOST_AUTO_TEST_CASE(a_joint_with_slots_does_not_leave_its_figure) {
    const Scratch scratch("figure");
    v3d::editor::document::Document edited = document(scratch.path());
    const v3d::editor::test::Puppet puppet(edited.scene());
    const std::size_t depth = edited.history()->undoDepth();
    const v3d::editor::document::Outcome out = edited.reparent(puppet.body, nullptr);
    BOOST_REQUIRE(!out.has_value());
    BOOST_CHECK_EQUAL(out.error().reason, "parent: body cannot leave its figure, since arm, body use it or a joint beneath it");
    const v3d::editor::document::Outcome grouped = edited.group({ puppet.arm });
    BOOST_REQUIRE(!grouped.has_value());
    BOOST_CHECK_EQUAL(grouped.error().reason, "group: arm cannot leave its figure, since arm uses it or a joint beneath it");
    BOOST_CHECK_EQUAL(edited.history()->undoDepth(), depth);
    BOOST_CHECK(edited.scene()->parent(puppet.arm->id()) == puppet.body);
    BOOST_CHECK(edited.reparent(puppet.arm, puppet.figure).has_value());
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
 * A USD stage comes in the same way. Blender writes each object as a prim with its data as its
 * only child, beneath a root of its own. The root is left out and each object is one item, so
 * the box is a keyed mesh of six quads beneath the rig. The stage's z up is turned to y up at
 * its top.
 **/
BOOST_AUTO_TEST_CASE(a_usd_stage_imports_as_one_change) {
    const Scratch scratch("usd");
    v3d::editor::document::Document edited = document(scratch.path());

    const v3d::editor::document::Outcome imported = edited.importScene(boost::filesystem::path(V3D_INTERCHANGE_DATA) / "scene.usda");
    BOOST_REQUIRE_MESSAGE(imported.has_value(), said(imported));
    BOOST_CHECK_EQUAL(said(imported), "imported 4 items from scene.usda");

    const boost::shared_ptr<v3d::editor::scene::Scene>& scene = edited.scene();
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
    BOOST_CHECK_EQUAL(rig->name(), "Rig");
    BOOST_CHECK_EQUAL(scene->curves(box->id()).count("translation.x"), 1U);
    BOOST_CHECK(edited.undo().has_value());
    BOOST_CHECK_EQUAL(scene->count(), 0U);
}

/**
 * A stage whose mesh is bound to a material written in OSL imports the mesh, and its outcome
 * counts the surface it left out. The scope that holds the material is no item.
 **/
BOOST_AUTO_TEST_CASE(a_usd_stage_says_it_left_its_materials_out) {
    const Scratch scratch("materials");
    v3d::editor::document::Document edited = document(scratch.path());

    const v3d::editor::document::Outcome imported = edited.importScene(boost::filesystem::path(V3D_INTERCHANGE_DATA) / "osl_material.usda");
    BOOST_REQUIRE_MESSAGE(imported.has_value(), said(imported));
    BOOST_CHECK_EQUAL(said(imported), "imported 1 item and 1 material from osl_material.usda - 1 thing left out, which the log lists");
}

/**
 * A scene exports as glTF or as USD by the file's extension, into a project directory not yet
 * made, and changes nothing in the document. Each file imports back as the same four items, the
 * box a keyed mesh of six quads beneath the rig.
 **/
BOOST_AUTO_TEST_CASE(a_scene_exports_as_gltf_and_usd) {
    const Scratch scratch("export_scene");
    v3d::editor::document::Document edited = document(scratch.path() / "project");
    BOOST_REQUIRE(edited.importScene(boost::filesystem::path(V3D_INTERCHANGE_DATA) / "scene.glb").has_value());
    const std::size_t depth = edited.history()->undoDepth();

    for (const char* const name : { "scene.glb", "scene.gltf", "scene.usda", "scene.usdc" }) {
        BOOST_TEST_CONTEXT(name) {
            const boost::filesystem::path file = edited.project()->directory() / "exports" / name;
            const v3d::editor::document::Outcome exported = edited.exportScene(file);
            BOOST_REQUIRE_MESSAGE(exported.has_value(), said(exported));
            BOOST_CHECK_EQUAL(said(exported), std::string("exported 4 items to ") + name);
            BOOST_CHECK(!exported->undoable);
            BOOST_CHECK(boost::filesystem::exists(file));

            v3d::editor::document::Document read = document(scratch.path() / "read");
            const v3d::editor::document::Outcome imported = read.importScene(file);
            BOOST_REQUIRE_MESSAGE(imported.has_value(), said(imported));
            BOOST_CHECK_EQUAL(said(imported), std::string("imported 4 items from ") + name);
            boost::shared_ptr<v3d::editor::scene::item::Mesh> box;
            for (const boost::shared_ptr<v3d::editor::scene::item::Item>& item : read.scene()->items()) {
                if (item->kind() == v3d::editor::scene::item::Item::Kind::Mesh) {
                    box = v3d::editor::scene::item::as<v3d::editor::scene::item::Mesh>(item);
                }
            }
            BOOST_REQUIRE(box);
            BOOST_CHECK_EQUAL(box->geometry()->faceCount(), 6U);
            const boost::shared_ptr<v3d::editor::scene::item::Item> rig = read.scene()->parent(box->id());
            BOOST_REQUIRE(rig);
            BOOST_CHECK_EQUAL(rig->name(), "Rig");
            BOOST_CHECK_EQUAL(read.scene()->curves(box->id()).count("translation.x"), 1U);
        }
    }
    BOOST_CHECK_EQUAL(edited.history()->undoDepth(), depth);
}

/**
 * What a file cannot hold is counted in what the export says: glTF holds no curves, so a curve
 * item is left out of it. A file that is neither glTF nor USD is refused, and nothing is written.
 **/
BOOST_AUTO_TEST_CASE(an_export_counts_what_it_left_out) {
    const Scratch scratch("export_notes");
    v3d::editor::document::Document edited = document(scratch.path());
    BOOST_REQUIRE(edited.createCurve(v3d::editor::scene::item::CurveType::Nurbs).has_value());

    const v3d::editor::document::Outcome exported = edited.exportScene(scratch.path() / "curve.glb");
    BOOST_REQUIRE_MESSAGE(exported.has_value(), said(exported));
    BOOST_CHECK_EQUAL(said(exported), "exported 1 item to curve.glb - 1 thing left out, which the log lists");

    const v3d::editor::document::Outcome wrong = edited.exportScene(scratch.path() / "curve.obj");
    BOOST_REQUIRE(!wrong.has_value());
    BOOST_CHECK_EQUAL(said(wrong), "export: curve.obj is neither glTF nor USD");
    BOOST_CHECK(!boost::filesystem::exists(scratch.path() / "curve.obj"));
}

/**
 * An export says how many deformers it baked, and fits a moving one with targets in glTF and keys
 * the points in USD. It changes nothing in the document.
 **/
BOOST_AUTO_TEST_CASE(an_export_bakes_a_deformer_as_its_format_can_hold_it) {
    const Scratch scratch("export_deformed");
    v3d::editor::document::Document edited = document(scratch.path());
    BOOST_REQUIRE(edited.createPrimitive(v3d::editor::document::Document::Primitive::Cube).has_value());
    const auto cube = v3d::editor::scene::item::as<v3d::editor::scene::item::Mesh>(edited.scene()->items().front());
    BOOST_REQUIRE(cube);
    BOOST_REQUIRE(edited.scene()->deformers(cube->id(), v3d::editor::test::offset(40, 0.0F)));
    v3d::animation::Curve curve;
    curve.set(1.0F, 0.0F);
    curve.set(11.0F, 1.0F);
    BOOST_REQUIRE(edited.scene()->curve(cube->id(), v3d::editor::scene::deform::Stack::path(40, "x"), curve));
    const std::size_t depth = edited.history()->undoDepth();
    const v3d::editor::scene::Scene::Revision before = edited.scene()->revision();

    for (const char* const name : { "deformed.glb", "deformed.usda" }) {
        const v3d::editor::document::Outcome exported = edited.exportScene(scratch.path() / name);
        BOOST_REQUIRE_MESSAGE(exported.has_value(), said(exported));
        BOOST_CHECK_EQUAL(said(exported), std::string("exported 1 item to ") + name + " - 1 deformer baked, which the log lists");
    }
    const v3d::interchange::Read gltf = v3d::interchange::gltf::read((scratch.path() / "deformed.glb").string(), {});
    BOOST_REQUIRE(gltf.has_value());
    BOOST_CHECK_EQUAL(gltf->scene.meshes.at(0).targets.size(), 1U);
    const v3d::interchange::Read usd = v3d::interchange::usd::read((scratch.path() / "deformed.usda").string(), {});
    BOOST_REQUIRE(usd.has_value());
    BOOST_CHECK_EQUAL(usd->scene.meshes.at(0).pointKeys.size(), 11U);
    BOOST_CHECK_EQUAL(edited.history()->undoDepth(), depth);
    BOOST_CHECK(edited.scene()->revision() == before);
}

/**
 * Blender's shape keys import as blend shapes, and export to each format with nothing baked or left
 * out. One undo takes the import out.
 **/
BOOST_AUTO_TEST_CASE(blend_shapes_import_and_export_whole) {
    const Scratch scratch("shapes");
    v3d::editor::document::Document edited = document(scratch.path());
    const v3d::editor::document::Outcome imported = edited.importScene(boost::filesystem::path(V3D_INTERCHANGE_DATA) / "shapes.glb");
    BOOST_REQUIRE_MESSAGE(imported.has_value(), said(imported));
    BOOST_CHECK_EQUAL(said(imported), "imported 2 items from shapes.glb");
    const auto face = v3d::editor::scene::item::as<v3d::editor::scene::item::Mesh>(edited.scene()->named("Face"));
    BOOST_REQUIRE(face);
    BOOST_CHECK_EQUAL(face->deformers().deformers().size(), 2U);

    for (const char* const name : { "again.glb", "again.usda" }) {
        const v3d::editor::document::Outcome exported = edited.exportScene(scratch.path() / name);
        BOOST_REQUIRE_MESSAGE(exported.has_value(), said(exported));
        BOOST_CHECK_EQUAL(said(exported), std::string("exported 2 items to ") + name);
    }
    BOOST_CHECK(edited.undo().has_value());
    BOOST_CHECK_EQUAL(edited.scene()->count(), 0U);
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

/**
 * A glTF mesh that two nodes place imports as two items that show one geometry. An edit of it
 * through one item changes what both show, and one undo puts both back.
 **/
BOOST_AUTO_TEST_CASE(a_mesh_on_two_nodes_imports_and_edits_as_one) {
    const Scratch scratch("shared");
    v3d::editor::document::Document edited = document(scratch.path() / "project");
    const v3d::editor::document::Outcome imported = edited.importScene(twoNodesOneMesh(scratch.path() / "file"));
    BOOST_REQUIRE_MESSAGE(imported.has_value(), said(imported));
    const boost::shared_ptr<v3d::editor::scene::Scene>& scene = edited.scene();
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> left = v3d::editor::scene::item::as<v3d::editor::scene::item::Mesh>(scene->named("Left"));
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> right = v3d::editor::scene::item::as<v3d::editor::scene::item::Mesh>(scene->named("Right"));
    BOOST_REQUIRE(left && right);
    BOOST_REQUIRE(left->geometry() == right->geometry());
    BOOST_CHECK_EQUAL(scene->sharing(left->geometry().get()).size(), 2U);
    BOOST_REQUIRE_EQUAL(left->geometry()->vertexCount(), 4U);

    // only the left item is selected, with one of its edges
    scene->deselect();
    left->selected(true);
    scene->components().select(left->id(), v3d::editor::scene::item::Component::Edge, 0, true);
    const std::uint64_t rightBefore = right->revision();
    BOOST_REQUIRE(edited.splitEdges().has_value());
    BOOST_CHECK_EQUAL(left->geometry()->vertexCount(), 5U);
    BOOST_CHECK_EQUAL(right->geometry()->vertexCount(), 5U);
    BOOST_CHECK_GT(right->revision(), rightBefore);

    BOOST_REQUIRE(edited.undo().has_value());
    BOOST_CHECK(left->geometry() == right->geometry());
    BOOST_CHECK_EQUAL(left->geometry()->vertexCount(), 4U);
    BOOST_CHECK_EQUAL(right->geometry()->vertexCount(), 4U);
}

/**
 * A glTF mesh that two nodes place saves as one geometry, and opens as two items that share it,
 * so an edit through one still changes both.
 **/
BOOST_AUTO_TEST_CASE(a_shared_mesh_saves_and_opens_shared) {
    const Scratch scratch("shared_saved");
    v3d::editor::document::Document edited = document(scratch.path() / "project");
    const v3d::editor::document::Outcome imported = edited.importScene(twoNodesOneMesh(scratch.path() / "file"));
    BOOST_REQUIRE_MESSAGE(imported.has_value(), said(imported));
    BOOST_REQUIRE(edited.save().has_value());

    v3d::editor::document::Document opened = document(scratch.path() / "elsewhere");
    BOOST_REQUIRE(opened.open(scratch.path() / "project" / v3d::editor::store::Project::MANIFEST).has_value());
    const boost::shared_ptr<v3d::editor::scene::Scene>& scene = opened.scene();
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> left = v3d::editor::scene::item::as<v3d::editor::scene::item::Mesh>(scene->named("Left"));
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> right = v3d::editor::scene::item::as<v3d::editor::scene::item::Mesh>(scene->named("Right"));
    BOOST_REQUIRE(left && right);
    BOOST_CHECK(left->geometry() == right->geometry());
    BOOST_CHECK_EQUAL(scene->sharing(left->geometry().get()).size(), 2U);

    scene->deselect();
    left->selected(true);
    scene->components().select(left->id(), v3d::editor::scene::item::Component::Edge, 0, true);
    BOOST_REQUIRE(opened.splitEdges().has_value());
    BOOST_CHECK_EQUAL(right->geometry()->vertexCount(), 5U);
}

/**
 * Make Unique gives an item a copy of the geometry it shares, as one change, and an edit of
 * either then leaves the other alone. Undo shares the geometry again. With every item that shows
 * a geometry given, the first keeps it, and an item that shares nothing is refused.
 **/
BOOST_AUTO_TEST_CASE(make_unique_gives_an_item_its_own_geometry) {
    const Scratch scratch("unique");
    v3d::editor::document::Document edited = document(scratch.path());
    const boost::shared_ptr<v3d::editor::scene::Scene>& scene = edited.scene();
    const boost::shared_ptr<v3d::brep::BRep> shared = v3d::brep::cube();
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> first = boost::make_shared<v3d::editor::scene::item::Mesh>(shared);
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> second = boost::make_shared<v3d::editor::scene::item::Mesh>(shared);
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> third = boost::make_shared<v3d::editor::scene::item::Mesh>(shared);
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> alone = boost::make_shared<v3d::editor::scene::item::Mesh>(v3d::brep::cube());
    for (const boost::shared_ptr<v3d::editor::scene::item::Mesh>& mesh : { first, second, third, alone }) {
        scene->add(mesh);
    }

    const v3d::editor::document::Outcome refused = edited.makeUnique({ alone });
    BOOST_CHECK_EQUAL(said(refused), "make unique: no mesh given shares its geometry");
    BOOST_CHECK_EQUAL(edited.history()->undoDepth(), 0U);

    const v3d::editor::document::Outcome made = edited.makeUnique({ second });
    BOOST_CHECK(undoable(made));
    BOOST_CHECK_EQUAL(said(made), "gave 1 item geometry of its own");
    BOOST_CHECK(first->geometry() == shared);
    BOOST_CHECK(third->geometry() == shared);
    BOOST_REQUIRE(second->geometry() != shared);
    BOOST_CHECK_EQUAL(second->geometry()->vertexCount(), shared->vertexCount());

    // an edit of the copy leaves the shared geometry alone
    second->selected(true);
    scene->components().select(second->id(), v3d::editor::scene::item::Component::Edge, 0, true);
    BOOST_REQUIRE(edited.splitEdges().has_value());
    BOOST_CHECK_EQUAL(second->geometry()->vertexCount(), 9U);
    BOOST_CHECK_EQUAL(shared->vertexCount(), 8U);

    BOOST_REQUIRE(edited.undo().has_value());
    BOOST_REQUIRE(edited.undo().has_value());
    BOOST_CHECK(second->geometry() == shared);
    BOOST_CHECK_EQUAL(shared->vertexCount(), 8U);

    // every item that shows the geometry given: the first keeps it, and the others each take a copy
    const v3d::editor::document::Outcome every = edited.makeUnique({ third, second, first });
    BOOST_CHECK_EQUAL(said(every), "gave 2 items geometry of their own");
    BOOST_CHECK(first->geometry() == shared);
    BOOST_CHECK(second->geometry() != shared);
    BOOST_CHECK(third->geometry() != shared);
    BOOST_CHECK(second->geometry() != third->geometry());
    BOOST_CHECK_EQUAL(scene->sharing(shared.get()).size(), 1U);
    BOOST_REQUIRE(edited.undo().has_value());
    BOOST_CHECK_EQUAL(scene->sharing(shared.get()).size(), 3U);
}

/**
 * Every modelling operation keeps the material each face of a mesh wears, and gives a new face the
 * material of the face it came from. An undo, a redo and a save keep them too.
 **/
BOOST_AUTO_TEST_CASE(modelling_keeps_materials) {
    using v3d::editor::scene::item::Component;
    using v3d::editor::scene::item::Mesh;
    struct Operation {
        std::string name;
        Component kind;
        std::vector<v3d::brep::Index> parts;
        std::function<v3d::editor::document::Outcome(v3d::editor::document::Document*)> run;
        std::size_t gold;
        std::size_t paint;
    };
    // face 0 wears Paint and the other five Gold
    const std::vector<v3d::brep::Index> corners = [] {
        const boost::shared_ptr<v3d::brep::BRep> cube = v3d::brep::cube();
        std::vector<v3d::brep::Index> found;
        for (const v3d::brep::Index edge : v3d::brep::faceLoop(*cube, 0)) {
            found.push_back(cube->edge(edge)->vertex());
        }
        return found;
    }();
    const std::vector<Operation> operations{
        { "split edge", Component::Edge, { 0 }, [](auto* edited) { return edited->splitEdges(); }, 5, 1 },
        { "split face", Component::Vertex, { corners[0], corners[2] }, [](auto* edited) { return edited->splitFace(); }, 5, 2 },
        { "extrude", Component::Face, { 0 }, [](auto* edited) { return edited->extrudeFaces(); }, 5, 5 },
        { "extrude two", Component::Face, { 0, 1 }, [](auto* edited) { return edited->extrudeFaces(); }, 8, 4 },
        { "inset", Component::Face, { 1 }, [](auto* edited) { return edited->insetFaces(); }, 9, 1 },
        { "merge", Component::Vertex, corners, [](auto* edited) { return edited->mergeVertices(); }, 5, 0 },
        { "move", Component::Face, { 0 }, [](auto* edited) { return edited->moveParts(Component::Face, glm::vec3(0.0F, 1.0F, 0.0F)); }, 5, 1 },
    };
    for (const Operation& operation : operations) {
        BOOST_TEST_CONTEXT(operation.name) {
            const Scratch scratch("modelling_materials");
            v3d::editor::document::Document edited = document(scratch.path());
            const boost::shared_ptr<v3d::editor::scene::Scene>& scene = edited.scene();
            const v3d::material::Id gold = scene->add(v3d::material::Material::make("Gold"))->id;
            const v3d::material::Id paint = scene->add(v3d::material::Material::make("Paint"))->id;
            BOOST_REQUIRE(edited.createPrimitive(v3d::editor::document::Document::Primitive::Cube).has_value());
            const boost::shared_ptr<Mesh> cube = scene->mesh(scene->items()[0]->id());
            BOOST_REQUIRE(edited.assignMaterial({ cube }, gold).has_value());
            scene->components().select(cube->id(), Component::Face, 0, true);
            BOOST_REQUIRE(undoable(edited.assignMaterialToFaces(paint)));

            const auto worn = [](const Mesh& mesh) {
                std::vector<v3d::material::Id> found;
                found.reserve(mesh.geometry()->faceCount());
                for (v3d::brep::Index face = 0; face < mesh.geometry()->faceCount(); face++) {
                    found.push_back(mesh.worn(face));
                }
                return found;
            };
            const std::vector<v3d::material::Id> before = worn(*cube);
            scene->deselectComponents();
            for (const v3d::brep::Index part : operation.parts) {
                scene->components().select(cube->id(), operation.kind, part, true);
            }
            const v3d::editor::document::Outcome ran = operation.run(&edited);
            BOOST_REQUIRE_MESSAGE(ran.has_value(), said(ran));
            const std::vector<v3d::material::Id> after = worn(*cube);
            const auto golds = static_cast<std::size_t>(std::ranges::count(after, gold));
            const auto paints = static_cast<std::size_t>(std::ranges::count(after, paint));
            BOOST_CHECK_EQUAL(golds + paints, after.size());
            BOOST_CHECK_EQUAL(golds, operation.gold);
            BOOST_CHECK_EQUAL(paints, operation.paint);

            BOOST_REQUIRE(edited.undo().has_value());
            BOOST_CHECK(worn(*cube) == before);
            BOOST_REQUIRE(edited.redo().has_value());
            BOOST_CHECK(worn(*cube) == after);

            BOOST_REQUIRE(edited.save().has_value());
            v3d::editor::document::Document read = document(scratch.path());
            BOOST_REQUIRE(read.open(scratch.path() / v3d::editor::store::Project::MANIFEST).has_value());
            BOOST_REQUIRE_EQUAL(read.scene()->count(), 1U);
            BOOST_CHECK(worn(*read.scene()->mesh(read.scene()->items()[0]->id())) == after);
        }
    }
}

/**
 * The document says what an assignment did, and records one that changes something and no other.
 **/
BOOST_AUTO_TEST_CASE(materials_are_assigned_and_slots_changed) {
    const Scratch scratch("assign");
    v3d::editor::document::Document edited = document(scratch.path());
    const boost::shared_ptr<v3d::editor::scene::Scene>& scene = edited.scene();
    const v3d::material::Id gold = scene->add(v3d::material::Material::make("Gold"))->id;
    BOOST_REQUIRE(edited.createPrimitive(v3d::editor::document::Document::Primitive::Cube).has_value());
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> cube = scene->mesh(scene->items()[0]->id());

    BOOST_CHECK_EQUAL(said(edited.assignMaterialToFaces(gold)), "assign material: no face is selected");
    BOOST_CHECK(undoable(edited.assignMaterial({ cube }, gold)));
    BOOST_CHECK(cube->worn(0) == gold);
    const std::size_t depth = edited.history()->undoDepth();
    const v3d::editor::document::Outcome same = edited.assignMaterial({ cube }, gold);
    BOOST_REQUIRE(same.has_value());
    BOOST_CHECK(!undoable(same));
    BOOST_CHECK_EQUAL(edited.history()->undoDepth(), depth);

    BOOST_CHECK(undoable(edited.renameSlot(cube, { .slot = "Gold", .name = "Shell" })));
    BOOST_CHECK(cube->material("Shell") == gold);
    BOOST_CHECK(undoable(edited.removeSlot(cube, "Shell")));
    BOOST_CHECK(cube->worn(0).nil());
    BOOST_CHECK(!edited.removeSlot(cube, "Shell").has_value());
    BOOST_REQUIRE(edited.undo().has_value());
    BOOST_CHECK(cube->worn(0) == gold);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
