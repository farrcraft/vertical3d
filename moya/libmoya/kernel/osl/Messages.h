/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/Qualifiers.h>

#include <cstdint>

namespace v3d::moya::kernel::osl {

/** The most messages a point holds. **/
inline constexpr std::uint32_t kMessages = 8;

/** The bytes the values of a point's messages share. **/
inline constexpr std::uint32_t kMessageBytes = 256;

/**
 * The messages the layers of a group pass to one another at one point, as OSL's setmessage() and
 * getmessage() pass them on the CPU, in a store of a fixed size.
 *
 * - A message is set once. Setting a name already set, or already asked for, changes nothing.
 * - Asking for a name that was set gives its value when the type is the one it was set with and
 *   the layer that set it comes no later than the one asking. Asking for a name not yet set
 *   records that it was asked for, so that a later layer cannot set it.
 * - A message the store has no room for, of more than kMessages or more than kMessageBytes of
 *   values in all, is neither set nor recorded.
 **/
struct Messages {
    /**
     * A message a layer of a group set at a point, or asked for before any layer set it. Its
     * name is hashed as OSL hashes a string, and its type is OSL's, encoded as OSL passes it.
     **/
    struct Message {
        std::uint64_t name { 0 };
        std::uint64_t type { 0 };

        /** The layer that set it, or that asked for it first. **/
        std::int32_t layer { 0 };

        /** Where its value starts among the store's bytes, and its size. **/
        std::uint32_t offset { 0 };
        std::uint32_t size { 0 };

        /** Whether a layer set it, rather than only asked for it. **/
        bool held { false };
    };

    Message held[kMessages] {};
    std::uint32_t count { 0 };
    std::uint32_t used { 0 };
    alignas(8) std::uint8_t bytes[kMessageBytes] {};

    /** The message of a name, or null. **/
    MOYA_KERNEL const Message * find(std::uint64_t name) const {
        for (std::uint32_t i = 0; i < count; ++i) {
            if (held[i].name == name) {
                return &held[i];
            }
        }
        return nullptr;
    }

    /**
     * Sets a message of size bytes from value, as the struct says.
     *
     * @return false where it is not set
     **/
    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - OSL's order: the name, then the type
    MOYA_KERNEL bool set(std::uint64_t name, std::uint64_t type, std::int32_t layer, const void * value, std::uint32_t size) {
        // a value's bytes start on a multiple of eight, so that any type OSL passes is aligned
        const std::uint32_t offset = (used + 7U) & ~7U;
        const std::uint64_t end = std::uint64_t { offset } + size;
        if (find(name) != nullptr || count >= kMessages || end > kMessageBytes) {
            return false;
        }
        const auto * from = static_cast<const std::uint8_t *>(value);
        for (std::uint64_t at = offset; at < end; ++at) {
            bytes[at] = from[at - offset];
        }
        held[count++] = Message { .name = name, .type = type, .layer = layer, .offset = offset, .size = size, .held = true };
        used = offset + size;
        return true;
    }

    /**
     * Writes the value of a message of size bytes to out, as the struct says.
     *
     * @return false where it gives none, leaving out untouched
     **/
    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - OSL's order: the name, then the type
    MOYA_KERNEL bool get(std::uint64_t name, std::uint64_t type, std::int32_t layer, void * out, std::uint32_t size) {
        const Message * found = find(name);
        if (found == nullptr) {
            if (count < kMessages) {
                held[count++] = Message { .name = name, .type = type, .layer = layer, .offset = 0, .size = 0, .held = false };
            }
            return false;
        }
        if (found->type != type || !found->held || found->layer > layer || found->size != size) {
            return false;
        }
        auto * to = static_cast<std::uint8_t *>(out);
        for (std::uint32_t i = 0; i < size; ++i) {
            to[i] = bytes[found->offset + i];
        }
        return true;
    }
};

};  // namespace v3d::moya::kernel::osl
