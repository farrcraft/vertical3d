/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <vertical3d/src/view/AreaLayout.h>
#include <vertical3d/src/view/AreaViews.h>
#include <vertical3d/src/view/Shading.h>
#include <vertical3d/src/view/Through.h>

#include <cstddef>
#include <string>

#include <boost/json.hpp>
#include <boost/test/unit_test.hpp>

namespace {

using State = v3d::editor::view::AreaViews::State;

BOOST_AUTO_TEST_SUITE(viewport_state_test)

/**
 * A state names what it holds, and an entry missing or of the wrong type takes the default. A
 * pixel size is held between 1 and the largest.
 **/
BOOST_AUTO_TEST_CASE(a_state_is_read_with_its_defaults) {
    const State read = State::of(boost::json::parse(
        R"({"kind": "viewport", "camera": "Front", "through": 7, "locked": true, "shading": "smooth", "pixelSize": 4})").as_object());
    BOOST_CHECK_EQUAL(read.camera, "Front");
    BOOST_CHECK_EQUAL(read.through, 7);
    BOOST_CHECK(read.locked);
    BOOST_CHECK(read.shading == v3d::editor::view::Shading::Smooth);
    BOOST_CHECK_EQUAL(read.pixelSize, 4U);

    const State empty = State::of(boost::json::parse(R"({"kind": "viewport", "locked": "yes", "shading": "chalk"})").as_object());
    BOOST_CHECK(empty.camera.empty());
    BOOST_CHECK_EQUAL(empty.through, 0);
    BOOST_CHECK(!empty.locked);
    BOOST_CHECK(empty.shading == v3d::editor::view::Shading::Smooth);
    BOOST_CHECK_EQUAL(empty.pixelSize, 1U);

    BOOST_CHECK_EQUAL(State::of(boost::json::parse(R"({"pixelSize": 99})").as_object()).pixelSize, State::MOST_PIXELS);
    BOOST_CHECK_EQUAL(State::of(boost::json::parse(R"({"pixelSize": 0})").as_object()).pixelSize, 1U);
}

/**
 * What is written into an editor's state reads back the same, and showing a profile lets go of
 * the scene camera the view looked through.
 **/
BOOST_AUTO_TEST_CASE(a_state_written_reads_back) {
    v3d::editor::view::AreaLayout layout;
    BOOST_REQUIRE(layout.load(boost::json::parse(R"({"root": {"editors": [{"kind": "viewport", "camera": "Top"}]}})").as_object()));
    const std::size_t editor = layout.areas().front().editor().id;

    State state = State::of(layout.areas().front().editor().state);
    state.through = 3;
    state.locked = true;
    state.shading = v3d::editor::view::Shading::Rendered;
    state.pixelSize = 2;
    state.write(&layout, editor);
    const State read = State::of(layout.areas().front().editor().state);
    BOOST_CHECK_EQUAL(read.camera, "Top");
    BOOST_CHECK_EQUAL(read.through, 3);
    BOOST_CHECK(read.locked);
    BOOST_CHECK(read.shading == v3d::editor::view::Shading::Rendered);
    BOOST_CHECK_EQUAL(read.pixelSize, 2U);
    BOOST_CHECK_EQUAL(std::string(layout.areas().front().editor().state.at("kind").as_string()), "viewport");

    state.show(v3d::editor::view::SCENE_CAMERA);
    state.write(&layout, editor);
    const State shown = State::of(layout.areas().front().editor().state);
    BOOST_CHECK_EQUAL(shown.camera, std::string(v3d::editor::view::SCENE_CAMERA));
    BOOST_CHECK_EQUAL(shown.through, 0);
    BOOST_CHECK(!shown.locked);
    BOOST_CHECK(shown.shading == v3d::editor::view::Shading::Rendered);
}

/**
 * A new viewport's state names its kind and the camera it shows.
 **/
BOOST_AUTO_TEST_CASE(a_new_viewport_names_its_camera) {
    const boost::json::object made = State::made();
    BOOST_CHECK_EQUAL(std::string(made.at("kind").as_string()), "viewport");
    BOOST_CHECK_EQUAL(State::of(made).camera, "Perspective");
    BOOST_CHECK_EQUAL(State::of(State::made("Left")).camera, "Left");
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
