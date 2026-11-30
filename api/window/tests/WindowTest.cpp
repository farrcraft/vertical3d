/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/log/Logger.h>
#include <api/type/Failure.h>
#include <api/window/Window.h>

#include <SDL3/SDL.h>

#include <expected>
#include <string>

#include <boost/make_shared.hpp>
#include <boost/test/unit_test.hpp>

#include <glm/vec2.hpp>

namespace {

/**
 * Starts SDL's video on the dummy driver, which has no Vulkan.
 **/
struct DummyVideo {
    DummyVideo() {
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
        BOOST_REQUIRE(SDL_Init(SDL_INIT_VIDEO));
    }
    ~DummyVideo() {
        SDL_Quit();
        SDL_ResetHint(SDL_HINT_VIDEO_DRIVER);
    }
    DummyVideo(const DummyVideo&) = delete;
    DummyVideo& operator=(const DummyVideo&) = delete;
};

/**
 * A window SDL cannot make says so with SDL's reason, and is not created. The dummy driver
 * cannot make a window for Vulkan.
 **/
BOOST_FIXTURE_TEST_CASE(a_window_that_cannot_be_made_says_why, DummyVideo) {
    v3d::window::Window window(boost::make_shared<v3d::log::Logger>());
    const std::expected<void, v3d::type::Failure> made = window.create(glm::ivec2(160, 120), SDL_WINDOW_VULKAN);
    BOOST_REQUIRE(!made);
    const std::string prefix = "the window could not be created: ";
    BOOST_TEST(made.error().reason.starts_with(prefix));
    BOOST_TEST(made.error().reason.size() > prefix.size());
    BOOST_TEST(!window.created());
}

/**
 * A window is made with no graphics API but the flags it is given, so a driver with no Vulkan
 * makes one that nothing presents to.
 **/
BOOST_FIXTURE_TEST_CASE(a_window_names_no_graphics_api, DummyVideo) {
    v3d::window::Window window(boost::make_shared<v3d::log::Logger>());
    const std::expected<void, v3d::type::Failure> made = window.create(glm::ivec2(160, 120), 0);
    BOOST_REQUIRE(made.has_value());
    BOOST_TEST(window.created());
    BOOST_TEST((SDL_GetWindowFlags(window.sdl()) & SDL_WINDOW_VULKAN) == 0U);
    window.destroy();
}

/**
 * A window that was never made cannot go full screen, and says it has not been created.
 **/
BOOST_AUTO_TEST_CASE(a_window_not_made_cannot_go_full_screen) {
    v3d::window::Window window(boost::make_shared<v3d::log::Logger>());
    const std::expected<void, v3d::type::Failure> changed = window.fullscreen(true);
    BOOST_REQUIRE(!changed);
    BOOST_CHECK_EQUAL(changed.error().reason, "the window could not go full screen, because it has not been created");
}

};  // namespace
