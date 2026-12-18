/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/event/Event.h>
#include <api/event/State.h>
#include <api/event/Type.h>
#include <api/event/kind/WindowResize.h>
#include <api/engine/Engine.h>
#include <api/engine/tests/engine/Engines.h>
#include <api/type/Failure.h>
#include <api/window/Window.h>

#include <cstddef>
#include <expected>
#include <vector>

#include <boost/test/unit_test.hpp>
#include <boost/shared_ptr.hpp>

#include <glm/vec2.hpp>

namespace v3d::engine::fixture {
namespace {

/**
 * The default onEvent() consumes nothing, so an app that does not override it has every
 * event mapped.
 **/
BOOST_AUTO_TEST_CASE(engine_default_takes_no_event_test) {
    v3d::engine::Engine engine(appPath("good"));
    SDL_Event event{};
    event.type = SDL_EVENT_KEY_DOWN;
    BOOST_CHECK(!engine.onEvent(event));
}

/**
 * The app is offered every event before the bindings are, and an event it does not consume
 * is mapped as usual.
 **/
BOOST_AUTO_TEST_CASE(engine_declined_event_reaches_the_bindings_test) {
    TestEngine engine(appPath("good"), boundFeature);
    BOOST_REQUIRE(engine.initialize());

    Recorder recorder;
    engine.dispatcher()->sink<v3d::event::Event>().connect<&Recorder::handle>(recorder);

    engine.offer(keyDown(SDLK_W));

    BOOST_REQUIRE_EQUAL(engine.offered().size(), 1U);
    BOOST_REQUIRE_EQUAL(recorder.events_.size(), 1U);
    BOOST_CHECK_EQUAL(recorder.events_[0].name(), "leftPaddleUp");
}

/**
 * An event the app consumes goes no further, so one click cannot both press a button the
 * app drew and issue an order.
 **/
BOOST_AUTO_TEST_CASE(engine_taken_event_is_not_mapped_test) {
    TestEngine engine(appPath("good"), boundFeature);
    BOOST_REQUIRE(engine.initialize());
    engine.take(true);

    Recorder recorder;
    engine.dispatcher()->sink<v3d::event::Event>().connect<&Recorder::handle>(recorder);

    engine.offer(keyDown(SDLK_W));

    BOOST_CHECK_EQUAL(engine.offered().size(), 1U);
    BOOST_CHECK_EQUAL(recorder.events_.size(), 0U);
}

/**
 * A key pressed before the app took the input is released through the bindings even when the
 * app consumes the release, so it does not stay held. A release of a key the devices never saw
 * pressed goes no further.
 **/
BOOST_AUTO_TEST_CASE(engine_a_taken_release_of_a_held_key_is_mapped_test) {
    TestEngine engine(appPath("good"), boundFeature);
    BOOST_REQUIRE(engine.initialize());

    Recorder recorder;
    engine.dispatcher()->sink<v3d::event::Event>().connect<&Recorder::handle>(recorder);

    engine.offer(keyDown(SDLK_W));
    BOOST_REQUIRE(engine.keys());
    BOOST_CHECK(engine.keys()->held("w"));
    const std::size_t pressed = recorder.events_.size();

    engine.take(true);
    engine.offer(keyUp(SDLK_W));
    BOOST_CHECK(!engine.keys()->held("w"));
    BOOST_CHECK_GT(recorder.events_.size(), pressed);

    const std::size_t released = recorder.events_.size();
    engine.offer(keyUp(SDLK_W));
    BOOST_CHECK_EQUAL(recorder.events_.size(), released);
}

/**
 * A command handler calls quit(), and the loop reads the flag after the handler returns.
 **/
BOOST_AUTO_TEST_CASE(engine_quit_test) {
    TestEngine engine(appPath("good"));
    BOOST_REQUIRE(engine.initialize());

    BOOST_TEST(!engine.quitting());
    engine.quit();
    BOOST_TEST(engine.quitting());

    // calling it twice is the same as calling it once
    engine.quit();
    BOOST_TEST(engine.quitting());
}

/**
 * A close request is handled even when the app consumes it, so the window can always be
 * closed.
 **/
BOOST_AUTO_TEST_CASE(engine_quit_survives_a_taken_event_test) {
    SDL_Event quit{};
    quit.type = SDL_EVENT_QUIT;

    TestEngine declining(appPath("good"), boundFeature);
    BOOST_REQUIRE(declining.initialize());
    declining.offer(quit);
    BOOST_CHECK(declining.quitting());

    TestEngine taking(appPath("good"), boundFeature);
    BOOST_REQUIRE(taking.initialize());
    taking.take(true);
    taking.offer(quit);
    BOOST_CHECK(taking.quitting());
}

/**
 * A quit request the app does not hold ends the loop, and the app was asked.
 **/
BOOST_AUTO_TEST_CASE(engine_an_unheld_quit_asks_and_quits_test) {
    SDL_Event quit{};
    quit.type = SDL_EVENT_QUIT;

    TestEngine engine(appPath("good"), boundFeature);
    BOOST_REQUIRE(engine.initialize());
    engine.offer(quit);
    BOOST_CHECK_EQUAL(engine.asked(), 1);
    BOOST_CHECK(engine.quitting());
}

/**
 * A closed window asks the app first. An app that holds the quit keeps the loop running until
 * it calls quit() itself.
 **/
BOOST_AUTO_TEST_CASE(engine_a_closed_window_can_be_held_test) {
    SDL_Event close{};
    close.type = SDL_EVENT_WINDOW_CLOSE_REQUESTED;

    TestEngine engine(appPath("good"), boundFeature);
    BOOST_REQUIRE(engine.initialize());
    engine.hold(true);
    engine.offer(close);
    BOOST_CHECK_EQUAL(engine.asked(), 1);
    BOOST_CHECK(!engine.quitting());

    engine.quit();
    BOOST_CHECK(engine.quitting());
}

/**
 * No window can be added before the engine's own is open, and removing one it never added
 * changes nothing.
 **/
BOOST_AUTO_TEST_CASE(engine_adds_no_window_without_its_own_test) {
    TestEngine engine(appPath("good"), boundFeature);
    BOOST_REQUIRE(engine.initialize());
    const std::expected<boost::shared_ptr<v3d::window::Window>, v3d::type::Failure> added = engine.addWindow(glm::ivec2(160, 120));
    BOOST_REQUIRE(!added);
    BOOST_CHECK_EQUAL(added.error().reason, "no window can be added before the app's own window is open");
    engine.removeWindow(nullptr);
}

/**
 * A resize names the window that changed size.
 **/
BOOST_AUTO_TEST_CASE(engine_a_resize_names_its_window_test) {
    TestEngine engine(appPath("good"), boundFeature);
    BOOST_REQUIRE(engine.initialize());
    std::vector<v3d::event::kind::WindowResize> resized;
    struct Resizes {
        std::vector<v3d::event::kind::WindowResize>* into;
        void take(const v3d::event::kind::WindowResize& event) const {
            into->push_back(event);
        }
    } resizes{ &resized };
    engine.dispatcher()->sink<v3d::event::kind::WindowResize>().connect<&Resizes::take>(resizes);

    SDL_Event resize{};
    resize.type = SDL_EVENT_WINDOW_RESIZED;
    resize.window.windowID = 4;
    resize.window.data1 = 300;
    resize.window.data2 = 200;
    engine.offer(resize);
    BOOST_REQUIRE_EQUAL(resized.size(), 1U);
    BOOST_CHECK_EQUAL(resized[0].window(), 4U);
    BOOST_CHECK_EQUAL(resized[0].width(), 300);
}

/**
 * "ui::quit" means the same in every app, so the engine handles it as it handles a closed
 * window, and no app writes the handler.
 **/
BOOST_AUTO_TEST_CASE(engine_answers_ui_quit_test) {
    TestEngine engine(appPath("good"), configFeature);
    BOOST_REQUIRE(engine.initialize());

    v3d::event::Event other("quit", engine.events()->resolveContext("game"));
    other.type(v3d::event::Type::Destination);
    engine.dispatcher()->trigger(other);
    BOOST_TEST(!engine.quitting());

    v3d::event::Event quit("quit", engine.events()->resolveContext("ui"));
    quit.type(v3d::event::Type::Destination);
    engine.dispatcher()->trigger(quit);
    BOOST_TEST(engine.quitting());
}

/**
 * "ui::quit" asks the app first, as a closed window does, and an app can hold it.
 **/
BOOST_AUTO_TEST_CASE(engine_ui_quit_can_be_held_test) {
    TestEngine engine(appPath("good"), configFeature);
    BOOST_REQUIRE(engine.initialize());
    engine.hold(true);

    v3d::event::Event quit("quit", engine.events()->resolveContext("ui"));
    quit.type(v3d::event::Type::Destination);
    quit.state(v3d::event::State::Pressed);
    engine.dispatcher()->trigger(quit);
    BOOST_CHECK_EQUAL(engine.asked(), 1);
    BOOST_TEST(!engine.quitting());
}

/**
 * Full screen is a shell command like quit, so the engine handles it and no app writes the
 * handler. Without a window it does nothing.
 **/
BOOST_AUTO_TEST_CASE(engine_answers_ui_fullscreen_test) {
    TestEngine engine(appPath("good"), configFeature);
    BOOST_REQUIRE(engine.initialize());
    BOOST_TEST(engine.commands().has("ui::fullscreen"));

    v3d::event::Event fullscreen("fullscreen", engine.events()->resolveContext("ui"));
    fullscreen.type(v3d::event::Type::Destination);
    fullscreen.state(v3d::event::State::Pressed);
    engine.dispatcher()->trigger(fullscreen);
    BOOST_TEST(!engine.quitting());
}

/**
 * A command event runs the handler the app registered for it, and nothing else does.
 **/
BOOST_AUTO_TEST_CASE(engine_runs_a_registered_command_test) {
    TestEngine engine(appPath("good"), configFeature);
    int jumps = 0;
    BOOST_REQUIRE(engine.commands().addPress("game::jump", [&jumps]() { jumps++; }));
    BOOST_REQUIRE(engine.initialize());

    v3d::event::Event jump("jump", engine.events()->resolveContext("game"));
    jump.type(v3d::event::Type::Destination);
    jump.state(v3d::event::State::Pressed);
    engine.dispatcher()->trigger(jump);
    BOOST_CHECK_EQUAL(jumps, 1);
}

};  // namespace
};  // namespace v3d::engine::fixture
