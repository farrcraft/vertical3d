/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/render/realtime/vulkan/device/Device.h>
#include <api/render/realtime/vulkan/memory/Buffer.h>
#include <api/render/realtime/vulkan/memory/BufferSpec.h>

#include <vulkan/vulkan.h>

#include "Ring.h"

#include <boost/shared_ptr.hpp>

namespace v3d::render::realtime::vulkan::frame {

/**
 * A host visible buffer that grows to hold what it is asked to.
 *
 * A buffer too small is replaced by one of double the size, doubled again until it fits. The
 * buffer replaced is retired through the Ring, so it is not destroyed while a frame in flight
 * may read it. Anything that names the buffer, such as a descriptor, is pointed at the new one
 * by the caller.
 **/
class Growing final {
 public:
    /**
     * @param device the device the buffer is allocated on
     * @param ring what a replaced buffer is retired through
     * @param spec what the buffer is bound as, and the size it starts at
     **/
    Growing(const boost::shared_ptr<device::Device>& device, const boost::shared_ptr<Ring>& ring, const memory::BufferSpec& spec);

    /**
     * How much a buffer has to hold, and how much of what it holds is kept.
     **/
    struct Need final {
        VkDeviceSize bytes = 0;  /**< how many bytes the buffer has to hold **/
        VkDeviceSize kept = 0;   /**< how many bytes from the front of the old buffer the new one starts with, for a frame that grows a buffer it has already written into **/
    };

    /**
     * Make the buffer hold at least what is needed.
     *
     * @return whether the buffer was replaced
     **/
    bool reserve(const Need& need);

    /**
     * @return the buffer, which reserve() may replace
     **/
    const boost::shared_ptr<memory::Buffer>& buffer() const noexcept;

 private:
    boost::shared_ptr<device::Device> device_;
    boost::shared_ptr<Ring> ring_;
    VkBufferUsageFlags usage_;
    boost::shared_ptr<memory::Buffer> buffer_;
};

};  // namespace v3d::render::realtime::vulkan::frame
