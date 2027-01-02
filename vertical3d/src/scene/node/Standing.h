/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/constraint/Constraint.h>
#include <api/animation/constraint/Solver.h>
#include <api/animation/constraint/Subject.h>
#include <api/animation/constraint/Values.h>
#include <api/animation/Solved.h>

#include <cstdint>
#include <vector>

#include <glm/mat4x4.hpp>

namespace v3d::editor::scene::node {

/**
 * Puts joints at matrices, which can have a shear that a pose cannot hold. It is solved before any
 * constraint of the scene, so that those start from there.
 **/
class Standing final : public v3d::animation::constraint::Solver {
 public:
    /**
     * A joint and where it stands, in the space of the joint above it.
     **/
    struct Stand final {
        std::uint16_t joint = 0;
        glm::mat4 local{ 1.0F };
    };

    /**
     * @param stands each after that of a joint above it
     **/
    explicit Standing(const std::vector<Stand>& stands);

    void solve(const v3d::animation::constraint::Values& values, const v3d::animation::constraint::Subject& subject,
        v3d::animation::Solved* pose) const override;

 private:
    static v3d::animation::constraint::Constraint constraintOf(const std::vector<Stand>& stands);

    std::vector<Stand> stands_;
};

};  // namespace v3d::editor::scene::node
