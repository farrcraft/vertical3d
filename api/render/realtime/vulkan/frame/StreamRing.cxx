/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "StreamRing.h"

#include <api/render/realtime/vulkan/device/Device.h>
#include <api/render/realtime/vulkan/memory/BufferSpec.h>

#include <cstddef>
#include <optional>

#include "Ring.h"


namespace v3d::render::realtime::vulkan::frame {

/**
 **/
StreamRing::StreamRing(const boost::shared_ptr<device::Device>& device, const boost::shared_ptr<Ring>& ring, const Sizes& sizes) :
    device_(device),
    ring_(ring),
    vertexBytes_(sizes.vertexBytes),
    indexBytes_(sizes.indexBytes),
    pairs_(ring) {
}

/**
 **/
StreamRing::Geometry StreamRing::claim(const Sizes& sizes) {
    // the device may still be reading what this frame's buffers held framesInFlight frames ago
    ring_->waitFrame();
    Pair& claimed = pairs_.next([this]() {
        Pair pair{.vertices = Growing(device_, ring_, {.usage = VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, .bytes = vertexBytes_}), .indices = std::nullopt};
        if (indexBytes_ > 0) {
            pair.indices.emplace(device_, ring_, memory::BufferSpec{.usage = VK_BUFFER_USAGE_INDEX_BUFFER_BIT, .bytes = indexBytes_});
        }
        return pair;
    });
    claimed.vertices.reserve({.bytes = sizes.vertexBytes});
    Geometry geometry;
    geometry.vertices = claimed.vertices.buffer();
    if (claimed.indices) {
        claimed.indices->reserve({.bytes = sizes.indexBytes});
        geometry.indices = claimed.indices->buffer();
    }
    return geometry;
}

/**
 **/
std::size_t StreamRing::held() const noexcept {
    return pairs_.held();
}

};  // namespace v3d::render::realtime::vulkan::frame
