/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>
#include <span>

namespace v3d::moya::device {

class Traversal;

/**
 * A traversal a device built of a scene's earlier prototypes, and what changed since, which a
 * traversal of the scene's later prototypes may keep parts of. Each device keeps what its own
 * structures allow, and may keep nothing.
 **/
struct Earlier {
    /** The traversal built before, which outlives the call it is given to. **/
    const Traversal * traversal { nullptr };

    /**
     * The scene's index of each geometry whose hierarchy was built again since, as
     * accel::Assembler names them. Every other geometry is as it was.
     **/
    std::span<const std::uint32_t> rebuilt;
};

};  // namespace v3d::moya::device
