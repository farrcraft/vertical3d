/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/scene/figure/Cut.h>

#include <cstddef>
#include <optional>
#include <vector>

#include "Frames.h"

namespace v3d::editor::scene::exchange::drawn {

/**
 * What the clips of a figure leave of one of its parts over the frames, as one mesh can have it.
 *
 * A mesh has the same triangles at every frame. A part that keeps the same cut throughout has that
 * one, which stays on it as it moves. One whose cut changes has the cut of the first frame that
 * leaves something of it.
 **/
struct Clips final {
    figure::Cut cut{};                      /**< with no triangles when nothing is ever left **/
    std::optional<std::size_t> held{};      /**< the place of the frame it is from, when it changes **/

    /**
     * Find what is left of a part.
     *
     * @param part its place in the parts of each moment
     **/
    static Clips of(const Frames::Shown& shown, std::size_t part);
};

};  // namespace v3d::editor::scene::exchange::drawn
