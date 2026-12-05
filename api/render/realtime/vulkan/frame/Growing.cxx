/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Growing.h"

#include <api/render/realtime/vulkan/device/Device.h>
#include <api/render/realtime/vulkan/memory/Buffer.h>
#include <api/render/realtime/vulkan/memory/BufferSpec.h>

#include <vulkan/vulkan.h>

#include <cstddef>
#include <vector>

#include "Ring.h"

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::render::realtime::vulkan::frame {

/**
 **/
Growing::Growing(const boost::shared_ptr<device::Device>& device, const boost::shared_ptr<Ring>& ring, const memory::BufferSpec& spec) :
    device_(device),
    ring_(ring),
    usage_(spec.usage),
    buffer_(boost::make_shared<memory::Buffer>(device, spec)) {
}

/**
 **/
bool Growing::reserve(const Need& need) {
    const VkDeviceSize bytes = need.bytes;
    const VkDeviceSize kept = need.kept;
    const VkDeviceSize size = buffer_->size();
    if (bytes <= size) {
        return false;
    }
    VkDeviceSize target = size > 0 ? size : 1;
    while (target < bytes) {
        target *= 2;
    }
    const boost::shared_ptr<memory::Buffer> grown = boost::make_shared<memory::Buffer>(device_, memory::BufferSpec{.usage = usage_, .bytes = target});
    if (kept > 0) {
        std::vector<unsigned char> copied(static_cast<std::size_t>(kept));
        buffer_->read(copied.data(), kept);
        grown->write(copied.data(), kept);
    }
    // the old buffer is held by the retirement until no frame in flight can still read it
    ring_->retire([old = buffer_]() {});
    buffer_ = grown;
    return true;
}

/**
 **/
const boost::shared_ptr<memory::Buffer>& Growing::buffer() const noexcept {
    return buffer_;
}

};  // namespace v3d::render::realtime::vulkan::frame
