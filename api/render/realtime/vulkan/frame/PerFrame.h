/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstddef>
#include <cstdint>
#include <limits>
#include <utility>
#include <vector>

#include "Ring.h"

#include <boost/shared_ptr.hpp>

namespace v3d::render::realtime::vulkan::frame {

/**
 * A list of entries for each frame in flight, which each frame takes from the front.
 *
 * The first next() after the Ring's frame turn changes starts the frame's list again, so
 * nothing has to signal the end of a frame. A frame that was skipped, or begun and abandoned,
 * was never drawn, so the next attempt reuses its entries from the front. A list holds as many
 * entries as its busiest frame took, and does not grow with the number of frames run.
 *
 * Nothing here waits for the device. The caller writes an entry only once the frame that last
 * used it has finished, as after Ring::waitFrame().
 **/
template <typename T>
class PerFrame final {
 public:
    explicit PerFrame(const boost::shared_ptr<Ring>& ring) :
        ring_(ring),
        frames_(ring->framesInFlight() > 0 ? ring->framesInFlight() : 1) {
    }

    /**
     * The next entry of the frame being recorded.
     *
     * @param make called with no arguments to make an entry when the frame has taken every one
     *        it holds
     **/
    template <typename Make>
    T& next(Make&& make) {
        if (ring_->turns() != counted_) {
            counted_ = ring_->turns();
            cursor_ = 0;
        }
        std::vector<T>& entries = frames_[ring_->frame() % frames_.size()];
        if (cursor_ >= entries.size()) {
            entries.push_back(std::forward<Make>(make)());
            cursor_ = entries.size() - 1;
        }
        return entries[cursor_++];
    }

    /**
     * @return how many entries are held across every frame in flight
     **/
    std::size_t held() const noexcept {
        std::size_t count = 0;
        for (const std::vector<T>& entries : frames_) {
            count += entries.size();
        }
        return count;
    }

 private:
    boost::shared_ptr<Ring> ring_;
    std::vector<std::vector<T>> frames_;  /**< the entries of each frame in flight **/
    std::size_t cursor_ = 0;              /**< how many entries the frame being recorded has taken **/
    uint64_t counted_ = std::numeric_limits<uint64_t>::max();  /**< the Ring's turns() when cursor_ was last reset **/
};

};  // namespace v3d::render::realtime::vulkan::frame
