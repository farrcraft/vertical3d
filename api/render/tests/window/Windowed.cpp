/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Windowed.h"

#include <api/log/Logger.h>
#include <api/render/realtime/WindowRenderer.h>
#include <api/render/realtime/SharedInstance.h>
#include <api/render/realtime/vulkan/device/Instance.h>
#include <api/render/realtime/vulkan/memory/Allocator.h>
#include <api/type/Failure.h>
#include <api/window/Window.h>

#include <SDL3/SDL.h>

#include <exception>
#include <expected>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string>

#include <boost/filesystem.hpp>
#include <boost/make_shared.hpp>
#include <boost/test/unit_test.hpp>

namespace v3d::test {

namespace {

/**
 * Small, but wider than the minimum Windows enforces for a window with a title bar, so the
 * swapchain is the size requested.
 **/
const int windowWidth = 160;
const int windowHeight = 120;

};  // namespace

/**
 **/
Windowed::Windowed(std::optional<render::realtime::vulkan::memory::Allocator::Kind> allocations) {
    // where a captured frame is written, beside the executable
    boost::filesystem::create_directory("data_out");

    if (!SDL_Init(SDL_INIT_VIDEO)) {
        throw std::runtime_error(std::string("SDL could not start its video subsystem: ") + SDL_GetError());
    }
    logger = boost::make_shared<v3d::log::Logger>();
    window = boost::make_shared<v3d::window::Window>(logger);
    if (const std::expected<void, v3d::type::Failure> made = window->create(glm::ivec2(windowWidth, windowHeight), v3d::render::realtime::WindowRenderer::WINDOW_FLAGS); !made) {
        SDL_Quit();
        throw std::runtime_error(made.error().describe());
    }
    renderer = allocations ? boost::make_shared<render::realtime::WindowRenderer>(logger, VK_FORMAT_UNDEFINED, *allocations)
        : boost::make_shared<render::realtime::WindowRenderer>(logger);
    std::expected<void, v3d::type::Failure> initialized;
    try {
        initialized = renderer->initialize(window);
    } catch (...) {
        renderer.reset();
        window->destroy();
        SDL_Quit();
        throw;
    }
    if (!initialized) {
        renderer.reset();
        window->destroy();
        SDL_Quit();
        throw std::runtime_error(initialized.error().describe());
    }
}

/**
 **/
Windowed::~Windowed() {
    // the renderer's device holds the window's surface, so it goes first
    renderer->shutdown();
    renderer.reset();
    window->destroy();
    SDL_Quit();
}

/**
 **/
bool Windowed::silent() const {
    // nothing reported means a clean run only when the layer is on. Without the layer nothing
    // checks the calls, and every run reports nothing. The renderer's device holds the shared
    // instance, so this is the one it reported to
    const boost::shared_ptr<render::realtime::vulkan::device::Instance> instance = render::realtime::sharedInstance(logger);
    if (!instance->validating()) {
        BOOST_TEST_MESSAGE("the validation layer is not installed or could not be loaded - this case asserts nothing");
        return false;
    }
    if (instance->errors() > 0) {
        BOOST_TEST_MESSAGE("first validation error: " << instance->firstError());
    }
    // a warning is a call the layer accepts but expects to be wrong, such as a vertex attribute
    // no shader reads
    if (instance->warnings() > 0) {
        BOOST_TEST_MESSAGE("first validation warning: " << instance->firstWarning());
    }
    return instance->errors() == 0 && instance->warnings() == 0;
}

/**
 **/
bool windowAvailable() {
    try {
        const Windowed windowed;
        return true;
    } catch (const std::exception& error) {
        // write to the console, not the logger, which writes to a file
        std::cerr << "no window to present to: " << error.what() << "\n";
        return false;
    }
}

};  // namespace v3d::test
