/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/rig/Part.h>
#include <api/animation/rig/Rig.h>

#include <cstdint>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <glm/mat4x4.hpp>

namespace v3d::editor::scene::figure {

/**
 * A posed figure to be made into surfaces.
 **/
struct Shown final {
    std::int64_t figure = 0;                                    /**< the figure item's document id **/
    boost::shared_ptr<const v3d::animation::rig::Rig> rig;      /**< the parts' slots and images, the figure's name and whether it is lit **/
    std::vector<std::uint16_t> order{};                         /**< every slot once, the back first, as the pose has it **/
    glm::mat4 world{ 1.0F };                                    /**< puts the figure's plane, z = 0, in the world **/

    /**
     * What animation::rig::parts() gives for the rig and the pose. A part that is not to be seen can
     * be taken out, but not one that starts or ends a clip.
     **/
    std::vector<v3d::animation::rig::Part> parts{};
};

};  // namespace v3d::editor::scene::figure
