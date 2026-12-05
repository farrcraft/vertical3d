/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Curve.h>
#include <api/brep/Index.h>
#include <api/brep/Primitives.h>
#include <api/curve/Curves.h>
#include <api/curve/Poly.h>
#include <vertical3d/src/scene/FrameKey.h>
#include <vertical3d/src/scene/item/Components.h>
#include <vertical3d/src/scene/item/Curve.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/script/Parameter.h>
#include <vertical3d/src/script/Text.h>

#include <optional>
#include <string>
#include <vector>

#include <boost/json/parse.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>

namespace {

using v3d::editor::scene::item::Component;
using v3d::editor::script::Part;
using v3d::editor::script::Type;

/**
 * A scene of a cube called Cube and another called Box.
 **/
struct Cubes {
    Cubes() :
        cube(boost::make_shared<v3d::editor::scene::item::Mesh>(v3d::brep::cube())),
        box(boost::make_shared<v3d::editor::scene::item::Mesh>(v3d::brep::cube())) {
        cube->name("Cube");
        box->name("Box");
        scene.add(cube);
        scene.add(box);
    }

    v3d::editor::scene::Scene scene;
    boost::shared_ptr<v3d::editor::scene::item::Mesh> cube;
    boost::shared_ptr<v3d::editor::scene::item::Mesh> box;
};

BOOST_AUTO_TEST_SUITE(script_text_test)

/**
 * A command is called by its name with each "::" a dot, and its values are written in its
 * parameters' order, as a script would write them.
 **/
BOOST_AUTO_TEST_CASE(a_run_is_written_as_the_line_that_runs_it) {
    BOOST_CHECK_EQUAL(v3d::editor::script::path("create::poly::cube"), "create.poly.cube");
    BOOST_CHECK_EQUAL(v3d::editor::script::line("create::poly::cube", {}, {}), "create.poly.cube()");

    const std::vector<v3d::editor::script::Parameter> keyed{ { "items", Type::Items }, { "frame", Type::Integer } };
    BOOST_CHECK_EQUAL(v3d::editor::script::line("timeline::set", keyed, boost::json::parse(R"({"frame": 24, "items": ["Cube", "Box"]})").as_object()),
        R"(timeline.set({ items: ["Cube", "Box"], frame: 24 }))");
    // a value the parameters do not name is not written, and a name is quoted as a script would
    BOOST_CHECK_EQUAL(v3d::editor::script::line("timeline::set", keyed, boost::json::parse(R"({"items": ["say \"hi\""], "x": 1})").as_object()),
        R"(timeline.set({ items: ["say \"hi\""] }))");

    const std::vector<v3d::editor::script::Parameter> others{ { "on", Type::Boolean }, { "amount", Type::Number } };
    BOOST_CHECK_EQUAL(v3d::editor::script::line("a::b", others, boost::json::parse(R"({"on": false, "amount": 0.25})").as_object()),
        "a.b({ on: false, amount: 0.25 })");
    BOOST_CHECK_EQUAL(v3d::editor::script::line("a::b", others, boost::json::parse(R"({"amount": 2.0})").as_object()), "a.b({ amount: 2 })");
}

/**
 * Parts are read from the end of their text, so an item's name may hold dots and brackets, and
 * are written back the same way.
 **/
BOOST_AUTO_TEST_CASE(parts_are_read_and_written) {
    BOOST_CHECK(v3d::editor::script::part("Cube.f[2]") == (Part{ .item = "Cube", .kind = Component::Face, .first = 2, .last = 2 }));
    BOOST_CHECK(v3d::editor::script::part("Cube.001.v[0:3]") == (Part{ .item = "Cube.001", .kind = Component::Vertex, .first = 0, .last = 3 }));
    BOOST_CHECK(v3d::editor::script::part("a[1].e[4]") == (Part{ .item = "a[1]", .kind = Component::Edge, .first = 4, .last = 4 }));
    BOOST_CHECK(v3d::editor::script::part("Path.h[7]") == (Part{ .item = "Path", .kind = Component::Handle, .first = 7, .last = 7 }));
    for (const char* text : { "Cube.f[2", "Cube.x[2]", "Cube.f[]", "Cube.f[3:1]", "Cube.f[-1]", "Cube.f[a]", "f[2]", ".f[2]", "Cube.f[1:]" }) {
        BOOST_CHECK_MESSAGE(!v3d::editor::script::part(text), text);
    }

    BOOST_CHECK_EQUAL(v3d::editor::script::text({ .item = "Cube.001", .kind = Component::Vertex, .first = 0, .last = 3 }), "Cube.001.v[0:3]");
    BOOST_CHECK_EQUAL(v3d::editor::script::text({ .item = "Cube", .kind = Component::Face, .first = 2, .last = 2 }), "Cube.f[2]");
}

/**
 * The selected parts are written in runs, each kind of each item apart.
 **/
BOOST_FIXTURE_TEST_CASE(selected_parts_are_written_in_runs, Cubes) {
    for (const unsigned int face : { 0U, 1U, 2U, 4U }) {
        scene.components().select(cube->id(), Component::Face, face, true);
    }
    scene.components().select(box->id(), Component::Vertex, 5, true);
    const std::vector<std::string> parts = v3d::editor::script::selectedParts(scene, { cube, box });
    BOOST_CHECK(parts == (std::vector<std::string>{ "Cube.f[0:2]", "Cube.f[4]", "Box.v[5]" }));
}

/**
 * Items are found by name, each once, and a name no item has is refused.
 **/
BOOST_FIXTURE_TEST_CASE(items_are_found_by_name, Cubes) {
    v3d::editor::scene::Items found;
    BOOST_CHECK(!v3d::editor::script::resolve(scene, { "Box", "Cube", "Box" }, &found));
    BOOST_REQUIRE_EQUAL(found.size(), 2U);
    BOOST_CHECK(found[0] == box && found[1] == cube);
    BOOST_CHECK(v3d::editor::script::names(found) == (std::vector<std::string>{ "Box", "Cube" }));

    BOOST_CHECK_EQUAL(v3d::editor::script::resolve(scene, { "Cube", "Sphere" }, &found).value_or(""), "there is no item called Sphere");
    BOOST_CHECK_EQUAL(found.size(), 2U);
}

/**
 * A key is written as its item's name, an @ and its frame, and read back from the end, so a name
 * may hold an @. A text not in the form, an item the scene lacks and a frame the item has no key
 * on are each refused.
 **/
BOOST_FIXTURE_TEST_CASE(keys_are_read_and_written, Cubes) {
    v3d::animation::Curve curve;
    curve.set(12.0F, 0.0F);
    curve.set(2.5F, 1.0F);
    scene.curve(cube->id(), "translation.x", curve);
    box->name("Box@2");
    scene.curve(box->id(), "translation.x", curve);
    const std::vector<v3d::editor::scene::FrameKey> keys{ { .item = cube->id(), .frame = 12.0F }, { .item = box->id(), .frame = 2.5F } };
    const std::vector<std::string> named = v3d::editor::script::keyNames(scene, keys);
    BOOST_CHECK(named == (std::vector<std::string>{ "Cube@12", "Box@2@2.5" }));

    std::vector<v3d::editor::scene::FrameKey> found;
    BOOST_CHECK(!v3d::editor::script::resolveKeys(scene, named, &found));
    BOOST_CHECK(found == keys);

    BOOST_CHECK_EQUAL(v3d::editor::script::resolveKeys(scene, { "Cube" }, &found).value_or(""), "Cube does not name a key, as Cube@12 does");
    BOOST_CHECK_EQUAL(v3d::editor::script::resolveKeys(scene, { "Cube@x" }, &found).value_or(""), "Cube@x does not name a key, as Cube@12 does");
    BOOST_CHECK_EQUAL(v3d::editor::script::resolveKeys(scene, { "Sphere@1" }, &found).value_or(""), "there is no item called Sphere");
    BOOST_CHECK_EQUAL(v3d::editor::script::resolveKeys(scene, { "Cube@13" }, &found).value_or(""), "Cube has no key on frame 13");
    BOOST_CHECK(found == keys);
}

/**
 * Selecting parts by name selects them and their items, and nothing else.
 **/
BOOST_FIXTURE_TEST_CASE(parts_named_are_selected, Cubes) {
    box->selected(true);
    scene.components().select(box->id(), Component::Face, 0, true);

    BOOST_CHECK(!v3d::editor::script::select(&scene, { "Cube.e[1:2]" }, Component::Edge));
    BOOST_CHECK(cube->selected());
    BOOST_CHECK(!box->selected());
    BOOST_CHECK(!scene.components().any(box->id()));
    BOOST_CHECK(scene.components().of(cube->id(), Component::Edge) == (std::vector<v3d::brep::Index>{ 1, 2 }));
}

/**
 * Parts that cannot be selected are refused, saying why, and the selection is left as it was.
 **/
BOOST_FIXTURE_TEST_CASE(parts_that_cannot_be_selected_are_refused, Cubes) {
    scene.components().select(box->id(), Component::Face, 0, true);
    const auto refused = [this](const std::vector<std::string>& parts, Component kind = Component::Face) {
        return v3d::editor::script::select(&scene, parts, kind).value_or("");
    };
    BOOST_CHECK_EQUAL(refused({ "Cube" }), "Cube does not name parts, as Cube.f[2] or Cube.v[0:3] does");
    BOOST_CHECK_EQUAL(refused({ "Sphere.f[0]" }), "there is no item called Sphere");
    BOOST_CHECK_EQUAL(refused({ "Cube.h[0]" }, Component::Handle), "Cube has no parts of the kind Cube.h[0] names");
    BOOST_CHECK_EQUAL(refused({ "Cube.f[0]", "Cube.f[5:6]" }), "Cube has no part 6 of the kind Cube.f[5:6] names");
    BOOST_CHECK_EQUAL(refused({ "Cube.f[0]", "Cube.v[0]" }), "Cube.v[0] is not of the kind of part written .f");
    BOOST_CHECK(scene.components().of(box->id(), Component::Face) == (std::vector<v3d::brep::Index>{ 0 }));
    BOOST_CHECK(!scene.components().any(cube->id()));
}

/**
 * A curve's control points are its vertices, and only a Bezier point has handles.
 **/
BOOST_AUTO_TEST_CASE(a_curve_names_its_points_and_handles) {
    v3d::editor::scene::Scene scene;
    const boost::shared_ptr<v3d::curve::Curves> curves = boost::make_shared<v3d::curve::Curves>();
    BOOST_REQUIRE(curves->add({ .shape = v3d::curve::Poly{ { { 0.0F, 0.0F, 0.0F }, { 1.0F, 0.0F, 0.0F } } } }).has_value());
    const boost::shared_ptr<v3d::editor::scene::item::Curve> path = boost::make_shared<v3d::editor::scene::item::Curve>(curves);
    path->name("Path");
    scene.add(path);
    BOOST_CHECK(!v3d::editor::script::select(&scene, { "Path.v[0:1]" }, Component::Vertex));
    BOOST_CHECK_EQUAL(v3d::editor::script::select(&scene, { "Path.v[2]" }, Component::Vertex).value_or(""), "Path has no part 2 of the kind Path.v[2] names");
    // a curve with no Bezier curve has no handles at all, as the select tool finds
    BOOST_CHECK_EQUAL(v3d::editor::script::select(&scene, { "Path.h[0]" }, Component::Handle).value_or(""), "Path has no parts of the kind Path.h[0] names");
    BOOST_CHECK_EQUAL(v3d::editor::script::select(&scene, { "Path.f[0]" }, Component::Face).value_or(""), "Path has no parts of the kind Path.f[0] names");
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
