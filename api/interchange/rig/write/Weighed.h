/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/interchange/mesh/Influence.h>

#include <cstddef>
#include <vector>

namespace v3d::interchange::rig::write {

/**
 * The influences of a primitive's points as JOINTS_0 and WEIGHTS_0 hold them: four joints and four
 * weights to a point.
 **/
struct Weighed final {
    /** How many influences glTF's first set gives a point, which is all many readers take. **/
    static constexpr std::size_t MOST = 4;

    std::vector<float> joints{};
    std::vector<float> weights{};

    /**
     * Add a point.
     *
     * @param influences at most four, with weights that sum to one, as mesh::largest() gives them
     **/
    void add(const mesh::Influences& influences);
};

};  // namespace v3d::interchange::rig::write
