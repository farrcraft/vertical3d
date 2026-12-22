/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/Pose.h>
#include <api/animation/Solved.h>
#include <api/animation/constraint/Constraint.h>
#include <api/animation/constraint/Solver.h>
#include <api/animation/constraint/Subject.h>
#include <api/animation/constraint/Values.h>

#include <cstdint>
#include <string>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>

#include <glm/common.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec4.hpp>

namespace v3d::animation::constraint {

/**
 * Puts one joint where another stands, by the weight. Its second number is how far along x it
 * stands from there, and its second switch turns that offset round.
 **/
class Follow final : public Solver {
 public:
    static constexpr std::uint16_t OFFSET = 1;
    static constexpr std::uint16_t FLIP = 1;

    explicit Follow(const Constraint& constraint) :
        Solver(constraint) {
    }

    /**
     * @param joint the joint it poses
     * @param target the joint it reads
     **/
    static boost::shared_ptr<const Solver> make(std::uint16_t joint, std::uint16_t target, float weight = 1.0F) {
        return boost::make_shared<Follow>(Constraint{
            .name = "follow", .reads = { target }, .writes = { joint }, .numbers = { weight, 0.0F }, .switches = { true, false } });
    }

    void solve(const Values& values, const Subject& /*subject*/, Solved* pose) const override {
        const std::uint16_t joint = constraint().writes.front();
        glm::mat4 world = pose->world(joint);
        glm::vec4 there = pose->world(constraint().reads.front())[3];
        there.x += values.switches[FLIP] ? -values.numbers[OFFSET] : values.numbers[OFFSET];
        world[3] = glm::mix(world[3], there, values.weight());
        pose->place(joint, world);
    }
};

};  // namespace v3d::animation::constraint
