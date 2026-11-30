/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "AppEngine.h"

#include <api/engine/Feature.h>
#include <api/render/realtime/WindowRenderer.h>
#include <api/render/realtime/frame/Pass.h>
#include <api/render/realtime/renderer/Quad.h>
#include <api/type/Failure.h>

#include <expected>
#include <string>

#include <boost/make_shared.hpp>
#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

AppEngine::AppEngine(const std::string& path) : v3d::engine::Engine(path) {
    // the window is drawn by a WindowRenderer, so it has to be made with the flags it needs
    presentWith(v3d::render::realtime::WindowRenderer::WINDOW_FLAGS);
}

v3d::engine::Features AppEngine::features() const {
    // Feature::Config reads data/config.json, and through it data/window.json. Without
    // it the window is created at its own default size rather than at the one configured.
    return v3d::engine::Feature::Window | v3d::engine::Feature::KeyboardInput | v3d::engine::Feature::Config;
}

std::expected<void, v3d::type::Failure> AppEngine::start() {
    window()->caption("vertical3d starter");

    renderer_ = boost::make_shared<v3d::render::realtime::WindowRenderer>(logger());
    if (std::expected<void, v3d::type::Failure> initialized = renderer_->initialize(window()); !initialized) {
        return initialized;
    }
    renderer_->clearColour(glm::vec4(0.1F, 0.1F, 0.15F, 1.0F));

    return {};
}

bool AppEngine::tick(unsigned int /* delta */) {
    return true;
}

std::expected<void, v3d::type::Failure> AppEngine::render() {
    // beginFrame() returns false while the window has no area, after presenting an empty
    // frame. A canvas with no area has no projection to build geometry against
    glm::ivec2 size;
    if (const std::expected<bool, v3d::type::Failure> begun = renderer_->beginFrame(&size); !begun || !*begun) {
        return begun.transform([](bool) {});
    }
    if (canvas_.width() != static_cast<uint32_t>(size.x) || canvas_.height() != static_cast<uint32_t>(size.y)) {
        canvas_.resize(glm::uvec2(static_cast<uint32_t>(size.x), static_cast<uint32_t>(size.y)));
    }

    canvas_.clear();
    canvas_.rect(glm::vec2(40.0F, 40.0F),
        glm::vec2(static_cast<float>(size.x) - 40.0F, static_cast<float>(size.y) - 40.0F),
        glm::vec4(0.9F, 0.4F, 0.2F, 1.0F));

    boost::shared_ptr<v3d::render::realtime::frame::Pass> pass = renderer_->frame()->pass(v3d::render::realtime::WindowRenderer::colourPass);
    renderer_->quads()->submit(canvas_, pass.get());

    // why the frame failed, such as a lost device, ends the loop, and run() logs it
    return renderer_->renderFrame();
}

bool AppEngine::release() {
    // shut the renderer down before the engine destroys the window. The renderer's device
    // holds a reference to the window's surface, and Window::destroy unloads the vulkan library
    if (renderer_) {
        renderer_->shutdown();
    }
    return true;
}
