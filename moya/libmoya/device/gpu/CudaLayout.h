/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/device/cuda/Placing.h>
#include <moya/libmoya/device/cuda/StructuresInput.h>

#include <cstdint>
#include <utility>
#include <vector>

#include <glm/vec3.hpp>

namespace v3d::moya::device::gpu {

/**
 * What OptiX's acceleration structures of a scene's prototypes are built from, and the placings a
 * hit's chain is read from.
 *
 * - **A geometry an instance reaches is built once.** A mesh is triangles. Every other geometry is
 *   boxes, one for each primitive at each key.
 * - **A geometry that moves has keys spaced evenly over the shutter**, as many as keysOver() gives
 *   for every time it is sampled at. A moving mesh's points at each key are its points then, held
 *   in moving until they are placed in the GPU's memory. A box at a key bounds its primitive from
 *   the key before to the key after.
 * - **A mesh runs the any-hit program** where some cut-out chain, or one that places a part of a
 *   figure, reaches it. Every other turns it off.
 * - **A group is one scene for each depth its instances are placed at.** An instance that would
 *   be deeper in a chain than kernel::geometry::kInstanceDepth is left out. An instance visible
 *   to no kind of ray, an instance of a volume, and an instance of what places nothing are too.
 * - **A still instance holds its matrix, and a moving one SRT keys**, spaced as a geometry's are,
 *   and more where two neighbours would turn by more than kTurn between them.
 * - **What an earlier layout built is kept** when nothing touched it. A geometry is kept when the
 *   shutter is the same, its hierarchy was not built again, and it has the same kind, keys and
 *   any-hit. A scene is kept when its group's scene at the same depth placed the same instances:
 *   each kept at the index the earlier scene placed, with the same ID, mask, flags and keys.
 * - **A mesh built again is refit instead** when both layouts are built for updating and it has
 *   the same kind, keys, any-hit and number of triangles.
 **/
struct CudaLayout {
    cuda::StructuresInput input;

    /** Each instance, by its index in the scene. **/
    std::vector<cuda::Placing> placings;

    /** Whether there is a scene a ray starts from, which is the last. **/
    bool placed { false };

    /** The scene's index of each geometry of the input, in order. **/
    std::vector<std::uint32_t> geometries;

    /**
     * The group of each scene of the input, by the scene's index or geometry::Group::kWorld, and
     * how many more instances its chain had room for.
     **/
    std::vector<std::pair<std::uint32_t, std::uint32_t>> groups;

    /** Every moving mesh's points at each of its keys, one key after another. **/
    std::vector<glm::vec3> moving;

    /** The input's index of each moving mesh, and where its first key's points start in moving. **/
    std::vector<std::pair<std::uint32_t, std::uint32_t>> movers;
};

};  // namespace v3d::moya::device::gpu
