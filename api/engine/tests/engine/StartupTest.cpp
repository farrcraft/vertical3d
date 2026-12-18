/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/asset/Loader.h>
#include <api/event/Bindings.h>
#include <api/engine/Engine.h>
#include <api/engine/Feature.h>
#include <api/engine/WindowSize.h>
#include <api/engine/tests/engine/Engines.h>
#include <api/type/Failure.h>
#include <api/window/Window.h>

#include <expected>
#include <string>

#include <boost/test/unit_test.hpp>

namespace v3d::engine::fixture {
namespace {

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
};  // namespace v3d::engine::fixture
