/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/event/Bindings.h>
#include <api/event/Context.h>
#include <api/event/Event.h>
#include <api/event/Source.h>
#include <api/event/State.h>
#include <api/engine/Feature.h>
#include <api/engine/Identity.h>
#include <api/engine/Settings.h>
#include <api/engine/tests/engine/Engines.h>
#include <api/log/Logger.h>

#include <algorithm>
#include <string>
#include <variant>
#include <vector>

#include <boost/test/unit_test.hpp>
#include <boost/filesystem/operations.hpp>
#include <boost/json.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::engine::fixture {
namespace {

/**
 * The bindings the config names are installed. A source event published on the dispatcher
 * comes back as the destination it is bound to.
 **/
BOOST_AUTO_TEST_CASE(engine_registers_mappings_test) {
    TestEngine engine(appPath("good"), configFeature);
    BOOST_REQUIRE(engine.initialize());

    Recorder recorder;
    engine.dispatcher()->sink<v3d::event::Event>().connect<&Recorder::handle>(recorder);

    const boost::shared_ptr<v3d::event::Context> keyboard = engine.events()->resolveContext("keyboard");
    v3d::event::publish(*engine.dispatcher(), source(keyboard, "w", v3d::event::State::Pressed));

    BOOST_REQUIRE_EQUAL(recorder.events_.size(), 1U);
    BOOST_CHECK_EQUAL(recorder.events_[0].name(), "leftPaddleUp");
    BOOST_CHECK_EQUAL(recorder.events_[0].context()->name(), "pong");

    // an unbound key produces nothing
    v3d::event::publish(*engine.dispatcher(), source(keyboard, "q", v3d::event::State::Pressed));
    BOOST_CHECK_EQUAL(recorder.events_.size(), 1U);
}

/**
 * A binding naming a state binds that edge only; one naming none matches both.
 **/
BOOST_AUTO_TEST_CASE(engine_mapping_state_test) {
    TestEngine engine(appPath("good"), configFeature);
    BOOST_REQUIRE(engine.initialize());

    Recorder recorder;
    engine.dispatcher()->sink<v3d::event::Event>().connect<&Recorder::handle>(recorder);

    const boost::shared_ptr<v3d::event::Context> keyboard = engine.events()->resolveContext("keyboard");

    v3d::event::publish(*engine.dispatcher(), source(keyboard, "escape", v3d::event::State::Pressed));
    BOOST_REQUIRE_EQUAL(recorder.events_.size(), 1U);
    BOOST_CHECK_EQUAL(recorder.events_[0].name(), "quit");

    v3d::event::publish(*engine.dispatcher(), source(keyboard, "escape", v3d::event::State::Released));
    BOOST_CHECK_EQUAL(recorder.events_.size(), 1U);

    // the unstated binding takes both edges
    v3d::event::publish(*engine.dispatcher(), source(keyboard, "w", v3d::event::State::Released));
    BOOST_CHECK_EQUAL(recorder.events_.size(), 2U);
}

/**
 * A destination's param reaches the handler as the event's data, in the type the document
 * wrote it as, so one action can serve several bindings.
 **/
BOOST_AUTO_TEST_CASE(engine_mapping_param_test) {
    TestEngine engine(appPath("good"), configFeature);
    BOOST_REQUIRE(engine.initialize());

    Recorder recorder;
    engine.dispatcher()->sink<v3d::event::Event>().connect<&Recorder::handle>(recorder);

    const boost::shared_ptr<v3d::event::Context> keyboard = engine.events()->resolveContext("keyboard");

    v3d::event::publish(*engine.dispatcher(), source(keyboard, "1", v3d::event::State::Pressed));
    BOOST_REQUIRE_EQUAL(recorder.events_.size(), 1U);
    BOOST_REQUIRE(recorder.events_[0].data());
    BOOST_CHECK_EQUAL(std::get<std::string>(recorder.events_[0].data().get()), "cube");

    v3d::event::publish(*engine.dispatcher(), source(keyboard, "2", v3d::event::State::Pressed));
    BOOST_REQUIRE_EQUAL(recorder.events_.size(), 2U);
    BOOST_REQUIRE(recorder.events_[1].data());
    BOOST_CHECK_EQUAL(std::get<int>(recorder.events_[1].data().get()), 3);

    v3d::event::publish(*engine.dispatcher(), source(keyboard, "g", v3d::event::State::Pressed));
    BOOST_REQUIRE_EQUAL(recorder.events_.size(), 3U);
    BOOST_REQUIRE(recorder.events_[2].data());
    BOOST_CHECK(std::get<bool>(recorder.events_[2].data().get()));
}

BOOST_AUTO_TEST_CASE(engine_no_mappings_key_test) {
    TestEngine engine(appPath("no-mappings-key"), configFeature);
    BOOST_TEST(!engine.initialize());
    // the document itself loaded; reading its mappings rejected it
    BOOST_REQUIRE(engine.manifest());
    BOOST_TEST(static_cast<bool>(engine.manifest()->get(v3d::event::Bindings::DOCUMENT)));
}

BOOST_AUTO_TEST_CASE(engine_mapping_not_an_object_test) {
    TestEngine engine(appPath("mapping-not-object"), configFeature);
    BOOST_TEST(!engine.initialize());
    // the document itself loaded; reading its mappings rejected it
    BOOST_REQUIRE(engine.manifest());
    BOOST_TEST(static_cast<bool>(engine.manifest()->get(v3d::event::Bindings::DOCUMENT)));
}

BOOST_AUTO_TEST_CASE(engine_mapping_missing_source_test) {
    TestEngine engine(appPath("missing-source"), configFeature);
    BOOST_TEST(!engine.initialize());
    // the document itself loaded; reading its mappings rejected it
    BOOST_REQUIRE(engine.manifest());
    BOOST_TEST(static_cast<bool>(engine.manifest()->get(v3d::event::Bindings::DOCUMENT)));
}

BOOST_AUTO_TEST_CASE(engine_mapping_missing_destination_test) {
    TestEngine engine(appPath("missing-destination"), configFeature);
    BOOST_TEST(!engine.initialize());
    // the document itself loaded; reading its mappings rejected it
    BOOST_REQUIRE(engine.manifest());
    BOOST_TEST(static_cast<bool>(engine.manifest()->get(v3d::event::Bindings::DOCUMENT)));
}

BOOST_AUTO_TEST_CASE(engine_mapping_unsupported_param_test) {
    TestEngine engine(appPath("bad-param"), configFeature);
    BOOST_TEST(!engine.initialize());
    // the document itself loaded; reading its mappings rejected it
    BOOST_REQUIRE(engine.manifest());
    BOOST_TEST(static_cast<bool>(engine.manifest()->get(v3d::event::Bindings::DOCUMENT)));
}

/**
 * An app's shipped bindings are checked without a window or initialize(): the document is
 * read against what the constructor registered. A document that cannot be read is not an empty
 * list.
 **/
BOOST_AUTO_TEST_CASE(engine_checks_a_binding_document_test) {
    TestEngine engine(appPath("good"));
    engine.commands().addPress("game::jump", []() { });

    const boost::json::object document = boost::json::parse(R"({"mappings": [
        {"source": {"name": "space", "context": "keyboard"}, "destination": {"name": "jump", "context": "game"}},
        {"source": {"name": "f1", "context": "keyboard"}, "destination": {"name": "toggleFS", "context": "game"}},
        {"source": {"name": "escape", "context": "keyboard"}, "destination": {"name": "quit", "context": "ui"}}
    ]})").as_object();
    const std::vector<std::string> unhandled = engine.unhandled(document);
    BOOST_REQUIRE_EQUAL(unhandled.size(), 1U);
    BOOST_CHECK_EQUAL(unhandled[0], "game::toggleFS");

    const std::vector<std::string> unread = engine.unhandled(boost::json::parse(R"({"bindings": []})").as_object());
    BOOST_REQUIRE_EQUAL(unread.size(), 1U);
    BOOST_CHECK_EQUAL(unread[0], "mappings");
}

/**
 * A binding to a command nothing registered is one that does nothing when its key is
 * pressed. The engine lists those, and a command the app reads with held() counts as handled
 * once it is registered.
 **/
BOOST_AUTO_TEST_CASE(engine_reports_bindings_nothing_handles_test) {
    TestEngine engine(appPath("good"), configFeature);
    BOOST_TEST(engine.unhandled().empty());
    BOOST_REQUIRE(engine.initialize());

    std::vector<std::string> unhandled = engine.unhandled();
    BOOST_CHECK(std::ranges::find(unhandled, "pong::leftPaddleUp") != unhandled.end());
    BOOST_CHECK(std::ranges::find(unhandled, "ui::quit") == unhandled.end());

    BOOST_REQUIRE(engine.commands().addHeld("pong::leftPaddleUp"));
    unhandled = engine.unhandled();
    BOOST_CHECK(std::ranges::find(unhandled, "pong::leftPaddleUp") == unhandled.end());
}

/**
 * The bindings an app is handed are the ones the keys go through, so a reset through them
 * puts back the key the engine holds the command by.
 **/
BOOST_AUTO_TEST_CASE(engine_hands_out_the_bindings_it_reads_test) {
    TestEngine engine(appPath("good"), boundFeature);
    BOOST_REQUIRE(engine.initialize());
    const boost::shared_ptr<v3d::event::Bindings> bindings = engine.bindings();
    BOOST_REQUIRE(bindings);
    BOOST_REQUIRE(engine.rebind("pong::leftPaddleUp", "arrow_up"));
    BOOST_CHECK(bindings->bound("arrow_up") == std::vector<std::string>({"pong::leftPaddleUp"}));

    BOOST_REQUIRE(bindings->reset());
    engine.offer(keyDown(SDLK_W));
    BOOST_CHECK(engine.held("pong::leftPaddleUp"));
}

/**
 * A command bound to a chord is held while its key and its modifier are both down, the
 * modifier on either side of the keyboard.
 **/
BOOST_AUTO_TEST_CASE(engine_held_follows_a_chord_test) {
    TestEngine engine(appPath("good"), boundFeature);
    BOOST_REQUIRE(engine.initialize());

    engine.offer(keyDown(SDLK_S));
    BOOST_CHECK(!engine.held("project::save"));
    engine.offer(keyDown(SDLK_RCTRL));
    BOOST_CHECK(engine.held("project::save"));
    engine.offer(keyUp(SDLK_RCTRL));
    BOOST_CHECK(!engine.held("project::save"));
    engine.offer(keyDown(SDLK_LCTRL));
    BOOST_CHECK(engine.held("project::save"));
    engine.offer(keyUp(SDLK_S));
    BOOST_CHECK(!engine.held("project::save"));
    engine.offer(keyUp(SDLK_LCTRL));
}

/**
 * A command is held while the key bound to it is, whether the binding fires on both edges or
 * on the press alone.
 **/
BOOST_AUTO_TEST_CASE(engine_held_follows_the_keyboard_test) {
    TestEngine engine(appPath("good"), boundFeature);
    BOOST_REQUIRE(engine.initialize());

    BOOST_CHECK(!engine.held("pong::leftPaddleUp"));
    engine.offer(keyDown(SDLK_W));
    BOOST_CHECK(engine.held("pong::leftPaddleUp"));
    engine.offer(keyUp(SDLK_W));
    BOOST_CHECK(!engine.held("pong::leftPaddleUp"));

    // bound for the press alone, and held all the same
    engine.offer(keyDown(SDLK_ESCAPE));
    BOOST_CHECK(engine.held("ui::quit"));
    engine.offer(keyUp(SDLK_ESCAPE));
    BOOST_CHECK(!engine.held("ui::quit"));

    BOOST_CHECK(!engine.held("pong::nothingBound"));
}

/**
 * A rebound command is held by its new key and not by its old one. The app does nothing but
 * call rebind().
 **/
BOOST_AUTO_TEST_CASE(engine_held_follows_a_rebind_test) {
    TestEngine engine(appPath("good"), boundFeature);
    BOOST_REQUIRE(engine.initialize());
    BOOST_REQUIRE(engine.rebind("pong::leftPaddleUp", "arrow_up"));

    engine.offer(keyDown(SDLK_W));
    BOOST_CHECK(!engine.held("pong::leftPaddleUp"));
    engine.offer(keyDown(SDLK_UP));
    BOOST_CHECK(engine.held("pong::leftPaddleUp"));
}

/**
 * A rebinding made through the bindings an app is handed is saved under the app's identity as
 * it is made, and an engine started later under the same identity starts with it.
 **/
BOOST_AUTO_TEST_CASE(engine_saves_and_restores_a_rebinding_test) {
    const v3d::engine::Identity identity{ .organization = "vertical3d_tests", .application = "engine_bindings" };
    // a document an earlier run left would be read as this run's
    const v3d::engine::Settings left(identity.organization, identity.application, boost::make_shared<v3d::log::Logger>());
    BOOST_REQUIRE(!left.path().empty());
    boost::filesystem::remove(left.path());
    {
        TestEngine engine(appPath("good"), boundFeature);
        engine.identity(identity);
        BOOST_REQUIRE(engine.initialize());
        BOOST_REQUIRE(engine.bindings()->rebind("pong::leftPaddleUp", "arrow_up"));
    }

    TestEngine later(appPath("good"), boundFeature);
    later.identity(identity);
    BOOST_REQUIRE(later.initialize());
    later.offer(keyDown(SDLK_W));
    BOOST_CHECK(!later.held("pong::leftPaddleUp"));
    later.offer(keyDown(SDLK_UP));
    BOOST_CHECK(later.held("pong::leftPaddleUp"));
}

/**
 * Without Feature::KeyboardInput, held() returns false for every command.
 **/
BOOST_AUTO_TEST_CASE(engine_held_without_a_keyboard_test) {
    TestEngine engine(appPath("good"), configFeature);
    BOOST_REQUIRE(engine.initialize());
    BOOST_CHECK(!engine.held("pong::leftPaddleUp"));
}

/**
 * With no binding config there is nothing for a rebind to rebuild, so rebind() returns false,
 * and there are no bindings to hand out.
 **/
BOOST_AUTO_TEST_CASE(engine_rebind_without_bindings_test) {
    TestEngine engine(appPath("good"), v3d::engine::Feature::KeyboardInput);
    BOOST_REQUIRE(engine.initialize());
    BOOST_CHECK(!engine.rebind("pong::leftPaddleUp", "arrow_up"));
    BOOST_CHECK(!engine.bindings());
}

};  // namespace
};  // namespace v3d::engine::fixture
