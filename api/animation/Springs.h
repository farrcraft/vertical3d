/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstddef>
#include <optional>
#include <span>
#include <vector>

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

#include "Mixer.h"
#include "Spring.h"

namespace v3d::animation {

/**
 * One figure's springs, one for each constraint of its skeleton or rig, in the same order.
 *
 * Figures that share a skeleton each hold their own. It is a value, and a copy swings on apart.
 * step() moves the springs on, and solve() only reads them.
 **/
class Springs final {
 public:
    /**
     * What a figure goes through in one step. Every direction is in the world.
     **/
    struct Motion final {
        float seconds{ 0.0F };                    /**< the step. One that is not finite or not above 0 moves no spring **/
        glm::mat4 place{ 1.0F };                  /**< takes the figure's space to the world, as it stands at the end of the step **/
        glm::vec3 wind{ 1.0F, 0.0F, 0.0F };       /**< the way the wind blows. Its length multiplies each constraint's wind **/
        glm::vec3 gravity{ 0.0F, -1.0F, 0.0F };   /**< the way things fall. Its length multiplies each constraint's gravity **/
    };

    /**
     * Put every spring at rest, where the clips put its joint, with no velocity. Call it when the
     * figure jumps and nothing of its swing is to be left.
     **/
    void reset();

    /**
     * Put one constraint's spring at rest.
     **/
    void reset(std::size_t constraint);

    /**
     * Put at rest the springs whose resets the clips keyed in the mixer's last step. Call it
     * between the mixer's step and the springs'.
     *
     * @param mixer what plays, just stepped
     * @param clips the clips it was stepped with
     **/
    void reset(const Mixer& mixer, std::span<const Clip> clips);

    /**
     * Put at rest the springs a rig's clips reset.
     **/
    void reset(const Mixer& mixer, std::span<const rig::Clip> clips);

    /**
     * Forget how the figure moves between the last step and the next, and keep its swing. Call it
     * when the figure is put somewhere else and swings on as it was.
     **/
    void carry();

    /**
     * @return a constraint's spring, at rest for one past the end
     **/
    const Spring& at(std::size_t constraint) const;

    /**
     * A constraint's spring, for its solver to move on. One past the end throws std::out_of_range.
     **/
    Spring* hold(std::size_t constraint);

    /**
     * Note where the figure stands and make a spring for each constraint. step() calls this.
     *
     * @return the step as the figure sees it, with 0 seconds for one that moves no spring
     **/
    Spring::Step begin(const Motion& motion, std::size_t constraints);

    friend Springs interpolate(const Springs& from, const Springs& to, float alpha);

 private:
    std::vector<Spring> springs_;
    std::optional<glm::mat4> place_;  /**< where the figure stood at the last step, or none to forget how it moved **/
};

/**
 * The springs alpha of the way from one step to the next, to solve a drawn pose with.
 *
 * A spring that was put at rest in the step is drawn as the later step has it, so a reset is not
 * seen as a movement.
 **/
Springs interpolate(const Springs& from, const Springs& to, float alpha);

};  // namespace v3d::animation
