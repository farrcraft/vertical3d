/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/device/hip/HierarchiesInput.h>
#include <moya/libmoya/device/hip/Slot.h>

#include <cstdint>
#include <utility>
#include <vector>

namespace v3d::moya::device::gpu::internal {

/**
 * What HIP RT's hierarchies of a scene's prototypes are built from, and the slots a hit's chain is
 * read from.
 *
 * - **A geometry an instance reaches is built once.** A still mesh is a triangle mesh over its
 *   points in the device's memory. Every other geometry is boxes, one for each primitive and each
 *   segment between its samples, which bound the primitive over the segment's times. The first
 *   segment's times reach back to the shutter's opening, and the last's on to its close.
 * - **A mesh is filtered** where some cut-out chain, or one that places a part of a figure,
 *   reaches it. Every other is solid.
 * - **A group is one scene for each depth its instances are placed at.** An instance that would
 *   be deeper in a chain than kernel::geometry::kInstanceDepth is left out. An instance visible
 *   to no kind of ray, an instance of a volume, and an instance of what places nothing are too.
 * - **An instance's frames are its keys**, or its transformation decomposed when it holds still.
 * - **What an earlier layout built is kept** when nothing touched it. A geometry is kept when the
 *   shutter is the same, its hierarchy was not built again, and its type is the same. A scene is
 *   kept when its group's scene at the same depth placed the same instances: each kept at the
 *   index the earlier scene placed, with the same mask and the same frames.
 **/
struct HipLayout {
    hip::HierarchiesInput input;

    /** The first slot of each scene. **/
    std::vector<std::uint32_t> scenes;
    std::vector<hip::Slot> slots;

    /** Whether there is a scene a ray starts from, which is the last. **/
    bool placed { false };

    /** The scene's index of each geometry of the input, in order. **/
    std::vector<std::uint32_t> geometries;

    /**
     * The group of each scene of the input, by the scene's index or geometry::Group::kWorld, and
     * how many more instances its chain had room for.
     **/
    std::vector<std::pair<std::uint32_t, std::uint32_t>> groups;

    /** The shutter the boxes of moving geometry reach. **/
    float open { 0.0F };
    float close { 0.0F };
};

};  // namespace v3d::moya::device::gpu::internal
