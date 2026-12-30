/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Cache.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <map>
#include <vector>

#include "Value.h"

namespace v3d::editor::scene::graph {

/**
 **/
const Value* Cache::find(const Results& results, const Time& time) {
    const auto found = results.at_.find(time);
    return found == results.at_.end() ? nullptr : &found->second->value;
}

/**
 **/
void Cache::turn() noexcept {
    turn_++;
}

/**
 **/
void Cache::keep(Results* results, const Time& time, const Value& value, Hold hold) {
    const std::uint64_t turn = hold == Hold::Spared ? turn_ : 0;
    const auto found = results->at_.find(time);
    if (found != results->at_.end()) {
        order_.splice(order_.begin(), order_, found->second);
        found->second->turn = std::max(found->second->turn, turn);
        return;
    }
    order_.push_front({ .of = results, .time = time, .value = value, .turn = turn });
    results->at_.emplace(time, order_.begin());
    bytes_ += taken(order_.front());
    if (!time.overlaid) {
        frames_[time.frame]++;
    }
}

/**
 **/
void Cache::drop(Results* results) noexcept {
    for (const auto& [time, kept] : results->at_) {
        forget(kept);
    }
    results->at_.clear();
}

/**
 **/
void Cache::dropOverlaid(Results* results) noexcept {
    for (auto each = results->at_.begin(); each != results->at_.end();) {
        if (each->first.overlaid) {
            forget(each->second);
            each = results->at_.erase(each);
        } else {
            ++each;
        }
    }
}

/**
 **/
void Cache::trim() {
    std::size_t spared = 0;
    while (bytes_ > bound_ && order_.size() > spared) {
        const auto last = std::prev(order_.cend());
        if (last->turn == turn_) {
            order_.splice(order_.cbegin(), order_, last);
            spared++;
            continue;
        }
        last->of->at_.erase(last->time);
        forget(last);
    }
}

/**
 **/
void Cache::clear() noexcept {
    order_.clear();
    frames_.clear();
    bytes_ = 0;
}

/**
 **/
std::size_t Cache::bound() const noexcept {
    return bound_;
}

/**
 **/
void Cache::bound(std::size_t bytes) noexcept {
    bound_ = bytes;
}

/**
 **/
std::size_t Cache::bytes() const noexcept {
    return bytes_;
}

/**
 **/
std::size_t Cache::frameBytes() const noexcept {
    return frames_.empty() ? 0 : bytes_ / frames_.size();
}

/**
 **/
std::vector<float> Cache::frames(std::size_t values) const {
    std::vector<float> found;
    for (const auto& [frame, count] : frames_) {
        if (count >= values) {
            found.push_back(frame);
        }
    }
    return found;
}

/**
 **/
std::size_t Cache::taken(const Kept& kept) noexcept {
    // a list's node has two pointers beside what it holds, and a map's has three and a colour
    constexpr std::size_t PLACES = sizeof(Kept) + (2 * sizeof(void*)) + sizeof(Time) + (5 * sizeof(void*));
    return PLACES + kept.value.bytes();
}

/**
 **/
void Cache::forget(const Order::const_iterator& kept) noexcept {
    bytes_ -= taken(*kept);
    if (!kept->time.overlaid) {
        const auto count = frames_.find(kept->time.frame);
        if (--count->second == 0) {
            frames_.erase(count);
        }
    }
    order_.erase(kept);
}

};  // namespace v3d::editor::scene::graph
