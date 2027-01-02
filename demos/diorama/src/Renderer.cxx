/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Renderer.h"

#include <api/asset/Manager.h>
#include <api/log/Logger.h>
#include <api/render/realtime/frame/Frame.h>
#include <api/render/realtime/frame/Pass.h>
#include <api/render/realtime/WindowRenderer.h>
#include <api/shell/Shell.h>
#include <api/type/Failure.h>
#include <api/type/camera/Camera.h>
#include <api/ui/shell/Screen.h>
#include <api/window/Window.h>
#include <demos/diorama/src/Layout.h>
#include <demos/diorama/src/Village.h>

#include <expected>
#include <optional>
#include <utility>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <entt/entt.hpp>

namespace diorama {

/**
 **/
Renderer::Renderer(const boost::shared_ptr<v3d::log::Logger>& logger, v3d::shell::Shell* shell) :
    logger_(logger),
    shell_(shell),
    engine_(logger) {
}

/**
 **/
std::expected<void, v3d::type::Failure> Renderer::start(const boost::shared_ptr<v3d::window::Window>& window,
    const boost::shared_ptr<v3d::asset::Manager>& assets) {
    if (std::expected<void, v3d::type::Failure> initialized = engine_.initialize(window); !initialized) {
        return initialized;
    }
    // after the engine is initialized, because the screen's atlas is uploaded through it
    shell_->present(&engine_, v3d::shell::Shell::game());
    screen_ = shell_->screen();
    village_ = boost::make_shared<Village>(logger_, engine_.context(), assets);
    return {};
}

/**
 **/
std::expected<void, v3d::type::Failure> Renderer::place(entt::registry* registry, const std::vector<Placement>& placements) {
    return village_->place(registry, placements);
}

/**
 **/
std::expected<void, v3d::type::Failure> Renderer::draw(const Village::Moment& moment, const Village::Display& display,
    const entt::registry& registry) {
    if (std::optional<v3d::type::Failure> refused = village_->refused()) {
        return std::unexpected(std::move(*refused));
    }
    if (const std::expected<bool, v3d::type::Failure> begun = shell_->begin(); !begun || !*begun) {
        return begun.transform([](bool) {});
    }
    const boost::shared_ptr<v3d::render::realtime::frame::Frame> frame = engine_.frame();
    village_->show(frame.get(), display);
    if (screen_->resized()) {
        village_->resize(screen_->canvas().width(), screen_->canvas().height());
    }

    // the grade covers the whole of the colour pass, so the village goes into it first, and the
    // menu and the statistics are drawn over it in submission order
    const boost::shared_ptr<v3d::render::realtime::frame::Pass> colour = frame->pass(v3d::render::realtime::WindowRenderer::colourPass);
    village_->draw(frame.get(), colour.get(), moment, registry);

    return shell_->end(colour.get(), 0, shell_->sample());
}

/**
 **/
const v3d::type::camera::Camera& Renderer::camera() const noexcept {
    return village_->camera();
}

/**
 **/
void Renderer::shutdown() {
    // the shell has waited for the device to finish every frame, so the scene's targets are
    // released at once. The models' buffers are retired, and go with the engine's context
    village_.reset();
    engine_.shutdown();
}

};  // namespace diorama
