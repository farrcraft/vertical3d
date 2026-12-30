/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "MaskChoice.h"

#include <api/image/production/layer/Omission.h>
#include <api/image/production/layer/internal/Bounds.h>
#include <api/image/production/layer/internal/Cursor.h>
#include <api/image/production/layer/internal/Record.h>
#include <api/image/production/layer/internal/Softening.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace v3d::image::production::layer::internal {

namespace {

/** The bits of a mask's flags. **/
constexpr std::uint8_t DISABLED = 0x02;
constexpr std::uint8_t FROM_PATH = 0x08;
constexpr std::uint8_t SOFTENED = 0x10;

/** The bytes the settings of the second mask take: its flags, its value outside and its bounds. **/
constexpr std::size_t SECOND_BYTES = 18;

/** Read the density and the feather of each mask. A file says which of them it writes. **/
Softening softeningOf(std::span<const std::uint8_t> settings) {
    Cursor cursor(settings);
    const std::uint8_t written = cursor.u8();
    Softening out;
    if ((written & 1U) != 0) {
        out.painted = cursor.u8();
    }
    if ((written & 2U) != 0) {
        out.feathered = cursor.u64() != 0;
    }
    if ((written & 4U) != 0) {
        out.path = cursor.u8();
    }
    if ((written & 8U) != 0) {
        out.feathered = cursor.u64() != 0 || out.feathered;
    }
    return cursor.good() ? out : Softening {};
}

};  // namespace

std::optional<MaskChoice> chooseMask(const Record & record, std::vector<Omission> * omissions) {
    if (!record.mask) {
        // a shape layer's pixels end at its path, and an adjustment layer has none
        if (record.vectorMask && !record.filled && !record.adjustment) {
            omissions->push_back(Omission::VectorMask);
        }
        return std::nullopt;
    }
    const Record::MaskSettings & main = *record.mask;
    std::optional<MaskChoice> painted;
    std::span<const std::uint8_t> rest = main.rest;
    if (rest.size() >= SECOND_BYTES && std::ranges::contains(record.channels, SECOND_MASK, &Record::Channel::id)) {
        Cursor cursor(rest.first(SECOND_BYTES));
        const std::uint8_t flags = cursor.u8();
        const std::uint8_t outside = cursor.u8();
        painted = MaskChoice { .channel = SECOND_MASK, .bounds = cursor.bounds(), .outside = outside, .enabled = (flags & DISABLED) == 0 };
        rest = rest.subspan(SECOND_BYTES);
        // a mask that hides nothing is written for a layer that has only a path
        if (painted->bounds.empty() && painted->outside == 255) {
            painted.reset();
        }
    }
    const Softening softening = (main.flags & SOFTENED) != 0 ? softeningOf(rest) : Softening {};
    const bool path = (main.flags & FROM_PATH) != 0;
    const bool softened = softening.painted < 255 || softening.path < 255;
    const bool shape = path && record.filled && !record.bounds.empty();
    if (softening.feathered || (softened && painted && !shape)) {
        omissions->push_back(Omission::MaskSettings);
    }
    if (shape) {
        if (painted) {
            painted->density = softening.painted;
        }
        return painted;
    }
    MaskChoice out { .channel = MASK, .bounds = main.bounds, .outside = main.outside, .enabled = (main.flags & DISABLED) == 0 };
    if (!painted) {
        out.density = path ? softening.path : softening.painted;
    }
    return out;
}

};  // namespace v3d::image::production::layer::internal
