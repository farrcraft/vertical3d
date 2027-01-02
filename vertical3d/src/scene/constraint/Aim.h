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
 * The kind of constraint that turns an item to point one of its own directions at a target.
 *
 * axis is that direction, and up is the one that turns to face the pole as the item aims. Without
 * a pole the item makes the shortest turn, and up is not read. Both are in the item's own space,
 * and a new constraint has those of a camera.
 **/
class Aim final : public Kind {
 public:
    static constexpr const char* NAME = "aim";      /**< the kind's name **/

    const std::string& name() const noexcept override;
    const std::string& title() const noexcept override;
    const std::vector<Setting>& settings() const noexcept override;
    bool single() const noexcept override;
    bool poled() const noexcept override;
    boost::shared_ptr<const v3d::animation::constraint::Solver> solver(const Joined& joined, const Numbers& numbers) const override;

 private:
    const std::string name_ = NAME;
    const std::string title_ = "Aim";
    const std::vector<Setting> settings_{
        share("weight", 1.0F),
        any("axis.x", 0.0F), any("axis.y", 0.0F), any("axis.z", -1.0F),
        any("up.x", 0.0F), any("up.y", 1.0F), any("up.z", 0.0F)
    };
};

};  // namespace v3d::editor::scene::constraint
