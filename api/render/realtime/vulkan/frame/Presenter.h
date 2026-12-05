/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/log/Logger.h>
#include <api/render/realtime/vulkan/device/Device.h>

#include <vulkan/vulkan.h>

#include <cstdint>
#include <optional>
#include <vector>

#include "Ring.h"
#include "Swapchain.h"

#include <boost/shared_ptr.hpp>

namespace v3d::render::realtime::vulkan::frame {

/**
 * Takes each frame through acquire, record, submit and present, for every swapchain joined to
 * it, and owns the semaphores that order those steps.
 *
 * Every swapchain is joined as a Chain, and every Chain is treated alike. A frame acquires an
 * image of each Chain that has one to give, records into all of them with one command buffer,
 * and presents them with one submission and one present. A Chain with no image to give, as for
 * a minimized window, is left out of that frame, and the others are drawn without it. A frame
 * is skipped only when no Chain gives an image.
 *
 * Each Chain has a semaphore per frame in the Ring, which signals when its image is ready to
 * draw into, and a semaphore per swapchain image, which signals when drawing into it has
 * finished. The second kind is per image because a present waits on it, and a present is for
 * one image. The Ring also works without a Presenter, for drawing offscreen.
 *
 * present() submits the frame's commands. That submit signals the Ring's fence for the frame.
 *
 * An image acquired and not presented, because recording the frame threw, stays held by its
 * Chain. The next acquire() gives the held image again, rather than acquiring on a semaphore
 * whose signal is still pending.
 *
 * The Presenter never recreates a swapchain. A Chain whose swapchain no longer matches its
 * surface says so through stale(). Its owner recreates the swapchain at the window's new size,
 * then calls the Chain's reset().
 **/
class Presenter final {
 public:
    /**
     * What acquire() left the caller with.
     **/
    enum class Status : std::uint8_t {
        Ready,  /**< at least one Chain gave an image to draw into **/
        Skip    /**< no Chain gave an image, as when every window is minimized **/
    };

    /**
     * A swapchain presented in the Presenter's frames, and the semaphores that order its steps.
     **/
    class Chain final {
     public:
        /**
         * @throw std::runtime_error if its semaphores cannot be made
         **/
        Chain(const boost::shared_ptr<device::Device>& device, const boost::shared_ptr<Swapchain>& swapchain, uint32_t framesInFlight);
        ~Chain();

        Chain(const Chain&) = delete;
        Chain& operator=(const Chain&) = delete;

        /**
         * @return the swapchain presented
         **/
        boost::shared_ptr<Swapchain> swapchain() const noexcept;

        /**
         * @return whether the swapchain no longer matches its surface, and has to be recreated
         *         before it is drawn again. A recreate is followed by reset()
         **/
        bool stale() const noexcept;

        /**
         * Mark the swapchain to be recreated, as for a new present mode.
         **/
        void outdate() noexcept;

        /**
         * @return whether the Chain holds an image acquired and not yet presented. Its swapchain
         *         cannot be recreated until the image is presented
         **/
        bool holding() const noexcept;

        /**
         * Recreate the per-image semaphores after the swapchain is recreated.
         * @throw std::logic_error while holding()
         **/
        void reset();

     private:
        friend class Presenter;

        void destroyImageSync() noexcept;
        void destroySync() noexcept;

        boost::shared_ptr<device::Device> device_;
        boost::shared_ptr<Swapchain> swapchain_;
        std::vector<VkSemaphore> imageAvailable_;
        std::vector<VkSemaphore> renderFinished_;
        /**< the image acquired and not yet presented, and the slot of the semaphore it signals **/
        std::optional<uint32_t> held_;
        uint32_t heldSlot_;
        bool stale_;
    };

    /**
     * An image a Chain gave a frame.
     **/
    struct Taken {
        boost::shared_ptr<Chain> chain;
        uint32_t image;  /**< index into that swapchain's images and views **/
    };

    /**
     * The images a frame was given, and the buffer its commands are recorded into.
     **/
    struct Acquisition {
        Acquisition() noexcept;

        VkCommandBuffer commands;  /**< begun and ready to record into **/
        std::vector<Taken> taken;  /**< the image each Chain that had one gave, in the order joined **/
    };

    /**
     * @param logger
     * @param ring the frames in flight. Its device presents.
     **/
    Presenter(const boost::shared_ptr<v3d::log::Logger>& logger, const boost::shared_ptr<Ring>& ring);

    /**
     **/
    ~Presenter();

    Presenter(const Presenter&) = delete;
    Presenter& operator=(const Presenter&) = delete;

    /**
     * Join a swapchain, to be presented in each frame from the next.
     * @throw std::runtime_error if its semaphores cannot be made
     **/
    boost::shared_ptr<Chain> join(const boost::shared_ptr<Swapchain>& swapchain);

    /**
     * Stop presenting a swapchain. It waits for the device, so no submission still uses the
     * swapchain's semaphores when they go.
     **/
    void leave(const boost::shared_ptr<Chain>& chain);

    /**
     * Wait for the frame's previous submission to finish, take an image of each Chain that has
     * one, and begin the frame's command buffer. A Chain whose acquire finds it out of date is
     * marked stale and left out.
     * @param acquisition filled in when the status is Ready
     * @throw std::runtime_error if the device fails
     **/
    Status acquire(Acquisition* acquisition);

    /**
     * End the command buffer, submit it, and present each image taken. A Chain whose present
     * finds it out of date or suboptimal is marked stale.
     * @throw std::runtime_error if the submission or the present fails
     **/
    void present(const Acquisition& acquisition);

    /**
     * @return the Ring. Anything that keeps one resource per frame in flight indexes it by
     *         the Ring's frame().
     **/
    boost::shared_ptr<Ring> ring() const noexcept;

 private:
    /**
     * @return the image the Chain gives this frame, or nothing when it has none
     **/
    std::optional<uint32_t> take(Chain* chain);

    boost::shared_ptr<v3d::log::Logger> logger_;
    boost::shared_ptr<device::Device> device_;
    boost::shared_ptr<Ring> ring_;
    std::vector<boost::shared_ptr<Chain>> chains_;
};

};  // namespace v3d::render::realtime::vulkan::frame
