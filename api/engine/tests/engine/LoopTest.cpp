/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/ecs/Previous.h>
#include <api/event/Commands.h>
#include <api/event/Event.h>
#include <api/event/State.h>
#include <api/event/Type.h>
#include <api/engine/Accumulator.h>
#include <api/engine/Application.h>
#include <api/engine/Engine.h>
#include <api/engine/Feature.h>
#include <api/engine/Identity.h>
#include <api/engine/tests/engine/Engines.h>
#include <api/type/Failure.h>

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <expected>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include <boost/test/unit_test.hpp>

#include <glm/vec2.hpp>

namespace v3d::engine::fixture {
namespace {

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

    bool tick(unsigned int delta) override {
        if (ticks_ == 0) {
            pause(true);
        } else if (ticks_ == PAUSED) {
            pause(false);
            resumedAfter_ = delta;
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
    // how long the frame before the first resumed one took, in milliseconds
    unsigned int resumedAfter_ = 0;
    // the steps simulated in each frame, in order
    std::vector<int> steps_;

 protected:
    v3d::engine::Features features() const override {
        return v3d::engine::Features();
    }
};

/**
 * The identity the lifecycle cases run under. It has no organization, so the engine keeps no
 * settings for it and a case writes nothing to the player's directory.
 **/
v3d::engine::Identity lifecycle() {
    return { .organization = "", .application = "lifecycle" };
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
        // the paused frames last six steps or more. The first frame after the resume simulates only
        // the time since the frame before it, which is whatever a busy machine makes of the wait.
        // The time is given in whole milliseconds, rounded down
        const std::uint64_t own = SDL_MS_TO_NS(engine.resumedAfter_ + 1ULL) / v3d::engine::Accumulator::step;
        BOOST_CHECK_LE(engine.steps_[PausingEngine::PAUSED], static_cast<int>(own));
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
 * run() given a command line the engine refuses logs it and starts nothing.
 **/
BOOST_AUTO_TEST_CASE(engine_run_refuses_a_command_line_it_cannot_read_test) {
    Lifecycle counts;
    const char* arguments[] = { "engine_test.exe", "--capture-after", "soon" };
    BOOST_CHECK_EQUAL(v3d::engine::run<LifecycleEngine>(3, const_cast<char**>(arguments), lifecycle(), &counts), EXIT_FAILURE);
    BOOST_CHECK_EQUAL(counts.started, 0);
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

};  // namespace
};  // namespace v3d::engine::fixture
