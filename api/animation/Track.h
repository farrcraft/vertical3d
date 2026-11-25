/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <expected>
#include <stdexcept>
#include <string>
#include <vector>

#include <glm/common.hpp>

namespace v3d::animation {

/**
 * A value keyed in time and lerped between its keys: a colour or a size over a particle's life,
 * or a tint over a day.
 *
 * Without a period a track holds its first key before it and its last key after it. With one,
 * time wraps over the period and the last key leads back into the first, so a day's track
 * needs no repeated key at midnight.
 *
 * T is anything glm::mix takes: a float, or a glm vector.
 **/
template <typename T>
class Track final {
 public:
    /**
     * A value and the time it is reached, in the same unit as the period.
     **/
    struct Key final {
        float time;
        T value;
    };

    /**
     * A track that is the same value at every time.
     **/
    explicit Track(const T& constant) :
        keys_{Key{0.0F, constant}},
        period_(0.0F) {
    }

    /**
     * Whether keys and a period make a track, for a caller holding keys it did not make, such as
     * a file's.
     *
     * @return nothing, or why not: there are no keys, the period is negative, the keys do not
     *         rise in time, or a key lies outside the period
     **/
    [[nodiscard]] static std::expected<void, v3d::type::Failure> validate(const std::vector<Key>& keys, float period = 0.0F) {
        if (keys.empty()) {
            return v3d::type::fail("a track needs at least one key");
        }
        if (period < 0.0F) {
            return v3d::type::fail("a track's period cannot be negative");
        }
        for (std::size_t key = 0; key < keys.size(); key++) {
            if (key > 0 && !(keys[key - 1].time < keys[key].time)) {
                return v3d::type::fail("the key at index " + std::to_string(key) + " does not come after the one before it");
            }
            if (period > 0.0F && (keys[key].time < 0.0F || keys[key].time >= period)) {
                return v3d::type::fail("the key at index " + std::to_string(key) + " lies outside the track's period");
            }
        }
        return {};
    }

    /**
     * @param keys in rising time. With a period, every key lies in [0, period)
     * @param period the length time wraps over, or zero for a track that does not wrap
     * @throw std::invalid_argument for keys and a period validate() refuses
     **/
    explicit Track(const std::vector<Key>& keys, float period = 0.0F) :
        keys_(keys),
        period_(period) {
        if (const std::expected<void, v3d::type::Failure> valid = validate(keys_, period_); !valid) {
            throw std::invalid_argument(valid.error().reason);
        }
    }

    /**
     * @return the value at a time
     **/
    T sample(float time) const {
        const Key& first = keys_.front();
        const Key& last = keys_.back();
        // a time that is not finite fails every comparison below, and the search would find
        // no key. It reads as the first key instead
        if (!std::isfinite(time)) {
            return first.value;
        }
        if (period_ > 0.0F) {
            time = std::fmod(time, period_);
            if (time < 0.0F) {
                time += period_;
            }
            // across the wrap, from the last key to the first one a period later
            if (time < first.time || time >= last.time) {
                const float span = first.time + period_ - last.time;
                if (!(span > 0.0F)) {
                    return last.value;
                }
                const float since = time >= last.time ? time - last.time : time + period_ - last.time;
                return glm::mix(last.value, first.value, since / span);
            }
        } else {
            if (time <= first.time) {
                return first.value;
            }
            if (time >= last.time) {
                return last.value;
            }
        }
        const auto after = std::upper_bound(keys_.begin(), keys_.end(), time,
            [](float at, const Key& key) { return at < key.time; });
        const Key& to = *after;
        const Key& from = *(after - 1);
        return glm::mix(from.value, to.value, (time - from.time) / (to.time - from.time));
    }

    /**
     **/
    const std::vector<Key>& keys() const noexcept {
        return keys_;
    }

    /**
     * @return the length time wraps over, or zero
     **/
    float period() const noexcept {
        return period_;
    }

 private:
    std::vector<Key> keys_;
    float period_;
};

};  // namespace v3d::animation
