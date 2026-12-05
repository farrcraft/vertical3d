/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Presenter.h"

#include <api/log/Logger.h>
#include <api/render/realtime/vulkan/device/Device.h>
#include <api/render/realtime/vulkan/device/Result.h>

#include "Ring.h"
#include "Swapchain.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <vector>

#include <boost/make_shared.hpp>

namespace v3d::render::realtime::vulkan::frame {

namespace {

/**
 * @return a new semaphore
 * @throw std::runtime_error if it cannot be made
 **/
VkSemaphore semaphore(VkDevice device) {
    VkSemaphoreCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
    VkSemaphore made = VK_NULL_HANDLE;
    const VkResult result = vkCreateSemaphore(device, &info, nullptr, &made);
    device::check(result, "Unable to create a vulkan semaphore");
    return made;
}

};  // namespace

/**
 **/
Presenter::Acquisition::Acquisition() noexcept :
commands(VK_NULL_HANDLE) {
}

/**
 **/
Presenter::Chain::Chain(const boost::shared_ptr<device::Device>& device, const boost::shared_ptr<Swapchain>& swapchain, uint32_t framesInFlight) :
device_(device),
swapchain_(swapchain),
heldSlot_(0),
stale_(false) {
    try {
        // one per frame in flight, not per swapchain image. The acquire needs the semaphore
        // before it returns the image index, so the Ring's frame() indexes it
        for (uint32_t index = 0; index < framesInFlight; index++) {
            imageAvailable_.push_back(semaphore(device_->handle()));
        }
        reset();
    } catch (...) {
        // nothing runs the destructor of an object whose constructor threw, so the semaphores
        // made before the failure are destroyed here
        destroySync();
        throw;
    }
}

/**
 **/
Presenter::Chain::~Chain() {
    destroySync();
}

/**
 **/
boost::shared_ptr<Swapchain> Presenter::Chain::swapchain() const noexcept {
    return swapchain_;
}

/**
 **/
bool Presenter::Chain::stale() const noexcept {
    return stale_;
}

/**
 **/
void Presenter::Chain::outdate() noexcept {
    stale_ = true;
}

/**
 **/
bool Presenter::Chain::holding() const noexcept {
    return held_.has_value();
}

/**
 **/
void Presenter::Chain::reset() {
    if (held_) {
        throw std::logic_error("A swapchain is recreated only once the image it gave a frame is presented");
    }
    destroyImageSync();
    for (std::size_t index = 0; index < swapchain_->length(); index++) {
        renderFinished_.push_back(semaphore(device_->handle()));
    }
    stale_ = false;
}

/**
 **/
void Presenter::Chain::destroyImageSync() noexcept {
    for (VkSemaphore each : renderFinished_) {
        vkDestroySemaphore(device_->handle(), each, nullptr);
    }
    renderFinished_.clear();
}

/**
 **/
void Presenter::Chain::destroySync() noexcept {
    destroyImageSync();
    for (VkSemaphore each : imageAvailable_) {
        vkDestroySemaphore(device_->handle(), each, nullptr);
    }
    imageAvailable_.clear();
}

/**
 **/
Presenter::Presenter(const boost::shared_ptr<v3d::log::Logger>& logger, const boost::shared_ptr<Ring>& ring) :
    logger_(logger),
    device_(ring->device()),
    ring_(ring) {
}

/**
 **/
Presenter::~Presenter() {
    // no submission may still use a semaphore when it is destroyed. The Ring destroys its own
    // fences, and outlives the Presenter because the Presenter holds it
    ring_->waitIdleNoThrow();
    chains_.clear();
}

/**
 **/
boost::shared_ptr<Ring> Presenter::ring() const noexcept {
    return ring_;
}

/**
 **/
boost::shared_ptr<Presenter::Chain> Presenter::join(const boost::shared_ptr<Swapchain>& swapchain) {
    const boost::shared_ptr<Chain> chain = boost::make_shared<Chain>(device_, swapchain, ring_->framesInFlight());
    chains_.push_back(chain);
    return chain;
}

/**
 **/
void Presenter::leave(const boost::shared_ptr<Chain>& chain) {
    ring_->waitIdle();
    std::erase(chains_, chain);
}

/**
 **/
std::optional<uint32_t> Presenter::take(Chain* chain) {
    if (chain->held_) {
        // acquired for a frame whose recording threw. Its semaphore is still to be waited on
        return chain->held_;
    }
    // a window with no area has no swapchain to draw into
    if (chain->stale_ || !chain->swapchain_->valid() || chain->renderFinished_.empty()) {
        return std::nullopt;
    }
    uint32_t image = 0;
    const VkResult result = vkAcquireNextImageKHR(device_->handle(), chain->swapchain_->handle(), UINT64_MAX,
        chain->imageAvailable_[ring_->frame()], VK_NULL_HANDLE, &image);
    if (result == VK_ERROR_OUT_OF_DATE_KHR) {
        // the semaphore was not signalled, so nothing is left waiting by giving up here
        chain->stale_ = true;
        return std::nullopt;
    }
    device::check(result, "Unable to acquire a vulkan swapchain image", VK_SUBOPTIMAL_KHR);
    // a suboptimal image is drawn and presented, and the swapchain recreated after
    chain->stale_ = result == VK_SUBOPTIMAL_KHR;
    chain->held_ = image;
    chain->heldSlot_ = ring_->frame();
    return image;
}

/**
 **/
Presenter::Status Presenter::acquire(Acquisition* acquisition) {
    // wait before acquiring, not in begin(). The acquire signals this frame's semaphore, and
    // that semaphore may still be in use by the frame's last submission until it completes.
    // begin() waits again, but a signalled fence returns at once. Only the submit unsignals
    // the fence, so a frame skipped below leaves the ring unchanged
    ring_->waitFrame();

    acquisition->taken.clear();
    for (const boost::shared_ptr<Chain>& chain : chains_) {
        const std::optional<uint32_t> image = take(chain.get());
        if (image) {
            acquisition->taken.push_back({ .chain = chain, .image = *image });
        }
    }
    if (acquisition->taken.empty()) {
        return Status::Skip;
    }
    acquisition->commands = ring_->begin();
    return Status::Ready;
}

/**
 **/
void Presenter::present(const Acquisition& acquisition) {
    VkResult result = vkEndCommandBuffer(acquisition.commands);
    device::check(result, "Unable to end a vulkan command buffer");

    std::vector<VkSemaphoreSubmitInfo> waits;
    std::vector<VkSemaphoreSubmitInfo> signals;
    std::vector<VkSemaphore> finished;
    std::vector<VkSwapchainKHR> chains;
    std::vector<uint32_t> images;
    for (const Taken& taken : acquisition.taken) {
        const Chain& chain = *taken.chain;
        VkSemaphoreSubmitInfo wait{};
        wait.sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO;
        wait.semaphore = chain.imageAvailable_[chain.heldSlot_];
        // nothing before the colour attachment write needs the image, so only that stage waits
        wait.stageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
        waits.push_back(wait);

        VkSemaphoreSubmitInfo signal{};
        signal.sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO;
        signal.semaphore = chain.renderFinished_[taken.image];
        // ALL_COMMANDS, not COLOR_ATTACHMENT_OUTPUT. The command buffer ends with the layout
        // transition into PRESENT_SRC, whose destination scope is the bottom of the pipe. A
        // semaphore signalled at COLOR_ATTACHMENT_OUTPUT does not wait for that transition, and
        // synchronization validation reports PRESENT_AFTER_WRITE. Presentation is not a pipeline
        // stage, so no narrower stage covers it.
        signal.stageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;
        signals.push_back(signal);

        finished.push_back(signal.semaphore);
        chains.push_back(chain.swapchain_->handle());
        images.push_back(taken.image);
    }

    VkCommandBufferSubmitInfo commands{};
    commands.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO;
    commands.commandBuffer = acquisition.commands;

    VkSubmitInfo2 submit{};
    submit.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2;
    submit.waitSemaphoreInfoCount = static_cast<uint32_t>(waits.size());
    submit.pWaitSemaphoreInfos = waits.data();
    submit.commandBufferInfoCount = 1;
    submit.pCommandBufferInfos = &commands;
    submit.signalSemaphoreInfoCount = static_cast<uint32_t>(signals.size());
    submit.pSignalSemaphoreInfos = signals.data();

    // signals the Ring's fence for this frame. The Ring waits on it before reusing the slot
    result = vkQueueSubmit2(device_->graphicsQueue(), 1, &submit, ring_->submitting());
    device::check(result, "Unable to submit a vulkan frame");

    // each swapchain's own result, so one window out of date does not hide another's
    std::vector<VkResult> results(chains.size(), VK_SUCCESS);
    VkPresentInfoKHR presentInfo{};
    presentInfo.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
    presentInfo.waitSemaphoreCount = static_cast<uint32_t>(finished.size());
    presentInfo.pWaitSemaphores = finished.data();
    presentInfo.swapchainCount = static_cast<uint32_t>(chains.size());
    presentInfo.pSwapchains = chains.data();
    presentInfo.pImageIndices = images.data();
    presentInfo.pResults = results.data();

    result = vkQueuePresentKHR(device_->presentQueue(), &presentInfo);
    // the submit waited on every image's semaphore, so no Chain holds an image any longer,
    // whether or not its present succeeded
    for (std::size_t index = 0; index < acquisition.taken.size(); index++) {
        Chain& chain = *acquisition.taken[index].chain;
        chain.held_.reset();
        if (results[index] == VK_ERROR_OUT_OF_DATE_KHR || results[index] == VK_SUBOPTIMAL_KHR) {
            chain.stale_ = true;
        }
    }

    ring_->advance();

    // the call's result covers every swapchain, and each one's own result has marked it stale
    if (result != VK_SUBOPTIMAL_KHR && result != VK_ERROR_OUT_OF_DATE_KHR) {
        device::check(result, "Unable to present a vulkan swapchain image");
    }
}

};  // namespace v3d::render::realtime::vulkan::frame
