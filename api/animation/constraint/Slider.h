/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/Clip.h>
#include <api/animation/Pose.h>
#include <api/animation/constraint/Constraint.h>
#include <api/animation/constraint/Mapping.h>
#include <api/animation/constraint/Solver.h>
#include <api/animation/constraint/Space.h>
#include <api/animation/constraint/Values.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

#include <boost/shared_ptr.hpp>

#include <glm/gtc/quaternion.hpp>

namespace v3d::animation::constraint {

/**
 * Poses a skeleton with one frame of a clip, such as a hand that closes as its clip is slid along.
 *
 * The frame is a time a clip or a game sets, or follows a property of a joint. Only the joints the
 * clip keys are posed. The clip's events, its resets and its keys of constraints do nothing here.
 **/
class Slider final : public Solver {
 public:
    static constexpr std::size_t TIME = 1;         /**< the number that is the frame's time, for a slider with no source **/
    static constexpr std::size_t INPUT_START = 2;  /**< the number the source's range starts at **/
    static constexpr std::size_t INPUT_END = 3;    /**< the number the source's range ends at **/
    static constexpr std::size_t TIME_START = 4;   /**< the number that is the time the start of the source's range gives **/
    static constexpr std::size_t TIME_END = 5;     /**< the number that is the time the end of the source's range gives **/
    static constexpr std::size_t ADD = 1;          /**< the switch that adds the frame's change to the joints **/
    static constexpr std::size_t LOOP = 2;         /**< the switch that wraps the time into the clip **/

    /**
     * What the frame follows.
     **/
    struct Source final {
        std::uint16_t joint{ 0 };
        Mapping::Property property{ Mapping::Property::TranslationX };
        Space space{ Space::Local };                        /**< what the joint's place is measured from **/
        glm::quat rest = glm::identity<glm::quat>();  /**< the joint's turn where its angles are 0 **/
    };

    /**
     * What the constraint is set up with. A clip can key every value from the weight down.
     **/
    struct Settings final {
        std::string name{};
        boost::shared_ptr<const Clip> clip{};  /**< a slider with none poses nothing **/
        std::optional<Source> source{};        /**< the frame is at the time below without one **/

        /**
         * The time of the frame a change is measured from, for a slider that adds.
         **/
        float reference{ 0.0F };
        float weight{ 1.0F };
        float time{ 0.0F };  /**< in seconds into the clip **/

        /**
         * The source's range. A rotation is read as the angle nearest the middle of it, so the
         * range can run past half a circle.
         **/
        float inputStart{ 0.0F };
        float inputEnd{ 1.0F };
        float timeStart{ 0.0F };          /**< the times the range is taken onto, which can run backwards **/
        std::optional<float> timeEnd{};   /**< the clip's duration without one **/
        bool on{ true };

        /**
         * Whether the frame's change is added to the joints. When false the frame replaces what
         * its clip keys of them.
         **/
        bool add{ false };

        /**
         * Whether a time past the clip's end goes round again, and a source outside its range goes
         * on past it. When false each stops at the nearer end.
         **/
        bool loop{ false };
    };

    explicit Slider(const Settings& settings);

    /**
     * @return what it is set up with
     **/
    const Settings& settings() const noexcept;

    void solve(const Values& values, const Subject& subject, Solved* pose) const override;

 private:
    static Constraint constraintOf(const Settings& settings);

    /**
     * @return the time in the clip, or a number that is not finite when there is none
     **/
    float timeOf(const Values& values, const Solved& pose) const;

    Settings settings_;
    Pose reference_;  /**< the frame a change is measured from, as far as the last joint the clip keys **/
};

};  // namespace v3d::animation::constraint
