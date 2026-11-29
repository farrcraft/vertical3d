/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/render/realtime/vulkan/device/Device.h>
#include <api/render/realtime/vulkan/memory/Buffer.h>

#include <vulkan/vulkan.h>

#include <cstddef>
#include <optional>

#include "Growing.h"
#include "PerFrame.h"
#include "Ring.h"

#include <boost/shared_ptr.hpp>

namespace v3d::render::realtime::vulkan::frame {

/**
 * Buffers that a renderer streams a frame's geometry through, with one set per frame in flight.
 *
 * Each claim() takes the next vertex and index buffer pair from the set of the frame being
 * recorded, as PerFrame hands them out. A frame holds as many pairs as it has claimed. A
 * renderer that an app creates reuses its buffers the same way as one the engine holds.
 *
 * Each buffer is Growing, so content that outgrows one replaces it with a larger one, and the old
 * one is retired through the Ring.
 **/
class StreamRing final {
 public:
    /**
     * One submission's buffers. The index buffer is null for geometry drawn without one.
     **/
    struct Geometry {
        boost::shared_ptr<memory::Buffer> vertices;
        boost::shared_ptr<memory::Buffer> indices;
    };

    /**
     * Sizes in bytes of a vertex buffer and an index buffer. Given to the constructor, they are
     * the starting sizes, and an index size of zero means no index buffers are made.
     **/
    struct Sizes {
        VkDeviceSize vertexBytes = 0;
        VkDeviceSize indexBytes = 0;
    };

    StreamRing(const boost::shared_ptr<device::Device>& device, const boost::shared_ptr<Ring>& ring, const Sizes& sizes);

    StreamRing(const StreamRing&) = delete;
    StreamRing& operator=(const StreamRing&) = delete;

    /**
     * Wait until the frame being recorded may write its buffers again, then take the next pair
     * of them, at least this large.
     **/
    Geometry claim(const Sizes& sizes);

    /**
     * @return how many buffer pairs are held across every frame in flight. Each slot holds as
     *         many as its busiest frame claimed, and the count does not grow with the number
     *         of frames run.
     **/
    std::size_t held() const noexcept;

 private:
    /**
     * One pair of buffers a frame claims. The index buffer is absent for a ring built with no
     * index size.
     **/
    struct Pair {
        Growing vertices;
        std::optional<Growing> indices;
    };

    boost::shared_ptr<device::Device> device_;
    boost::shared_ptr<Ring> ring_;
    VkDeviceSize vertexBytes_;
    VkDeviceSize indexBytes_;
    PerFrame<Pair> pairs_;
};

};  // namespace v3d::render::realtime::vulkan::frame
