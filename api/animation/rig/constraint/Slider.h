/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/constraint/Constraint.h>
#include <api/animation/constraint/Slider.h>
#include <api/animation/constraint/Space.h>
#include <api/animation/constraint/Values.h>
#include <api/animation/rig/Clip.h>
#include <api/animation/rig/constraint/Mapping.h>
#include <api/animation/rig/constraint/Solver.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::animation::rig::constraint {

/**
 * Poses a rig with one frame of a clip, such as a head that turns as its clip is slid along.
 *
 * The frame is a time a clip or a game sets, or follows a property of a joint. Everything the clip
 * keys is posed but its events and resets: joints, what slots show and in which colours, the draw
 * order, and the values of constraints. Only a constraint listed after the slider solves with the
 * values it keys.
 *
 * Attachments, their sequences, the draw order, constraints' switches and what a joint inherits
 * cannot be mixed. Each is the frame's at any weight above 0, whether the slider adds or not.
 **/
class Slider final : public Solver {
 public:
    /** Its numbers and switches are in the places a skeleton's slider has them. **/
    static constexpr std::size_t TIME = animation::constraint::Slider::TIME;
    static constexpr std::size_t INPUT_START = animation::constraint::Slider::INPUT_START;
    static constexpr std::size_t INPUT_END = animation::constraint::Slider::INPUT_END;
    static constexpr std::size_t TIME_START = animation::constraint::Slider::TIME_START;
    static constexpr std::size_t TIME_END = animation::constraint::Slider::TIME_END;
    static constexpr std::size_t ADD = animation::constraint::Slider::ADD;
    static constexpr std::size_t LOOP = animation::constraint::Slider::LOOP;

    /**
     * What the frame follows.
     **/
    struct Source final {
        using Space = animation::constraint::Space;

        std::uint16_t joint{ 0 };
        Mapping::Property property{ Mapping::Property::TranslationX };
        Space space{ Space::Local };  /**< what the joint's place is measured from **/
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
         * The source's range. A rotation relative to the source's parent counts whole turns. One in
         * the rig's space is read as the angle nearest the middle of the range, so the range can
         * run past half a circle.
         **/
        float inputStart{ 0.0F };
        float inputEnd{ 1.0F };
        float timeStart{ 0.0F };         /**< the times the range is taken onto, which can run backwards **/
        std::optional<float> timeEnd{};  /**< the clip's duration without one **/
        bool on{ true };

        /**
         * Whether the frame's change is added to the pose. When false the frame replaces what its
         * clip keys. What cannot be mixed is replaced either way.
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

    void solve(const animation::constraint::Values& values, const Subject& subject, Solved* pose) const override;

 private:
    static animation::constraint::Constraint constraintOf(const Settings& settings);
    static std::vector<std::uint16_t> slotsOf(const Settings& settings);

    /**
     * @return the time in the clip, or a number that is not finite when there is none
     **/
    float timeOf(const animation::constraint::Values& values, const Solved& pose) const;

    Settings settings_;
    std::vector<std::uint16_t> slots_;  /**< the slots the clip keys **/
};

};  // namespace v3d::animation::rig::constraint
