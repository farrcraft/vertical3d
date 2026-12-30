/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <optional>

#include "Name.h"

namespace v3d::editor::scene::graph {

/**
 * One value a node reads.
 **/
struct Input final {
    /**
     * A time before the frame being computed.
     **/
    struct Earlier final {
        float frames;   /**< how many frames before, which is above 0 **/
        float first;    /**< the first frame that is read. The input is absent when the time is before it **/
    };

    Name from;
    std::optional<Earlier> earlier{};   /**< when the value is read at, or nothing for the frame being computed **/
};

};  // namespace v3d::editor::scene::graph
