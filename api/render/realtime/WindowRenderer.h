/*
 * Vertical3D
 * Copyright (c) 2023 Joshua Farr (josh@farrcraft.com)
 */

#pragma once

#include <api/render/realtime/frame/Frame.h>
#include <api/render/realtime/frame/Present.h>
#include <api/render/realtime/frame/Recorder.h>
#include <api/render/realtime/vulkan/frame/Capture.h>
#include <api/render/realtime/vulkan/frame/DepthBuffer.h>
#include <api/render/realtime/vulkan/frame/FrameUniforms.h>
#include <api/render/realtime/vulkan/frame/Presenter.h>
#include <api/render/realtime/vulkan/memory/Allocator.h>
#include <api/type/Failure.h>
#include <api/window/Window.h>

#include <SDL3/SDL.h>

#include "WindowContext.h"

#include <expected>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

/**
 * The Vulkan realtime renderer: the renderer an app draws into a window with, and the device and
 * window contexts under it. Its library is linked as `v3d::render`.
 **/
namespace v3d::render::realtime {
/**
 * The renderer an app draws into a window with. It owns the window's device context and the
 * frame being built, and records and presents that frame. The same class serves 2D and 3D: a
 * 2D app differs only in what its passes ask for.
 *
 * It can draw to other windows too, each opened with open(). Every window is drawn by the one
 * device, so anything uploaded can be drawn in any of them. Each window has a frame of its own,
 * recorded and presented in the same renderFrame() as the renderer's own window. Each also has a
 * depth buffer of its own, made the first frame one of its passes tests depth.
 *
 * A call that the driver, the device or the platform can refuse, such as one that runs out of
 * memory or finds the device lost, returns why in a std::expected. A call made in the wrong
 * state throws.
 **/
class WindowRenderer final {
 public:
    /**
     * The flags a window has to be made with for the renderer to present to it. SDL loads the
     * Vulkan loader when a window with them is made, and makes a Vulkan surface only for one.
     **/
    static constexpr SDL_WindowFlags WINDOW_FLAGS = SDL_WINDOW_VULKAN;

    /**
     * Another window the renderer draws to, and the frame being built for it.
     **/
    class Output final {
     public:
        /**
         * The frame being built for the window's next present, as frame() is for the
         * renderer's own window. Its first pass is a colour pass named colourPass.
         **/
        boost::shared_ptr<frame::Frame> frame() const;

        /**
         * @return the window drawn to
         **/
        boost::shared_ptr<v3d::window::Window> window() const;

        /**
         * @return the depth buffer the window's passes test against, the size of its swapchain,
         *         or null before one of them has tested depth
         **/
        boost::shared_ptr<vulkan::frame::DepthBuffer> depth() const;

     private:
        friend class WindowRenderer;

        boost::shared_ptr<WindowContext::Attached> attached_;
        boost::shared_ptr<frame::Frame> frame_;
        // made the first frame a pass tests depth, and again at each new size of the swapchain
        boost::shared_ptr<vulkan::frame::DepthBuffer> depth_;
    };

    /**
     * @param logger
     * @param preferred the colour format to present through. An app whose shaders write
     *        linear light names one here. Leaving it undefined selects the display space
     *        (UNORM) default.
     * @param allocations how the device finds memory for its buffers and images. Suballocated
     *        unless an app asks for one allocation per resource.
     **/
    explicit WindowRenderer(const boost::shared_ptr<v3d::log::Logger>& logger, VkFormat preferred = VK_FORMAT_UNDEFINED,
        vulkan::memory::Allocator::Kind allocations = vulkan::memory::Allocator::Kind::Suballocated);

    WindowRenderer(const WindowRenderer&) = delete;
    WindowRenderer& operator=(const WindowRenderer&) = delete;

    /**
     * Build the device context for a created window, and the frame with its colour pass.
     *
     * @return why there is no context: there is no Vulkan loader, no device can present to the
     *         window, or the device refused what the context needs
     * @throw std::runtime_error if the window is not created
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> initialize(const boost::shared_ptr<v3d::window::Window>& window);

    /**
     * Wait for everything in flight before the device and the window go away. Every window
     * open() opened is closed first.
     **/
    void shutdown();

    /**
     * Draw to another window too, from the next renderFrame().
     *
     * @return what is drawn to the window, or why not: the device cannot present to it in the
     *         renderer's format, or the device refused what the window needs
     * @throw std::logic_error before initialize()
     * @throw std::runtime_error if the window has not been created
     **/
    [[nodiscard]] std::expected<boost::shared_ptr<Output>, v3d::type::Failure> open(const boost::shared_ptr<v3d::window::Window>& window);

    /**
     * Stop drawing to a window open() opened. It waits for the device, so the window can be
     * destroyed once this returns.
     **/
    void close(const boost::shared_ptr<Output>& output);

    /**
     * Record the frame that has been built up, present it, and empty it ready for the
     * next one. Rebuilds the swapchain when the window has changed size underneath it,
     * and draws nothing at all while the window has no area.
     *
     * @return why the frame failed: the device refused it, as when it is lost or out of
     *         memory, or a capture asked for could not be taken or written. A frame refused
     *         after it took its images can be followed by another, which draws into them
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> renderFrame();

    /**
     * Write the next frame that is presented to a png.
     *
     * The frame is copied after it is recorded and before it is presented, so the file holds
     * exactly what reached the window. A frame that is skipped, because the window has no area
     * or the swapchain is being recreated, keeps the request for the next one that presents.
     * Once a frame has tried to write the file the request is cleared, and the renderFrame()
     * that tried returns why a write failed.
     *
     * The frame waits for the device to go idle before it reads the copy back, so a frame that
     * is captured does not overlap the next one.
     *
     * @param path where the png is written
     * @return why nothing is requested: the swapchain's images cannot be copied out of because
     *         the surface does not allow it
     * @throw std::logic_error before initialize()
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> capture(std::string_view path);

    /**
     * Ask for how the window's images are presented, which is a settings screen's vsync.
     *
     * Before initialize(), the swapchain is built with it. After, the next renderFrame()
     * rebuilds the swapchain to take it, as a resize does, and draws nothing that frame. The
     * default is Present::Uncapped. A driver need not offer every mode, so presenting() says
     * which was granted.
     **/
    void present(frame::Present present);

    /**
     * @return the present mode the swapchain was granted, or the one requested before
     *         initialize(). A request not yet taken by renderFrame() is not reported until it is
     **/
    frame::Present presenting() const noexcept;

    /**
     * Whether there is a frame worth building, and how big it is.
     *
     * A minimized window has no area, and a canvas with none has no projection to build
     * geometry against. When this returns false, it has already called renderFrame() for the
     * empty frame, so the caller draws nothing and returns.
     *
     * No resize event reaches a renderer, so this is also where an app learns that the
     * window it is drawing into has changed size.
     *
     * @param size where the window's size in pixels is written, when there is a frame
     * @return false when the frame was skipped, or why the empty frame renderFrame() presented
     *         failed
     **/
    [[nodiscard]] std::expected<bool, v3d::type::Failure> beginFrame(glm::ivec2* size);

    /**
     * The frame being built for the next present. Passes and draw items are added to
     * this during a tick, and recorded in one step by renderFrame().
     **/
    boost::shared_ptr<frame::Frame> frame() const;

    /**
     * How long the device spent on each pass of a frame, by the pass's name. The numbers are
     * framesInFlight frames old, and the list is empty on a device that writes no timestamps.
     **/
    const std::vector<vulkan::frame::Timings::Timing>& timings() const;

    /**
     * The colour the frame's first pass clears to.
     **/
    void clearColour(const glm::vec4& colour);

    /**
     * The batched quad primitive that all 2D drawing goes through. An app fills a Canvas during
     * its tick and hands both to this.
     **/
    boost::shared_ptr<renderer::Quad> quads() const;

    /**
     * @return where a texture is uploaded and made a material, or null before initialize()
     **/
    boost::shared_ptr<resource::Textures> textures() const;

    /**
     * The world space line primitive. An app fills a canvas::Line during its tick and hands
     * both to this.
     *
     * Built on the first call rather than at startup, so an app that draws no lines pays
     * nothing for it.
     **/
    boost::shared_ptr<renderer::Line> lines();

    /**
     * The world space quad primitive. An app fills a canvas::World during its tick and hands
     * both to this.
     *
     * Built on the first call rather than at startup, so an app that draws none pays
     * nothing for it.
     **/
    boost::shared_ptr<renderer::World> worldQuads();

    /**
     * The name of the pass every frame has, for an app adding items to it directly.
     **/
    static const char* const colourPass;

    boost::shared_ptr<DeviceContext> context();

 private:
    static constexpr glm::vec4 DEFAULT_CLEAR_COLOUR{0.06F, 0.07F, 0.10F, 1.0F};

    /**
     * Record the frame of the window that gave an image into that image, with the frame's
     * commands.
     **/
    void record(VkCommandBuffer commands, const vulkan::frame::Presenter::Taken& taken, vulkan::frame::FrameUniforms* uniforms);

    /**
     * Drop what the frame collected, whether or not the frame was recorded.
     **/
    void endFrame();

    /**
     * Record and present the frame, as renderFrame() does, letting a refusal escape.
     **/
    std::expected<void, v3d::type::Failure> drawFrame();

    boost::shared_ptr<v3d::log::Logger> logger_;
    /**< declared before the context, so the context and the surface it holds go first **/
    boost::shared_ptr<v3d::window::Window> window_;
    boost::shared_ptr<WindowContext> context_;
    boost::shared_ptr<frame::Frame> frame_;
    std::vector<boost::shared_ptr<Output>> outputs_;
    glm::vec4 clearColour_;
    /**< the format initialize() requests for the swapchain. The surface decides which it gets **/
    VkFormat preferred_;
    /**< what initialize() builds the device's allocator as **/
    vulkan::memory::Allocator::Kind allocations_;
    /**< the present mode initialize() asks for **/
    frame::Present present_;
    /**< a present mode asked for since initialize(), which the next renderFrame() takes **/
    std::optional<frame::Present> pendingPresent_;
    /**< made by the first capture() and kept, so its readback buffer is reused **/
    boost::shared_ptr<vulkan::frame::Capture> capture_;
    /**< where the next presented frame is written, or empty when none is asked for **/
    std::string capturePath_;
};
};  // namespace v3d::render::realtime
