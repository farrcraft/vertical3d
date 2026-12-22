/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstddef>
#include <vector>

#include "Kind.h"

namespace v3d::asset::media::internal::constraint {

/**
 * What the clips of a skeleton or a rig need of its constraints, and what the constraints need of
 * the clips.
 *
 * @tparam Settings what a slider of the skeleton's or the rig's is set up with
 **/
template <typename Settings>
struct Listed final {
    /**
     * A slider, which is made once the clips are read.
     **/
    struct Sliding final {
        std::size_t constraint{ 0 };  /**< its place in the list **/
        std::size_t animation{ 0 };   /**< the file's animation it slides through **/
        Settings settings;
    };

    std::vector<Kind> kinds;       /**< one for each constraint, in the order listed **/
    std::vector<Sliding> sliders;
};

};  // namespace v3d::asset::media::internal::constraint
