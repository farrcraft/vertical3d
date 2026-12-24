/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>

#include <cstdint>
#include <expected>
#include <optional>
#include <span>
#include <string>

namespace v3d::animation {

/**
 * Something a clip tells the game at a time in it, such as a footstep or a hit.
 *
 * A model or a rig defines each event once, by a name of its own, and its clips key the event by
 * its index among them. A mixer reports the keys a step passes, and what an event does is the
 * game's decision.
 **/
struct Event final {
    /**
     * What an event carries to the game.
     **/
    struct Values final {
        std::int32_t integer = 0;
        float number = 0.0F;
        std::string text{};
        float volume = 1.0F;    /**< the sound's, 1 for unchanged **/
        float balance = 0.0F;   /**< the sound's, from -1 on the left to 1 on the right **/
    };

    /**
     * A time in a clip at which an event happens. A value it leaves out is the event's own.
     **/
    struct Key final {
        float time = 0.0F;          /**< in seconds into the clip **/
        std::uint32_t event = 0;    /**< an index into the events the model or rig defines **/
        std::optional<std::int32_t> integer{};
        std::optional<float> number{};
        std::optional<std::string> text{};
        std::optional<float> volume{};
        std::optional<float> balance{};
    };

    std::string name{};
    Values defaults{};

    /** The path of the sound of an audio event, or empty for any other. Nothing here plays it. **/
    std::string sound{};

    /**
     * @return what the event carries at one of its keys: each value the key gives, and the default
     *         of each it leaves out
     **/
    Values at(const Key& key) const;

    /**
     * Whether events can be defined together, for a caller holding ones it did not make, such as a
     * file's.
     *
     * @return nothing, or why not: an event has no name or another's name, or a number of it is not
     *         finite
     **/
    [[nodiscard]] static std::expected<void, v3d::type::Failure> validate(std::span<const Event> events);

    /**
     * Whether keys can go in a clip.
     *
     * @param keys in the order of their times. Two can share a time
     * @param events the events the clip's model or rig defines
     * @return nothing, or why not: a key names no event, its time is negative or comes before that
     *         of the key before it, or a number of it is not finite
     **/
    [[nodiscard]] static std::expected<void, v3d::type::Failure> validate(std::span<const Key> keys, std::span<const Event> events);
};

};  // namespace v3d::animation
