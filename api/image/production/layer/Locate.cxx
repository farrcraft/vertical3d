/*
 * Vertical3D
 * Copyright(c) 2027 Joshua Farr(josh@farrcraft.com)
 */

#include "Locate.h"

#include <api/image/production/layer/Section.h>
#include <api/image/production/layer/internal/Cursor.h>
#include <api/image/production/layer/internal/Records.h>
#include <api/image/production/layer/internal/TagHead.h>
#include <api/type/Failure.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <vector>

namespace v3d::image::production::layer {

namespace {

/** How many bytes a length takes. **/
std::uint64_t lengthBytes(bool wide) {
    return wide ? sizeof(std::uint64_t) : sizeof(std::uint32_t);
}

/** The length at an offset, or nothing when the file ends in it. **/
std::optional<std::uint64_t> lengthAt(const ReadBytes & read, std::uint64_t offset, bool wide) {
    const std::vector<std::uint8_t> held = read(offset, static_cast<std::size_t>(lengthBytes(wide)));
    internal::Cursor cursor(held);
    const std::uint64_t length = wide ? cursor.u64() : cursor.u32();
    return cursor.good() ? std::optional(length) : std::nullopt;
}

/** Whether the count of layers at an offset is negative, as it is for a picture with an alpha. **/
std::optional<bool> negativeAt(const ReadBytes & read, std::uint64_t offset) {
    const std::vector<std::uint8_t> held = read(offset, sizeof(std::int16_t));
    internal::Cursor cursor(held);
    const bool negative = cursor.i16() < 0;
    return cursor.good() ? std::optional(negative) : std::nullopt;
}

/** What the tagged blocks between two offsets say of the merged picture's alpha. **/
std::optional<bool> alphaInTags(const ReadBytes & read, std::uint64_t at, std::uint64_t end, bool wide) {
    while (end - at >= internal::TAG_BYTES) {
        const std::vector<std::uint8_t> held = read(at, static_cast<std::size_t>(std::min<std::uint64_t>(end - at, internal::TAG_HEAD_BYTES)));
        internal::Cursor cursor(held);
        const std::expected<internal::TagHead, v3d::type::Failure> head = internal::readTagHead(&cursor, wide);
        if (!head) {
            return std::nullopt;
        }
        at += held.size() - cursor.left();
        if (head->length > end - at) {
            return std::nullopt;
        }
        if (internal::holdsLayers(head->key) && head->length > 0) {
            return negativeAt(read, at);
        }
        const std::uint64_t past = (internal::TAG_PADDING - (head->length % internal::TAG_PADDING)) % internal::TAG_PADDING;
        at += head->length;
        at += std::min(past, end - at);
    }
    return false;
}

/** What the contents of the section, between two offsets, say of the merged picture's alpha. **/
std::optional<bool> alphaIn(const ReadBytes & read, std::uint64_t at, std::uint64_t end, bool wide) {
    if (end - at < lengthBytes(wide)) {
        return false;
    }
    const std::optional<std::uint64_t> layers = lengthAt(read, at, wide);
    at += lengthBytes(wide);
    if (!layers || *layers > end - at) {
        return std::nullopt;
    }
    if (*layers > 0) {
        return negativeAt(read, at);
    }
    if (end - at < lengthBytes(false)) {
        return false;
    }
    // the settings of the mask that every layer has in common
    const std::optional<std::uint64_t> mask = lengthAt(read, at, false);
    at += lengthBytes(false);
    if (!mask || *mask > end - at) {
        return std::nullopt;
    }
    return alphaInTags(read, at + *mask, end, wide);
}

};  // namespace

std::optional<Section> locate(const ReadBytes & read, std::uint64_t size) {
    constexpr std::size_t headerBytes = 26;
    // the six bytes kept for later, the count of channels, and the height and the width
    constexpr std::uint64_t passed = 16;
    const std::vector<std::uint8_t> held = read(0, headerBytes);
    internal::Cursor cursor(held);
    const bool named = cursor.key() == "8BPS";
    const std::uint16_t version = cursor.u16();
    cursor.take(passed);
    Section out;
    out.bits = cursor.u16();
    out.wide = version == 2;
    if (!named || !cursor.good() || (version != 1 && version != 2)) {
        return std::nullopt;
    }
    out.begin = headerBytes;
    // the colour table and the resources
    for (int i = 0; i < 2; ++i) {
        const std::optional<std::uint64_t> length = lengthAt(read, out.begin, false);
        if (!length) {
            return std::nullopt;
        }
        out.begin += lengthBytes(false) + *length;
    }
    const std::optional<std::uint64_t> length = lengthAt(read, out.begin, out.wide);
    const std::uint64_t first = out.begin + lengthBytes(out.wide);
    if (!length || first > size || *length > size - first) {
        return std::nullopt;
    }
    out.end = first + *length;
    const std::optional<bool> alpha = alphaIn(read, first, out.end, out.wide);
    if (!alpha) {
        return std::nullopt;
    }
    out.alpha = *alpha;
    return out;
}

};  // namespace v3d::image::production::layer
