/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/asset/Loader.h>
#include <api/ecs/Previous.h>
#include <api/event/Bindings.h>
#include <api/event/Commands.h>
#include <api/event/Context.h>
#include <api/event/Event.h>
#include <api/event/Source.h>
#include <api/engine/Application.h>
#include <api/engine/Engine.h>
#include <api/engine/Feature.h>
#include <api/engine/Identity.h>
#include <api/engine/Settings.h>
#include <api/engine/WindowSize.h>
#include <api/event/State.h>
#include <api/event/Type.h>
#include <api/event/kind/WindowResize.h>
#include <api/input/KeyState.h>
#include <api/log/Logger.h>
#include <api/type/Failure.h>
#include <api/window/Window.h>

#include <algorithm>
#include <cstddef>
#include <cstdlib>
#include <expected>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include <boost/test/unit_test.hpp>
#include <boost/filesystem/operations.hpp>
#include <boost/json.hpp>
#include <boost/make_shared.hpp>

#include <glm/vec2.hpp>

namespace {

/**
 * An app subclass, so that a test reaches the engine's protected members as an app does.
 **/
class TestEngine final : public v3d::engine::Engine {
 public:
    explicit TestEngine(const std::string& path, v3d::engine::Features features = v3d::engine::Features()) :
        Engine(path),
        features_(features) {
    }

    /**
     * route() offers an event to the app, the input devices and the engine, in that order.
     * eventLoop() renders, so a test drives route() and never eventLoop().
     **/
    void offer(const SDL_Event& event) {
        route(event);
    }

    using Engine::rebind;
    using Engine::bindings;

    bool onEvent(const SDL_Event& event) override {
        offered_.push_back(event.type);
        return take_;
    }

    // whether onEvent() takes the events offered to it
    void take(bool value) {
        take_ = value;
    }

    // the type of each event onEvent() was offered, in order
    const std::vector<Uint32>& offered() const {
        return offered_;
    }

    // whether quitRequested() holds the quit
    void hold(bool value) {
        hold_ = value;
    }

    // how many times the app was asked whether to quit
    int asked() const {
        return asked_;
    }

 protected:
    v3d::engine::Features features() const override {
        return features_;
    }

    bool quitRequested() override {
        asked_++;
        return !hold_;
    }

 private:
    v3d::engine::Features features_;
    bool take_ = false;
    bool hold_ = false;
    int asked_ = 0;
    std::vector<Uint32> offered_;
};

/**
 * Collects the destination events a mapping produced.
 **/
struct Recorder {
    void handle(const v3d::event::Event& event) {
        if (event.type() == v3d::event::Type::Destination) {
            events_.push_back(event);
        }
    }

    std::vector<v3d::event::Event> events_;
};

const v3d::engine::Features configFeature = v3d::engine::Feature::Config;
const v3d::engine::Features boundFeature = v3d::engine::Feature::Config | v3d::engine::Feature::KeyboardInput;

/**
 * A position on a plane, which the engine can draw between two steps.
 **/
struct Position2D final {
    glm::vec2 value{0.0F};
};

/**
 * An engine whose simulation moves every Position2D one unit along x, so a case can tell what
 * a step saw before it moved anything.
 **/
class SteppingEngine final : public v3d::engine::Engine {
 public:
    explicit SteppingEngine(const std::string& path) : Engine(path) {
    }

    using Engine::interpolate;
    using Engine::registry;
    using Engine::step;

    bool simulate(float /* step */) override {
        for (auto [entity, position] : registry().view<Position2D>().each()) {
            position.value.x += 1.0F;
        }
        return true;
    }
};

template <typename T>
concept ShutsDown = requires(T& engine) { engine.shutdown(); };
template <typename T>
concept Quits = requires(T& engine) { engine.quit(); };
static_assert(!ShutsDown<TestEngine>);
static_assert(Quits<TestEngine>);

/**
 * How often an engine's hooks ran, kept outside the engine so a test can read them after
 * run() has destroyed it.
 **/
struct Lifecycle final {
    int started = 0;
    int released = 0;
    bool starts = true;
    bool throws = false;
};

/**
 * An engine with no features that counts its hooks. One that starts asks to quit at once, so
 * run() returns without a window or a frame.
 **/
class LifecycleEngine final : public v3d::engine::Engine {
 public:
    LifecycleEngine(const std::string& path, Lifecycle* counts) :
        Engine(path),
        counts_(counts) {
    }

 protected:
    v3d::engine::Features features() const override {
        return v3d::engine::Features();
    }

    std::expected<void, v3d::type::Failure> start() override {
        counts_->started++;
        quit();
        if (!counts_->starts) {
            return v3d::type::fail("the test refuses to start");
        }
        return {};
    }

    bool release() override {
        counts_->released++;
        if (counts_->throws) {
            throw std::runtime_error("the device was lost");
        }
        return true;
    }

 private:
    Lifecycle* counts_;
};

/**
 * An engine with no features whose first tick pushes a window-minimized event. A timer on
 * SDL's timer thread pushes a restore later, and the first tick after the restore quits. Every
 * tick is counted, and so is each one that ran while minimized.
 **/
class MinimizedEngine final : public v3d::engine::Engine {
 public:
    explicit MinimizedEngine(const std::string& path) :
        Engine(path) {
    }

    bool tick(unsigned int /* delta */) override {
        ticks_++;
        if (minimized_ && !restored_) {
            ticksWhileMinimized_++;
        }
        if (ticks_ == 1) {
            push(SDL_EVENT_WINDOW_MINIMIZED);
        }
        // a loop that never waits would spin until the restore, so it is stopped here
        if (restored_ || ticksWhileMinimized_ > 1000) {
            quit();
        }
        return true;
    }

    bool onEvent(const SDL_Event& event) override {
        if (event.type == SDL_EVENT_WINDOW_MINIMIZED) {
            minimized_ = true;
            SDL_AddTimer(50, restore, nullptr);
        } else if (event.type == SDL_EVENT_WINDOW_RESTORED) {
            restored_ = true;
        }
        return false;
    }

    int ticks_ = 0;
    int ticksWhileMinimized_ = 0;
    bool minimized_ = false;
    bool restored_ = false;

 protected:
    v3d::engine::Features features() const override {
        return v3d::engine::Features();
    }

 private:
    static void push(Uint32 type) {
        SDL_Event event{};
        event.type = type;
        SDL_PushEvent(&event);
    }

    static Uint32 restore(void* /* user */, SDL_TimerID /* timer */, Uint32 /* interval */) {
        push(SDL_EVENT_WINDOW_RESTORED);
        return 0;
    }
};

/**
 * An engine with no features that counts the frames it renders. It stops itself after
 * LIMIT frames, so a loop the capture does not end still returns. Given failAt, that frame's
 * render() fails.
 **/
class CapturingEngine final : public v3d::engine::Engine {
 public:
    static constexpr int LIMIT = 20;

    explicit CapturingEngine(const std::string& path) :
        Engine(path) {
    }

    std::expected<void, v3d::type::Failure> render() override {
        rendered_++;
        if (rendered_ == failAt_) {
            return v3d::type::fail("the device was lost");
        }
        if (rendered_ == LIMIT) {
            quit();
        }
        return {};
    }

    int rendered_ = 0;
    int failAt_ = 0;

 protected:
    v3d::engine::Features features() const override {
        return v3d::engine::Features();
    }
};

/**
 * An engine with no features that pauses before its first frame and resumes after PAUSED
 * frames. Each tick takes at least FRAME_MS, so the paused frames last six steps or more. It
 * counts the steps it simulates in each frame and quits after LIMIT frames.
 **/
class PausingEngine final : public v3d::engine::Engine {
 public:
    static constexpr int PAUSED = 10;
    static constexpr int LIMIT = 40;
    static constexpr Uint32 FRAME_MS = 10;

    explicit PausingEngine(const std::string& path) :
        Engine(path) {
    }

    bool tick(unsigned int /* delta */) override {
        if (ticks_ == 0) {
            pause(true);
        } else if (ticks_ == PAUSED) {
            pause(false);
        }
        steps_.push_back(0);
        ticks_++;
        SDL_Delay(FRAME_MS);
        return true;
    }

    bool simulate(float /* step */) override {
        steps_.back()++;
        return true;
    }

    std::expected<void, v3d::type::Failure> render() override {
        if (static_cast<int>(steps_.size()) == LIMIT) {
            quit();
        }
        return {};
    }

    int ticks_ = 0;
    // the steps simulated in each frame, in order
    std::vector<int> steps_;

 protected:
    v3d::engine::Features features() const override {
        return v3d::engine::Features();
    }
};

/**
 * An engine that opens a window and nothing else.
 **/
class WindowedEngine final : public v3d::engine::Engine {
 public:
    explicit WindowedEngine(const std::string& path) :
        Engine(path) {
    }

 protected:
    v3d::engine::Features features() const override {
        return v3d::engine::Feature::Window;
    }
};

v3d::event::Source source(const boost::shared_ptr<v3d::event::Context>& context,
    const std::string& name, v3d::event::State state) {
    return v3d::event::Source(name, context, state);
}

/**
 * An app path, not a data path. initialize() appends "data/" to it, so each fixture keeps
 * its documents in a data/ subdirectory.
 **/
std::string appPath(const std::string& fixture) {
    return "fixtures/" + fixture + "/";
}

/**
 * The identity the lifecycle cases run under. It has no organization, so the engine keeps no
 * settings for it and a case writes nothing to the player's directory.
 **/
v3d::engine::Identity lifecycle() {
    return { .organization = "", .application = "lifecycle" };
}

/**
 * A key going down, as SDL delivers it. It is the only event in this file that the input
 * devices handle.
 **/
SDL_Event keyDown(SDL_Keycode key) {
    SDL_Event event{};
    event.type = SDL_EVENT_KEY_DOWN;
    event.key.key = key;
    return event;
}

SDL_Event keyUp(SDL_Keycode key) {
    SDL_Event event{};
    event.type = SDL_EVENT_KEY_UP;
    event.key.key = key;
    return event;
}

/**
 * An empty feature mask builds the asset manager, the dispatcher and the event router, and
 * nothing more. It reads no config, and opens no input devices and no window.
 **/
BOOST_AUTO_TEST_CASE(engine_initialize_no_features_test) {
    TestEngine engine(appPath("good"));

    BOOST_TEST(engine.initialize().has_value());
    BOOST_TEST(static_cast<bool>(engine.assets()));
    BOOST_TEST(static_cast<bool>(engine.dispatcher()));
    BOOST_TEST(static_cast<bool>(engine.events()));
    BOOST_TEST(!engine.manifest());
    BOOST_TEST(!engine.window());
}

/**
 * Feature::Config reads config.json from the app's data directory, and loads each document it
 * names.
 **/
BOOST_AUTO_TEST_CASE(engine_initialize_config_test) {
    TestEngine engine(appPath("good"), configFeature);

    BOOST_TEST(engine.initialize().has_value());
    BOOST_REQUIRE(engine.manifest());
    BOOST_TEST(static_cast<bool>(engine.manifest()->get(v3d::event::Bindings::DOCUMENT)));
    BOOST_TEST(static_cast<bool>(engine.manifest()->get(v3d::engine::WINDOW_DOCUMENT)));
    BOOST_TEST(!engine.manifest()->get("sound"));
}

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
 * Every rejection below makes initialize() return false rather than throw. A malformed
 * document is a data error in the app, and the log says what was wrong with it.
 **/
BOOST_AUTO_TEST_CASE(engine_missing_config_document_test) {
    TestEngine engine(appPath("nowhere"), configFeature);
    BOOST_TEST(!engine.initialize());
}

BOOST_AUTO_TEST_CASE(engine_unloadable_config_file_test) {
    TestEngine engine(appPath("unloadable-config"), configFeature);
    BOOST_TEST(!engine.initialize());
}

/**
 * The reason startup stopped reaches initialize()'s caller, which run<T> logs: a binding config
 * that is wrong says what is wrong with it.
 **/
BOOST_AUTO_TEST_CASE(a_startup_that_stops_says_why) {
    TestEngine engine(appPath("no-mappings-key"), configFeature);
    const std::expected<void, v3d::type::Failure> started = engine.initialize();
    BOOST_REQUIRE(!started);
    BOOST_CHECK_EQUAL(started.error().reason, "the bindings have no \"mappings\" array");

    TestEngine missing(appPath("nowhere"), configFeature);
    const std::expected<void, v3d::type::Failure> none = missing.initialize();
    BOOST_REQUIRE(!none);
    BOOST_TEST(none.error().reason.starts_with("the app's documents are not loaded: "));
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
 * The base tick() and render() do nothing and return true. The loop stops when either
 * returns false.
 **/
BOOST_AUTO_TEST_CASE(engine_base_tick_and_render_test) {
    TestEngine engine(appPath("good"));

    BOOST_TEST(engine.tick(16));
    BOOST_TEST(engine.render().has_value());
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
 * A step snapshots each registered type before it simulates, so an entity's Previous holds
 * where it was before the step moved it. Registering a type twice snapshots it once.
 **/
BOOST_AUTO_TEST_CASE(engine_snapshots_registered_types_before_a_step_test) {
    SteppingEngine engine(appPath("good"));
    engine.interpolate<Position2D>();
    engine.interpolate<Position2D>();
    entt::registry& registry = engine.registry();
    const entt::entity ball = registry.create();
    registry.emplace<Position2D>(ball, glm::vec2(3.0F, 0.0F));

    BOOST_REQUIRE(engine.step(0.01F));
    BOOST_REQUIRE(registry.all_of<v3d::ecs::Previous<Position2D>>(ball));
    BOOST_CHECK_EQUAL(registry.get<v3d::ecs::Previous<Position2D>>(ball).value.value.x, 3.0F);
    BOOST_CHECK_EQUAL(registry.get<Position2D>(ball).value.x, 4.0F);

    BOOST_REQUIRE(engine.step(0.01F));
    BOOST_CHECK_EQUAL(registry.get<v3d::ecs::Previous<Position2D>>(ball).value.value.x, 4.0F);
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

/**
 * A paused game is not simulated, though the loop still ticks and renders it, and the time it
 * spent paused is not simulated once it resumes. An engine that only skipped simulate() would
 * run the paused frames' steps in the first frame after it resumes.
 **/
BOOST_AUTO_TEST_CASE(engine_does_not_simulate_a_paused_game_test) {
    BOOST_REQUIRE(SDL_InitSubSystem(SDL_INIT_EVENTS));
    {
        PausingEngine engine(appPath("good"));
        BOOST_REQUIRE(engine.initialize());
        BOOST_TEST(engine.eventLoop().has_value());

        BOOST_REQUIRE_EQUAL(engine.steps_.size(), static_cast<std::size_t>(PausingEngine::LIMIT));
        for (int frame = 0; frame < PausingEngine::PAUSED; ++frame) {
            BOOST_CHECK_EQUAL(engine.steps_[frame], 0);
        }
        // the paused frames last six steps or more. The first frame after the resume simulates
        // only its own time, which a slow timer makes a step or two
        BOOST_CHECK_LE(engine.steps_[PausingEngine::PAUSED], 2);
        int resumed = 0;
        for (std::size_t frame = PausingEngine::PAUSED; frame < engine.steps_.size(); ++frame) {
            resumed += engine.steps_[frame];
        }
        BOOST_CHECK_GT(resumed, 0);
    }
    SDL_QuitSubSystem(SDL_INIT_EVENTS);
}

/**
 * While the game is paused, a command it drops does not run and its key does not read as held,
 * and one registered to run while paused does both. Resuming restores the first.
 **/
BOOST_AUTO_TEST_CASE(engine_a_paused_game_drops_its_commands_test) {
    TestEngine engine(appPath("good"), boundFeature);
    int jumps = 0;
    int menus = 0;
    BOOST_REQUIRE(engine.commands().addPress("game::jump", [&jumps]() { jumps++; }));
    BOOST_REQUIRE(engine.commands().addPress("game::menu", [&menus]() { menus++; }, v3d::event::Commands::Paused::Runs));
    BOOST_REQUIRE(engine.commands().addHeld("pong::leftPaddleUp"));
    BOOST_REQUIRE(engine.initialize());

    const auto send = [&engine](const std::string& name) {
        v3d::event::Event event(name, engine.events()->resolveContext("game"));
        event.type(v3d::event::Type::Destination);
        event.state(v3d::event::State::Pressed);
        engine.dispatcher()->trigger(event);
    };

    engine.offer(keyDown(SDLK_W));
    engine.pause(true);
    BOOST_TEST(engine.paused());
    send("jump");
    send("menu");
    BOOST_CHECK_EQUAL(jumps, 0);
    BOOST_CHECK_EQUAL(menus, 1);
    BOOST_CHECK(!engine.held("pong::leftPaddleUp"));

    engine.pause(false);
    send("jump");
    BOOST_CHECK_EQUAL(jumps, 1);
    BOOST_CHECK(engine.held("pong::leftPaddleUp"));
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
 * run() starts an app once and releases it once, and the release happens whether start()
 * succeeded or not, since start() may have built something before it failed.
 **/
BOOST_AUTO_TEST_CASE(engine_releases_once_whether_or_not_it_started_test) {
    Lifecycle started;
    BOOST_CHECK_EQUAL(v3d::engine::run<LifecycleEngine>("engine_test.exe", lifecycle(), &started), EXIT_SUCCESS);
    BOOST_CHECK_EQUAL(started.started, 1);
    BOOST_CHECK_EQUAL(started.released, 1);

    Lifecycle failed;
    failed.starts = false;
    BOOST_CHECK_EQUAL(v3d::engine::run<LifecycleEngine>("engine_test.exe", lifecycle(), &failed), EXIT_FAILURE);
    BOOST_CHECK_EQUAL(failed.started, 1);
    BOOST_CHECK_EQUAL(failed.released, 1);
}

/**
 * A release that throws is caught and logged by run(), which reports a failure, and it runs
 * once like any other.
 **/
BOOST_AUTO_TEST_CASE(engine_a_release_that_throws_is_a_failure_test) {
    Lifecycle throwing;
    throwing.throws = true;
    BOOST_CHECK_EQUAL(v3d::engine::run<LifecycleEngine>("engine_test.exe", lifecycle(), &throwing), EXIT_FAILURE);
    BOOST_CHECK_EQUAL(throwing.released, 1);
}

/**
 * A minimized window shows nothing, so the loop sleeps until an event arrives rather than
 * ticking and presenting empty frames. The game resumes when the window comes back.
 **/
BOOST_AUTO_TEST_CASE(engine_waits_while_the_window_is_minimized_test) {
    BOOST_REQUIRE(SDL_InitSubSystem(SDL_INIT_EVENTS));
    {
        MinimizedEngine engine(appPath("good"));
        BOOST_REQUIRE(engine.initialize());
        BOOST_TEST(engine.eventLoop().has_value());

        BOOST_TEST(engine.restored_);
        BOOST_CHECK_EQUAL(engine.ticksWhileMinimized_, 0);
        BOOST_CHECK_EQUAL(engine.ticks_, 2);
    }
    SDL_QuitSubSystem(SDL_INIT_EVENTS);
}

/**
 * The frame the command line names is handed to the capturer just before it is rendered, and
 * the loop ends once that frame is done. The capturer is given the file the command line names.
 **/
BOOST_AUTO_TEST_CASE(engine_captures_the_named_frame_and_then_quits_test) {
    BOOST_REQUIRE(SDL_InitSubSystem(SDL_INIT_EVENTS));
    {
        CapturingEngine engine(appPath("good"));
        engine.launch({ .capture = "frame.png", .captureAfter = 3 });
        std::vector<std::pair<std::string, int>> captured;
        engine.capturer([&engine, &captured](const std::string& file) -> std::expected<void, v3d::type::Failure> {
            captured.emplace_back(file, engine.rendered_);
            return {};
        });
        BOOST_REQUIRE(engine.initialize());
        BOOST_TEST(engine.eventLoop().has_value());

        BOOST_REQUIRE_EQUAL(captured.size(), 1U);
        BOOST_CHECK_EQUAL(captured[0].first, "frame.png");
        BOOST_CHECK_EQUAL(captured[0].second, 2);
        BOOST_CHECK_EQUAL(engine.rendered_, 3);
        BOOST_TEST(engine.quitting());
    }
    SDL_QuitSubSystem(SDL_INIT_EVENTS);
}

/**
 * A capture asked for when nothing that draws has taken it fails the loop, rather than ending
 * with no picture and a success.
 **/
BOOST_AUTO_TEST_CASE(engine_a_capture_nothing_can_take_fails_the_loop_test) {
    BOOST_REQUIRE(SDL_InitSubSystem(SDL_INIT_EVENTS));
    {
        CapturingEngine engine(appPath("good"));
        engine.launch({ .capture = "frame.png", .captureAfter = 3 });
        BOOST_REQUIRE(engine.initialize());
        const std::expected<void, v3d::type::Failure> ran = engine.eventLoop();
        BOOST_REQUIRE(!ran);
        BOOST_CHECK_EQUAL(ran.error().reason, "Frame 3 cannot be captured: nothing that draws took the capture");
        BOOST_CHECK_EQUAL(engine.rendered_, 2);
    }
    SDL_QuitSubSystem(SDL_INIT_EVENTS);
}

/**
 * A capturer that cannot take the capture says why, and the loop stops with its reason.
 **/
BOOST_AUTO_TEST_CASE(engine_a_capture_refused_stops_the_loop_with_its_reason_test) {
    BOOST_REQUIRE(SDL_InitSubSystem(SDL_INIT_EVENTS));
    {
        CapturingEngine engine(appPath("good"));
        engine.launch({ .capture = "frame.png", .captureAfter = 3 });
        engine.capturer([](const std::string& /* file */) -> std::expected<void, v3d::type::Failure> {
            return v3d::type::fail("the swapchain images cannot be copied out of");
        });
        BOOST_REQUIRE(engine.initialize());
        const std::expected<void, v3d::type::Failure> ran = engine.eventLoop();
        BOOST_REQUIRE(!ran);
        BOOST_CHECK_EQUAL(ran.error().reason, "Frame 3 cannot be captured to frame.png: the swapchain images cannot be copied out of");
    }
    SDL_QuitSubSystem(SDL_INIT_EVENTS);
}

/**
 * A frame that cannot be drawn stops the loop, and the loop returns why.
 **/
BOOST_AUTO_TEST_CASE(engine_a_render_that_fails_stops_the_loop_with_its_reason_test) {
    BOOST_REQUIRE(SDL_InitSubSystem(SDL_INIT_EVENTS));
    {
        CapturingEngine engine(appPath("good"));
        engine.failAt_ = 4;
        BOOST_REQUIRE(engine.initialize());
        const std::expected<void, v3d::type::Failure> ran = engine.eventLoop();
        BOOST_REQUIRE(!ran);
        BOOST_CHECK_EQUAL(ran.error().reason, "the device was lost");
        BOOST_CHECK_EQUAL(engine.rendered_, 4);
    }
    SDL_QuitSubSystem(SDL_INIT_EVENTS);
}

/**
 * run() given a command line the engine refuses logs it and starts nothing.
 **/
BOOST_AUTO_TEST_CASE(engine_run_refuses_a_command_line_it_cannot_read_test) {
    Lifecycle counts;
    const char* arguments[] = { "engine_test.exe", "--capture-after", "soon" };
    BOOST_CHECK_EQUAL(v3d::engine::run<LifecycleEngine>(3, const_cast<char**>(arguments), lifecycle(), &counts), EXIT_FAILURE);
    BOOST_CHECK_EQUAL(counts.started, 0);
}


/**
 * The engine registers no loader beyond the manager's own documents. A picture is refused, and
 * the reason names its extension, until the app registers the loaders for pictures.
 **/
BOOST_AUTO_TEST_CASE(engine_registers_no_media_loaders_test) {
    TestEngine engine(appPath("good"));
    BOOST_REQUIRE(engine.initialize());

    const v3d::asset::Loaded picture = engine.assets()->load("pixel.png");
    BOOST_REQUIRE(!picture.has_value());
    BOOST_TEST(picture.error().reason.find("\".png\"") != std::string::npos);
}

/**
 * The engine opens its window with the flags presentWith() named, and with no graphics API's
 * until then. SDL's dummy driver has no Vulkan, so it makes the first window and refuses the
 * second.
 **/
BOOST_AUTO_TEST_CASE(engine_window_made_with_the_flags_named_test) {
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    {
        WindowedEngine plain(appPath("good"));
        BOOST_REQUIRE(plain.initialize());
        BOOST_REQUIRE(plain.window());
        BOOST_TEST((SDL_GetWindowFlags(plain.window()->sdl()) & SDL_WINDOW_VULKAN) == 0U);
    }
    // the first engine quit SDL as it was destroyed, which resets every hint
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    {
        WindowedEngine presented(appPath("good"));
        presented.presentWith(SDL_WINDOW_VULKAN);
        const std::expected<void, v3d::type::Failure> initialized = presented.initialize();
        BOOST_REQUIRE(!initialized.has_value());
        BOOST_TEST(initialized.error().reason.starts_with("the window could not be created"));
    }
    SDL_ResetHint(SDL_HINT_VIDEO_DRIVER);
}

};  // namespace
