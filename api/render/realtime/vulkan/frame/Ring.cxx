/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Ring.h"

#include <api/render/realtime/vulkan/device/Device.h>
#include <api/render/realtime/vulkan/device/Result.h>

#include "CommandPool.h"
#include "Timings.h"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <utility>

#include <boost/make_shared.hpp>

namespace v3d::render::realtime::vulkan::frame {

/**
 **/
Ring::Ring(const boost::shared_ptr<device::Device>& device, uint32_t framesInFlight) :
    device_(device),
    framesInFlight_(framesInFlight > 0 ? framesInFlight : 1),
    frame_(0),
    begun_(0),
    retired_(framesInFlight_) {
    pool_ = boost::make_shared<CommandPool>(device_, device_->families().graphics);
    commands_ = pool_->allocate(framesInFlight_);
    timings_ = boost::make_shared<Timings>(device_, framesInFlight_);

    VkFenceCreateInfo fenceInfo{};
    fenceInfo.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
    // signalled, so the first frame does not wait on a submission that never happened
    fenceInfo.flags = VK_FENCE_CREATE_SIGNALED_BIT;

    for (uint32_t index = 0; index < framesInFlight_; index++) {
        VkFence fence = VK_NULL_HANDLE;
        const VkResult result = vkCreateFence(device_->handle(), &fenceInfo, nullptr, &fence);
        if (result != VK_SUCCESS) {
            // the destructor does not run for a constructor that throws, so the fences
            // already made are destroyed here
            for (VkFence made : inFlight_) {
                vkDestroyFence(device_->handle(), made, nullptr);
            }
            inFlight_.clear();
        }
        device::check(result, "Unable to create a vulkan fence");
        inFlight_.push_back(fence);
    }
}

/**
 **/
Ring::~Ring() {
    // nothing may be waiting on a fence when it is destroyed, and nothing retired may still
    // be read by a frame
    waitIdleNoThrow();
    retired_.flush();

    for (VkFence fence : inFlight_) {
        vkDestroyFence(device_->handle(), fence, nullptr);
    }
    inFlight_.clear();
}

/**
 **/
boost::shared_ptr<device::Device> Ring::device() const noexcept {
    return device_;
}

/**
 **/
uint32_t Ring::framesInFlight() const noexcept {
    return framesInFlight_;
}

/**
 **/
uint32_t Ring::frame() const noexcept {
    return frame_;
}

/**
 **/
void Ring::waitFrame() const {
    VkFence fence = inFlight_[frame_];
    const VkResult result = vkWaitForFences(device_->handle(), 1, &fence, VK_TRUE, UINT64_MAX);
    device::check(result, "Unable to wait on a vulkan frame fence");
}

/**
 **/
void Ring::waitIdle() const {
    const VkResult result = vkDeviceWaitIdle(device_->handle());
    device::check(result, "Unable to wait for the vulkan device to go idle");
}

/**
 **/
void Ring::waitIdleNoThrow() const noexcept {
    vkDeviceWaitIdle(device_->handle());
}

/**
 **/
void Ring::drain() noexcept {
    waitIdleNoThrow();
    retired_.flush();
}

/**
 **/
uint64_t Ring::begun() const noexcept {
    return begun_;
}

/**
 **/
void Ring::skip() noexcept {
    turns_++;
}

/**
 **/
uint64_t Ring::turns() const noexcept {
    return turns_;
}

/**
 **/
uint64_t Ring::recording() const noexcept {
    // between a submit and the next begin, items are queued for the frame about to be begun
    return pending_ ? begun_ : begun_ + 1;
}

/**
 **/
void Ring::retire(std::function<void()> destroy) {
    retired_.retire(recording(), std::move(destroy));
}

/**
 **/
std::size_t Ring::retiring() const noexcept {
    return retired_.pending();
}

/**
 **/
VkFence Ring::submitting() {
    pending_ = false;
    VkFence fence = inFlight_[frame_];
    const VkResult result = vkResetFences(device_->handle(), 1, &fence);
    device::check(result, "Unable to reset a vulkan frame fence");
    // what is written from here on is for the next frame
    turns_++;
    return fence;
}

/**
 **/
VkCommandBuffer Ring::begin() {
    waitFrame();

    VkCommandBuffer commands = commands_[frame_];
    VkResult result = vkResetCommandBuffer(commands, 0);
    device::check(result, "Unable to reset a vulkan command buffer");

    VkCommandBufferBeginInfo beginInfo{};
    beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;

    result = vkBeginCommandBuffer(commands, &beginInfo);
    device::check(result, "Unable to begin a vulkan command buffer");

    // a slot begun and never submitted, because recording threw, is begun again but not
    // counted again. Its frame never reached the device. Counting it twice would destroy a
    // retired object while the frame before it may still read it.
    const bool again = pending_;

    // what this slot timed the last time it was submitted is readable now its fence has signalled
    timings_->begin(commands, frame_, !again);

    // count only after every call that can throw. A begin() that threw has not moved past the
    // slot, and counting it would destroy retired objects a frame early
    if (!again) {
        begun_++;
        retired_.collect(begun_);
    }
    // counted when a slot is begun again too, so per-frame state keyed on turns() resets
    turns_++;
    pending_ = true;

    return commands;
}

/**
 **/
void Ring::advance() noexcept {
    frame_ = (frame_ + 1) % framesInFlight_;
}

/**
 **/
Timings& Ring::timings() noexcept {
    return *timings_;
}

};  // namespace v3d::render::realtime::vulkan::frame
