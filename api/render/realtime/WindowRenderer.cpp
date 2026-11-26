/*
 * Vertical3D
 * Copyright (c) 2023 Joshua Farr (josh@farrcraft.com)
 */

#include "WindowRenderer.h"

#include <api/log/Logger.h>
#include <api/render/realtime/vulkan/device/Result.h>
#include <api/render/realtime/vulkan/frame/Capture.h>
#include <api/render/realtime/vulkan/frame/DepthBuffer.h>
#include <api/render/realtime/vulkan/frame/FrameUniforms.h>
#include <api/render/realtime/vulkan/frame/Presenter.h>
#include <api/render/realtime/frame/Recorder.h>
#include <api/render/realtime/vulkan/frame/Timings.h>
#include <api/render/realtime/vulkan/memory/Allocator.h>
#include <api/render/realtime/renderer/Line.h>
#include <api/render/realtime/renderer/Quad.h>
#include <api/render/realtime/renderer/World.h>
#include <api/type/Failure.h>
#include <api/window/Window.h>

#include "DeviceContext.h"
#include <api/render/realtime/frame/Frame.h>
#include <api/render/realtime/frame/Present.h>
#include <api/render/realtime/resource/Textures.h>
#include "WindowContext.h"

#include <algorithm>
#include <cstdint>
#include <expected>
#include <format>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <boost/make_shared.hpp>

namespace v3d::render::realtime {

const char* const WindowRenderer::colourPass = "colour";

/**
 **/
WindowRenderer::WindowRenderer(const boost::shared_ptr<v3d::log::Logger>& logger, VkFormat preferred,
    vulkan::memory::Allocator::Kind allocations) :
    logger_(logger),
    clearColour_(DEFAULT_CLEAR_COLOUR),
    preferred_(preferred),
    allocations_(allocations),
    present_(frame::Present::Uncapped) {
}

/**
 **/
std::expected<void, v3d::type::Failure> WindowRenderer::initialize(const boost::shared_ptr<v3d::window::Window>& window) {
    // the context can only be built once there is a created window to take a device from
    try {
        context_ = boost::make_shared<WindowContext>(logger_, window, preferred_, allocations_, present_);
    } catch (const vulkan::device::Refused& refused) {
        return v3d::type::fail(refused.what());
    }
    window_ = window;
    pendingPresent_.reset();

    frame_ = boost::make_shared<frame::Frame>();
    frame_->pass(colourPass)->clearColour(clearColour_);
    return {};
}

/**
 **/
void WindowRenderer::shutdown() {
    while (!outputs_.empty()) {
        close(outputs_.back());
    }
    if (context_) {
        // every submitted frame has to finish before the swapchain, the device and the
        // window are destroyed
        context_->ring()->waitIdleNoThrow();
    }
    // the context must be destroyed before the window. The context owns the device, which
    // holds the surface made for the window, and a surface has to go before its window does.
    // assigned null rather than calling frame_.reset(), which reads like Frame::reset()
    frame_ = nullptr;
    // the capture's readback buffer belongs to the device the context owns
    capture_.reset();
    capturePath_.clear();
    context_.reset();
    window_.reset();
}

/**
 **/
boost::shared_ptr<frame::Frame> WindowRenderer::Output::frame() const {
    return frame_;
}

/**
 **/
boost::shared_ptr<v3d::window::Window> WindowRenderer::Output::window() const {
    return attached_->window();
}

/**
 **/
boost::shared_ptr<vulkan::frame::DepthBuffer> WindowRenderer::Output::depth() const {
    return depth_;
}

/**
 **/
std::expected<boost::shared_ptr<WindowRenderer::Output>, v3d::type::Failure> WindowRenderer::open(
    const boost::shared_ptr<v3d::window::Window>& window) {
    if (!context_) {
        throw std::logic_error("A renderer opens another window only once it is initialized");
    }
    boost::shared_ptr<WindowContext::Attached> attached;
    try {
        attached = context_->attach(window);
    } catch (const vulkan::device::Refused& refused) {
        return v3d::type::fail(refused.what());
    }
    boost::shared_ptr<Output> output = boost::make_shared<Output>();
    output->attached_ = attached;
    output->frame_ = boost::make_shared<frame::Frame>();
    output->frame_->pass(colourPass)->clearColour(clearColour_);
    outputs_.push_back(output);
    return output;
}

/**
 **/
void WindowRenderer::close(const boost::shared_ptr<Output>& output) {
    if (!output || !context_) {
        return;
    }
    context_->detach(output->attached_);
    std::erase(outputs_, output);
}

/**
 **/
boost::shared_ptr<DeviceContext> WindowRenderer::context() {
    return context_;
}

/**
 **/
boost::shared_ptr<frame::Frame> WindowRenderer::frame() const {
    return frame_;
}

/**
 **/
const std::vector<vulkan::frame::Timings::Timing>& WindowRenderer::timings() const {
    static const std::vector<vulkan::frame::Timings::Timing> none;
    return context_ ? context_->ring()->timings().last() : none;
}

/**
 **/
boost::shared_ptr<renderer::Quad> WindowRenderer::quads() const {
    return context_ ? context_->quads() : boost::shared_ptr<renderer::Quad>();
}

/**
 **/
boost::shared_ptr<resource::Textures> WindowRenderer::textures() const {
    return context_ ? context_->textures() : boost::shared_ptr<resource::Textures>();
}

/**
 **/
boost::shared_ptr<renderer::Line> WindowRenderer::lines() {
    return context_ ? context_->lines() : boost::shared_ptr<renderer::Line>();
}

/**
 **/
boost::shared_ptr<renderer::World> WindowRenderer::worldQuads() {
    return context_ ? context_->worldQuads() : boost::shared_ptr<renderer::World>();
}

/**
 **/
void WindowRenderer::clearColour(const glm::vec4& colour) {
    clearColour_ = colour;
    if (frame_) {
        frame_->pass(colourPass)->clearColour(colour);
    }
}

/**
 **/
std::expected<void, v3d::type::Failure> WindowRenderer::capture(std::string_view path) {
    if (!context_) {
        throw std::logic_error("A renderer captures a frame only once it is initialized");
    }
    if (!context_->swapchain()->copyable()) {
        return v3d::type::fail("The window's surface does not let its images be copied out of");
    }
    if (!capture_) {
        capture_ = boost::make_shared<vulkan::frame::Capture>(context_->device(), context_->ring(), logger_);
    }
    capturePath_ = path;
    return {};
}

/**
 **/
std::expected<bool, v3d::type::Failure> WindowRenderer::beginFrame(glm::ivec2* size) {
    const boost::shared_ptr<v3d::window::Window> target = window_;
    const int width = target ? target->width() : 0;
    const int height = target ? target->height() : 0;
    if (width <= 0 || height <= 0) {
        if (std::expected<void, v3d::type::Failure> rendered = renderFrame(); !rendered) {
            return std::unexpected(std::move(rendered.error()));
        }
        return false;
    }
    if (size != nullptr) {
        *size = glm::ivec2(width, height);
    }
    return true;
}

/**
 **/
void WindowRenderer::present(frame::Present present) {
    present_ = present;
    if (context_) {
        pendingPresent_ = present;
    }
}

/**
 **/
frame::Present WindowRenderer::presenting() const noexcept {
    return context_ ? frame::granted(context_->swapchain()->presenting()) : present_;
}

/**
 **/
std::expected<void, v3d::type::Failure> WindowRenderer::renderFrame() {
    if (!context_ || !frame_) {
        return {};
    }
    try {
        return drawFrame();
    } catch (const vulkan::device::Refused& refused) {
        return v3d::type::fail(refused.what());
    }
}

/**
 **/
std::expected<void, v3d::type::Failure> WindowRenderer::drawFrame() {
    if (pendingPresent_) {
        // a new present mode needs a new swapchain. It is built here, at the start of a frame,
        // so that nothing is rebuilt while a tick is building the frame
        context_->present(*pendingPresent_);
        pendingPresent_.reset();
        context_->ring()->skip();
        endFrame();
        return {};
    }

    const boost::shared_ptr<vulkan::frame::Presenter> presenter = context_->presenter();

    vulkan::frame::Presenter::Acquisition acquisition;
    if (presenter->acquire(&acquisition) == vulkan::frame::Presenter::Status::Skip) {
        // no window has an image to draw into, as when every one is minimized or each is being
        // recreated at a new size
        context_->ring()->skip();
        endFrame();
        return {};
    }

    const boost::shared_ptr<vulkan::frame::FrameUniforms> uniforms = context_->frameUniforms();
    const boost::shared_ptr<WindowContext::Attached> own = context_->own();
    std::optional<uint32_t> ownImage;
    for (const vulkan::frame::Presenter::Taken& taken : acquisition.taken) {
        if (taken.chain == own->chain()) {
            ownImage = taken.image;
        }
        record(acquisition.commands, taken, uniforms.get());
    }

    // a swapchain recreated since the request may have lost TRANSFER_SRC, and Capture throws
    // for that. A frame that does not draw the renderer's own window keeps the request
    const boost::shared_ptr<vulkan::frame::Swapchain> swapchain = own->swapchain();
    const bool capturing = !capturePath_.empty() && ownImage && swapchain->copyable();
    std::expected<void, v3d::type::Failure> captured;
    if (!capturePath_.empty() && ownImage && !capturing) {
        captured = v3d::type::fail(std::format("Cannot capture a frame to {}: the window's surface no longer lets its images be copied out of",
            capturePath_));
        capturePath_.clear();
    }
    if (capturing) {
        // after Recorder::record, which leaves the image in PRESENT_SRC as the copy expects
        capture_->record(acquisition.commands, *swapchain, *ownImage);
    }

    // present() submits even when a swapchain is out of date, so a capture recorded into the
    // frame is written either way
    presenter->present(acquisition);

    if (capturing) {
        context_->ring()->waitIdle();
        captured = capture_->write(capturePath_);
        capturePath_.clear();
    }

    endFrame();
    return captured;
}

/**
 **/
void WindowRenderer::record(VkCommandBuffer commands, const vulkan::frame::Presenter::Taken& taken, vulkan::frame::FrameUniforms* uniforms) {
    const vulkan::frame::Swapchain& chain = *taken.chain->swapchain();
    frame::Recorder::Target target;
    target.image = chain.images()[taken.image];
    target.view = chain.views()[taken.image];
    target.extent = chain.extent();
    target.format = chain.format();

    boost::shared_ptr<frame::Frame> frame;
    boost::shared_ptr<vulkan::frame::DepthBuffer> depth;
    if (taken.chain == context_->own()->chain()) {
        frame = frame_;
        // the depth buffer is allocated the first frame a pass asks for one, so an app that
        // never depth tests never pays for a full screen image it does not read
        if (frame->swapchainDepth()) {
            depth = context_->depth();
        }
    } else {
        const auto opened = std::ranges::find_if(outputs_, [&taken](const boost::shared_ptr<Output>& output) {
            return output->attached_->chain() == taken.chain;
        });
        if (opened == outputs_.end()) {
            return;
        }
        Output& output = **opened;
        frame = output.frame_;
        if (frame->swapchainDepth()) {
            const VkExtent2D& had = output.depth_ ? output.depth_->extent() : VkExtent2D{ 0, 0 };
            if (had.width != target.extent.width || had.height != target.extent.height) {
                // a frame in flight may still be testing against the old one
                const boost::shared_ptr<vulkan::frame::DepthBuffer> outgrown = output.depth_;
                output.depth_ = boost::make_shared<vulkan::frame::DepthBuffer>(context_->device(), target.extent.width, target.extent.height);
                context_->ring()->retire([outgrown]() {});
            }
            depth = output.depth_;
        }
    }
    if (depth && depth->valid()) {
        target.depthImage = depth->image();
        target.depthView = depth->view();
        target.depthFormat = depth->format();
    }
    frame::Recorder::record(commands, *frame, target, *context_->resources(), uniforms, &context_->ring()->timings());
}

/**
 **/
void WindowRenderer::endFrame() {
    frame_->reset();
    for (const boost::shared_ptr<Output>& output : outputs_) {
        output->frame_->reset();
    }
    // a window whose swapchain went out of date, or that has an area again, is drawn into a
    // new swapchain from the next frame
    context_->refresh();
}

};  // namespace v3d::render::realtime
