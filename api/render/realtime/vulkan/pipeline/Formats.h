/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vulkan/vulkan.h>

namespace v3d::render::realtime::vulkan::pipeline {

/**
 * The formats of the attachments a pipeline draws into. A depth of VK_FORMAT_UNDEFINED is a
 * pipeline for a pass with no depth attachment.
 **/
struct Formats {
    VkFormat colour = VK_FORMAT_UNDEFINED;
    VkFormat depth = VK_FORMAT_UNDEFINED;
};

/**
 * Whether a colour format is one of the 8-bit _SRGB formats, which decode what is read from them
 * and encode what is stored into them. A shader writing into one writes linear light.
 *
 * Needs no device, so a test can check which formats encode.
 **/
constexpr bool encodesSrgb(VkFormat colour) noexcept {
    switch (colour) {
        case VK_FORMAT_R8_SRGB:
        case VK_FORMAT_R8G8_SRGB:
        case VK_FORMAT_R8G8B8_SRGB:
        case VK_FORMAT_B8G8R8_SRGB:
        case VK_FORMAT_R8G8B8A8_SRGB:
        case VK_FORMAT_B8G8R8A8_SRGB:
        case VK_FORMAT_A8B8G8R8_SRGB_PACK32:
            return true;
        default:
            return false;
    }
}

/**
 * Whether a colour format holds linear light, so that a shader writing into it writes linear
 * light and what it writes is blended as light. The _SRGB formats do, and lose light above white.
 * R16G16B16A16_SFLOAT does, and keeps it. Any other format holds display values.
 *
 * Needs no device, so a test can check which formats hold light.
 **/
constexpr bool holdsLight(VkFormat colour) noexcept {
    return encodesSrgb(colour) || colour == VK_FORMAT_R16G16B16A16_SFLOAT;
}

};  // namespace v3d::render::realtime::vulkan::pipeline
