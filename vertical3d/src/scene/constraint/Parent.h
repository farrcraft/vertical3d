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
 * The kind of constraint that has items follow a target as if they were beneath it.
 *
 * They take the target's place with an offset, which moves, turns and scales with the target. The
 * offset's rotation is three angles in degrees, turned about x, then y, then z. weight multiplies
 * the others, which weigh each axis of the translation and the scale, and the rotation as a whole.
 **/
class Parent final : public Kind {
 public:
    static constexpr const char* NAME = "parent";      /**< the kind's name **/

    const std::string& name() const noexcept override;
    const std::string& title() const noexcept override;
    const std::vector<Setting>& settings() const noexcept override;
    boost::shared_ptr<const v3d::animation::constraint::Solver> solver(const Joined& joined, const Numbers& numbers) const override;

 private:
    const std::string name_ = NAME;
    const std::string title_ = "Parent";
    const std::vector<Setting> settings_{
        share("weight", 1.0F),
        share("weight.translation.x", 1.0F), share("weight.translation.y", 1.0F), share("weight.translation.z", 1.0F),
        share("weight.rotation", 1.0F),
        share("weight.scale.x", 1.0F), share("weight.scale.y", 1.0F), share("weight.scale.z", 1.0F),
        any("offset.translation.x", 0.0F), any("offset.translation.y", 0.0F), any("offset.translation.z", 0.0F),
        any("offset.rotation.x", 0.0F), any("offset.rotation.y", 0.0F), any("offset.rotation.z", 0.0F),
        any("offset.scale.x", 1.0F), any("offset.scale.y", 1.0F), any("offset.scale.z", 1.0F)
    };
};

};  // namespace v3d::editor::scene::constraint
