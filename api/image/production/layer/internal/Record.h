/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/image/production/layer/internal/Bounds.h>

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace v3d::image::production::layer::internal {

/** The channels that are not colours: the alpha, the mask, and a painted mask kept apart. **/
inline constexpr std::int16_t ALPHA = -1;
inline constexpr std::int16_t MASK = -2;
inline constexpr std::int16_t SECOND_MASK = -3;

/**
 * What a file writes of one layer ahead of the pixels of every layer. A group is written as two of
 * them, one below its layers and one above. The upper one holds what is said of the group.
 *
 * The views and spans are into the file's bytes.
 **/
struct Record {
    /** Which channel, 0 to 2 for the colour or a negative number, and how many bytes it takes. **/
    struct Channel {
        std::int16_t id;
        std::uint64_t length;
    };

    /**
     * The mask's settings. After the flags come a second mask's settings when the layer has one,
     * and then the density and feather of each. Those bytes are kept as they are.
     **/
    struct MaskSettings {
        Bounds bounds;
        std::uint8_t outside { 0 };
        std::uint8_t flags { 0 };
        std::span<const std::uint8_t> rest;
    };

    /** What the record is, by the numbers a file gives. **/
    enum class Section : std::uint8_t {
        Layer = 0,
        OpenGroup = 1,
        ClosedGroup = 2,
        GroupEnd = 3
    };

    Bounds bounds;
    std::vector<Channel> channels{};
    std::string_view blend;
    std::uint8_t opacity { 255 };
    std::uint8_t fill { 255 };
    bool clipped { false };
    bool hidden { false };
    std::optional<MaskSettings> mask{};
    std::optional<std::uint32_t> id{};
    std::string name{};
    Section section { Section::Layer };
    std::string_view groupBlend;
    bool adjustment { false };
    bool filled { false };
    bool artboard { false };
    /** Whether its effects are on, as the block of each version says. Newer files hold both. **/
    std::optional<bool> effects{};
    bool oldEffects { false };
    bool vectorMask { false };
};

};  // namespace v3d::image::production::layer::internal
