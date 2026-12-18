/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/osl/Messages.h>
#include <moya/libmoya/kernel/osl/Scene.h>
#include <moya/libmoya/kernel/Qualifiers.h>
#include <moya/libmoya/kernel/surface/ShadingPoint.h>
#include <moya/libmoya/kernel/texture/Pages.h>

#include <cstdint>

namespace v3d::moya::kernel::osl {

/**
 * What a GPU's services to OSL hold for one point while a group runs there. The shader globals
 * hold it as their render state. It holds the scene, the point, the textures, the closures the
 * group allocates and the messages its layers pass.
 **/
struct State {
    const Scene * scene { nullptr };
    const surface::ShadingPoint * point { nullptr };

    /** The pages a texture() reads, whose missed flag is the point's item's, or null for none. **/
    const texture::Pages * textures { nullptr };

    /** The memory the group's closures are allocated from, of capacity bytes, used bytes of it. **/
    std::uint8_t * closures { nullptr };
    std::uint32_t capacity { 0 };
    std::uint32_t used { 0 };

    Messages messages{};

    /** Whether the group traced a ray, which on a GPU meets nothing. **/
    bool traced { false };

    /**
     * Allocates size bytes of the closures' memory, aligned to a power of two.
     *
     * @return null where the memory has no room
     **/
    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the size, then the alignment
    MOYA_KERNEL void * allocate(std::uint32_t size, std::uint32_t alignment) {
        if (closures == nullptr) {
            return nullptr;
        }
        const auto base = reinterpret_cast<std::uintptr_t>(closures);
        const std::uintptr_t mask = static_cast<std::uintptr_t>(alignment) - 1U;
        const std::uintptr_t start = ((base + used + mask) & ~mask) - base;
        if (start > capacity || size > capacity - start) {
            return nullptr;
        }
        used = static_cast<std::uint32_t>(start) + size;
        return closures + start;
    }
};

};  // namespace v3d::moya::kernel::osl
