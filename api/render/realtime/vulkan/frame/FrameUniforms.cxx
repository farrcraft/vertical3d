/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "FrameUniforms.h"

#include <api/render/realtime/vulkan/device/Device.h>
#include <api/render/realtime/vulkan/memory/Buffer.h>
#include <api/render/realtime/vulkan/memory/BufferSpec.h>
#include <api/render/realtime/vulkan/pipeline/DescriptorPool.h>

#include "Ring.h"

#include <cstddef>
#include <cstdint>
#include <vector>

#include <boost/make_shared.hpp>

namespace v3d::render::realtime::vulkan::frame {

/**
 **/
FrameUniforms::Camera::Camera() noexcept :
view(1.0F),
projection(1.0F),
viewProjection(1.0F),
viewport(0.0F, 0.0F, 0.0F, 0.0F) {
}

/**
 **/
FrameUniforms::Slot::Slot() noexcept :
set(VK_NULL_HANDLE) {
}

/**
 **/
FrameUniforms::FrameUniforms(const boost::shared_ptr<device::Device>& device, const boost::shared_ptr<Ring>& ring) :
    device_(device),
    ring_(ring) {
    VkDescriptorSetLayoutBinding camera{};
    camera.binding = 0;
    camera.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    camera.descriptorCount = 1;
    // a fragment shader needs the camera too, for a view direction or to reconstruct a
    // position, so both stages see it
    camera.stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
    pool_ = boost::make_shared<pipeline::DescriptorPool>(device_, ring, std::vector<VkDescriptorSetLayoutBinding>{camera},
        poolSize, "per frame");

    slots_.resize(ring->framesInFlight() > 0 ? ring->framesInFlight() : 1);
}

/**
 **/
FrameUniforms::Slot FrameUniforms::addSlot() {
    Slot slot;
    slot.set = pool_->allocate();
    slot.buffer = boost::make_shared<memory::Buffer>(device_, memory::BufferSpec{.usage = VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT, .bytes = sizeof(Camera)});

    VkDescriptorBufferInfo buffer{};
    buffer.buffer = slot.buffer->handle();
    buffer.offset = 0;
    buffer.range = sizeof(Camera);

    VkWriteDescriptorSet write{};
    write.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    write.dstSet = slot.set;
    write.dstBinding = 0;
    write.descriptorCount = 1;
    write.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    write.pBufferInfo = &buffer;

    // the set points at the buffer permanently. A frame writes the buffer's contents, not the
    // descriptor
    vkUpdateDescriptorSets(device_->handle(), 1, &write, 0, nullptr);

    return slot;
}

/**
 **/
VkDescriptorSetLayout FrameUniforms::layout() const noexcept {
    return pool_->layout();
}

/**
 **/
VkDescriptorSet FrameUniforms::write(const Camera& camera) {
    // a new frame turn is a new frame, or an abandoned one begun again, and writes from the front
    if (ring_->turns() != counted_) {
        counted_ = ring_->turns();
        cursor_ = 0;
    }

    std::vector<Slot>& ring = slots_[ring_->frame() % slots_.size()];
    if (cursor_ >= ring.size()) {
        ring.push_back(addSlot());
    }

    const Slot& slot = ring[cursor_];
    cursor_++;

    slot.buffer->write(&camera, sizeof(camera));
    return slot.set;
}

/**
 **/
std::size_t FrameUniforms::held() const noexcept {
    std::size_t count = 0;
    for (const std::vector<Slot>& frame : slots_) {
        count += frame.size();
    }
    return count;
}

};  // namespace v3d::render::realtime::vulkan::frame
