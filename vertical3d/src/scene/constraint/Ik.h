/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/constraint/Solver.h>

#include <string>
#include <vector>

#include "Kind.h"

#include <boost/shared_ptr.hpp>

namespace v3d::editor::scene::constraint {

/**
 * The kind of constraint that bends a chain of joints to put its end on a target, which is inverse
 * kinematics.
 *
 * The end is that of the last joint's bone. The chain bends towards its pole, or without one the
 * way it is bent already.
 *
 * Its softness is how soon the chain slows as it straightens, as a share of its full reach.
 **/
class Ik final : public Kind {
 public:
    static constexpr const char* NAME = "ik";      /**< the kind's name **/

    const std::string& name() const noexcept override;
    const std::string& title() const noexcept override;
    const std::vector<Setting>& settings() const noexcept override;
    bool chains() const noexcept override;
    bool poled() const noexcept override;
    boost::shared_ptr<const v3d::animation::constraint::Solver> solver(const Joined& joined, const Numbers& numbers) const override;

 private:
    const std::string name_ = NAME;
    const std::string title_ = "IK";
    const std::vector<Setting> settings_{
        share("weight", 1.0F), share("softness", 0.0F)
    };
};

};  // namespace v3d::editor::scene::constraint
