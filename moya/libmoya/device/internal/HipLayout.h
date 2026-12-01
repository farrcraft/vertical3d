/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/device/hip/HierarchiesInput.h>
#include <moya/libmoya/device/hip/Slot.h>

#include <cstdint>
#include <vector>

namespace v3d::moya::device::internal {

/**
 * What HIP RT's hierarchies of a scene's prototypes are built from, and the slots a hit's chain is
 * read from.
 *
 * - **A geometry an instance reaches is built once.** A still mesh is a triangle mesh over its
 *   points in the device's memory. Every other geometry is boxes, one for each primitive and each
 *   segment between its samples, which bound the primitive over the segment's times. The first
 *   segment's times reach back to the shutter's opening, and the last's on to its close.
 * - **A mesh some cut-out chain reaches is filtered**, and every other is solid.
 * - **A group is one scene for each depth its instances are placed at.** An instance that would
 *   be deeper in a chain than kernel::geometry::kInstanceDepth is left out. An instance visible
 *   to no kind of ray, an instance of a volume, and an instance of what places nothing are too.
 * - **An instance's frames are its keys**, or its transformation decomposed when it holds still.
 **/
struct HipLayout {
    hip::HierarchiesInput input;

    /** The first slot of each scene. **/
    std::vector<std::uint32_t> scenes;
    std::vector<hip::Slot> slots;

    /** Whether there is a scene a ray starts from, which is the last. **/
    bool placed { false };
};

};  // namespace v3d::moya::device::internal
