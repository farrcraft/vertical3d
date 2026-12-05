/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "WindowContext.h"

#include <api/log/Logger.h>
#include <api/render/realtime/frame/Present.h>
#include <api/render/realtime/SharedInstance.h>
#include <api/render/realtime/vulkan/device/Device.h>
#include <api/render/realtime/vulkan/device/Instance.h>
#include <api/render/realtime/vulkan/device/Result.h>
#include <api/render/realtime/vulkan/device/Surface.h>
#include <api/render/realtime/vulkan/frame/Presenter.h>
#include <api/render/realtime/vulkan/frame/Swapchain.h>
#include <api/render/realtime/vulkan/memory/Allocator.h>
#include <api/window/Window.h>

#include "DeviceContext.h"

#include <algorithm>
#include <cstdint>
#include <stdexcept>
#include <vector>

#include <boost/make_shared.hpp>

namespace v3d::render::realtime {
/**
 **/
boost::shared_ptr<vulkan::device::Device> WindowContext::deviceFor(const boost::shared_ptr<v3d::log::Logger>& logger,
    const boost::shared_ptr<v3d::window::Window>& window, vulkan::memory::Allocator::Kind allocations) {
    if (!window || window->sdl() == nullptr) {
        throw std::runtime_error("A window context needs a created window to render to");
    }
    const boost::shared_ptr<vulkan::device::Instance> instance = sharedInstance(logger);
    const boost::shared_ptr<vulkan::device::Surface> surface = boost::make_shared<vulkan::device::Surface>(instance, window->sdl());
    return boost::make_shared<vulkan::device::Device>(logger, instance, surface, allocations);
}

/**
 **/
WindowContext::WindowContext(const boost::shared_ptr<v3d::log::Logger>& logger, const boost::shared_ptr<v3d::window::Window>& window,
    VkFormat preferred, vulkan::memory::Allocator::Kind allocations, frame::Present present) :
    DeviceContext(logger, deviceFor(logger, window, allocations)),
    presenter_(boost::make_shared<vulkan::frame::Presenter>(logger, ring())) {
    const boost::shared_ptr<vulkan::frame::Swapchain> swapchain = boost::make_shared<vulkan::frame::Swapchain>(logger, device(),
        static_cast<uint32_t>(window->width()), static_cast<uint32_t>(window->height()), preferred, frame::presentModes(present));
    own_ = join(window, swapchain);
    describe(swapchain->format(), swapchain->extent());
}

/**
 **/
WindowContext::~WindowContext() {
    // the device may still be drawing with everything about to be destroyed. The base waits
    // as well, and by then this has already let go of the presenter
    ring()->waitIdleNoThrow();
}

/**
 **/
boost::shared_ptr<WindowContext::Attached> WindowContext::own() const noexcept {
    return own_;
}

/**
 **/
boost::shared_ptr<vulkan::frame::Swapchain> WindowContext::swapchain() const {
    return own_->swapchain_;
}

/**
 **/
boost::shared_ptr<vulkan::frame::Presenter> WindowContext::presenter() const {
    return presenter_;
}

/**
 **/
void WindowContext::present(frame::Present present) {
    own_->swapchain_->request(frame::presentModes(present));
    own_->chain_->outdate();
    refresh(own_);
}

/**
 **/
boost::shared_ptr<v3d::window::Window> WindowContext::Attached::window() const noexcept {
    return window_;
}

/**
 **/
boost::shared_ptr<vulkan::frame::Swapchain> WindowContext::Attached::swapchain() const noexcept {
    return swapchain_;
}

/**
 **/
boost::shared_ptr<vulkan::frame::Presenter::Chain> WindowContext::Attached::chain() const noexcept {
    return chain_;
}

/**
 **/
boost::shared_ptr<WindowContext::Attached> WindowContext::join(const boost::shared_ptr<v3d::window::Window>& window,
    const boost::shared_ptr<vulkan::frame::Swapchain>& swapchain) {
    const boost::shared_ptr<Attached> attached = boost::make_shared<Attached>();
    attached->window_ = window;
    attached->swapchain_ = swapchain;
    attached->chain_ = presenter_->join(swapchain);
    return attached;
}

/**
 **/
boost::shared_ptr<WindowContext::Attached> WindowContext::attach(const boost::shared_ptr<v3d::window::Window>& window) {
    if (!window || window->sdl() == nullptr) {
        throw std::runtime_error("A window is presented to only once it has been created");
    }
    const boost::shared_ptr<vulkan::device::Surface> surface =
        boost::make_shared<vulkan::device::Surface>(sharedInstance(logger()), window->sdl());
    if (!device()->presents(*surface)) {
        throw vulkan::device::Refused("The device cannot present to another window's surface");
    }
    // every pipeline is built against the context's format, so the window has to take it
    const boost::shared_ptr<vulkan::frame::Swapchain>& mine = own_->swapchain_;
    const boost::shared_ptr<vulkan::frame::Swapchain> swapchain = boost::make_shared<vulkan::frame::Swapchain>(logger(), device(),
        static_cast<uint32_t>(window->width()), static_cast<uint32_t>(window->height()), mine->format(),
        std::vector<VkPresentModeKHR>{ mine->presenting() }, surface);
    if (swapchain->valid() && swapchain->format() != mine->format()) {
        throw vulkan::device::Refused("Another window's surface does not offer the format the context draws in");
    }
    const boost::shared_ptr<Attached> attached = join(window, swapchain);
    attached_.push_back(attached);
    return attached;
}

/**
 **/
void WindowContext::detach(const boost::shared_ptr<Attached>& attached) {
    if (!attached || attached == own_) {
        return;
    }
    presenter_->leave(attached->chain_);
    std::erase(attached_, attached);
}

/**
 **/
void WindowContext::refresh(const boost::shared_ptr<Attached>& attached) {
    if (attached->chain_->holding()) {
        return;
    }
    const auto width = static_cast<uint32_t>(std::max(attached->window_->width(), 0));
    const auto height = static_cast<uint32_t>(std::max(attached->window_->height(), 0));
    if (!attached->chain_->stale() && (attached->swapchain_->valid() || !attached->swapchain_->roomFor(width, height))) {
        return;
    }
    // recreate() waits for the device, so no frame in flight still uses the old images
    attached->swapchain_->recreate(width, height);
    attached->chain_->reset();
    if (attached == own_) {
        // the swapchain's extent, not the window's. The surface may require an extent other
        // than the one requested, and everything sized against the swapchain has to match it
        describe(attached->swapchain_->format(), attached->swapchain_->extent());
    }
}

/**
 **/
void WindowContext::refresh() {
    refresh(own_);
    for (const boost::shared_ptr<Attached>& attached : attached_) {
        refresh(attached);
    }
}

};  // namespace v3d::render::realtime
