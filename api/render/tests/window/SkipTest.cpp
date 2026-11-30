/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/render/realtime/DeviceContext.h>
#include <api/render/realtime/WindowRenderer.h>
#include <api/render/realtime/frame/Frame.h>
#include <api/render/realtime/frame/Pass.h>
#include <api/render/realtime/frame/RenderTarget.h>
#include <api/render/realtime/vulkan/frame/Ring.h>
#include <api/window/Window.h>

#include <SDL3/SDL.h>

#include <vulkan/vulkan.h>

#include <cstdint>
#include <stdexcept>
#include <tuple>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>

#include <glm/vec2.hpp>

#include "Windowed.h"

namespace {

/**
 * A minimised renderer's window skips only itself. Another window open on the renderer is still
 * drawn and presented in each frame, so the frames go on being begun.
 **/
BOOST_AUTO_TEST_CASE(window_renderer_draws_another_window_while_its_own_is_minimised_test) {
    const v3d::test::Windowed windowed;
    const boost::shared_ptr<v3d::window::Window> second = boost::make_shared<v3d::window::Window>(windowed.logger);
    BOOST_REQUIRE(second->create(glm::ivec2(160, 120), v3d::render::realtime::WindowRenderer::WINDOW_FLAGS));
    {
        const boost::shared_ptr<v3d::render::realtime::WindowRenderer::Output> output = windowed.renderer->open(second).value();
        BOOST_REQUIRE(output);
        BOOST_REQUIRE(windowed.renderer->renderFrame());

        BOOST_REQUIRE(SDL_MinimizeWindow(windowed.window->sdl()));
        SDL_SyncWindow(windowed.window->sdl());
        // the first frames after the minimise find the swapchain out of date and remake it at
        // the surface's empty extent
        for (int frame = 0; frame < 3; frame++) {
            BOOST_REQUIRE(windowed.renderer->renderFrame());
        }
        const boost::shared_ptr<v3d::render::realtime::vulkan::frame::Ring> ring = windowed.renderer->context()->ring();
        const std::uint64_t before = ring->begun();
        for (int frame = 0; frame < 3; frame++) {
            BOOST_REQUIRE(windowed.renderer->renderFrame());
        }
        BOOST_TEST(ring->begun() == before + 3);

        SDL_RestoreWindow(windowed.window->sdl());
        SDL_SyncWindow(windowed.window->sdl());
        windowed.renderer->close(output);
    }
    second->destroy();
    BOOST_TEST(windowed.silent());
}

/**
 * A frame whose recording throws leaves the renderer able to draw. The next frame presents the
 * image the failed one acquired, rather than acquiring on a semaphore that is still signalled.
 **/
BOOST_AUTO_TEST_CASE(window_renderer_draws_again_after_a_recording_throws_test) {
    const v3d::test::Windowed windowed;
    const v3d::render::realtime::DeviceContext& context = *windowed.renderer->context();
    v3d::render::realtime::frame::RenderTarget::Spec spec;
    spec.width = 4;
    spec.height = 4;
    spec.colour = VK_FORMAT_R8G8B8A8_UNORM;
    const boost::shared_ptr<v3d::render::realtime::frame::RenderTarget> first =
        boost::make_shared<v3d::render::realtime::frame::RenderTarget>(context, spec);
    const boost::shared_ptr<v3d::render::realtime::frame::RenderTarget> other =
        boost::make_shared<v3d::render::realtime::frame::RenderTarget>(context, spec);

    // two passes that each read what the other draws have no order, so recording throws
    const boost::shared_ptr<v3d::render::realtime::frame::Frame> frame = windowed.renderer->frame();
    frame->pass("first")->target(first);
    frame->pass("first")->reads(other);
    frame->pass("other")->target(other);
    frame->pass("other")->reads(first);
    BOOST_CHECK_THROW(std::ignore = windowed.renderer->renderFrame(), std::runtime_error);

    BOOST_REQUIRE(frame->remove("first"));
    BOOST_REQUIRE(frame->remove("other"));
    for (int each = 0; each < 3; each++) {
        BOOST_REQUIRE(windowed.renderer->renderFrame());
    }
    BOOST_TEST(windowed.silent());
}

};  // namespace
