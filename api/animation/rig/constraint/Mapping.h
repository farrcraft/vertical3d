/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/constraint/Constraint.h>
#include <api/animation/constraint/Mapping.h>
#include <api/animation/constraint/Space.h>
#include <api/animation/constraint/Values.h>
#include <api/animation/rig/constraint/Solver.h>

#include <cstddef>
#include <cstdint>
#include <string>

namespace v3d::animation::rig::constraint {

/**
 * One property of a rig's joint driven by a property of another, such as a wheel's turn by how far
 * its axle has moved.
 *
 * A range of the source's property is taken onto a range of the joint's.
 **/
class Mapping final : public Solver {
 public:
    /** Its numbers and switches are in the places a skeleton's mapping has them. **/
    static constexpr std::size_t INPUT_START = animation::constraint::Mapping::INPUT_START;
    static constexpr std::size_t INPUT_END = animation::constraint::Mapping::INPUT_END;
    static constexpr std::size_t OUTPUT_START = animation::constraint::Mapping::OUTPUT_START;
    static constexpr std::size_t OUTPUT_END = animation::constraint::Mapping::OUTPUT_END;
    static constexpr std::size_t ADD = animation::constraint::Mapping::ADD;
    static constexpr std::size_t CLAMP = animation::constraint::Mapping::CLAMP;

    /**
     * One number of a joint's place. An angle is in radians, counter-clockwise.
     **/
    enum class Property : std::uint8_t {
        TranslationX,
        TranslationY,
        Rotation,
        ScaleX,
        ScaleY,
        ShearY  /**< how far the y axis turns on its own **/
    };

    /**
     * What the constraint is set up with. A clip can key every value from the weight down.
     **/
    struct Settings final {
        using Space = animation::constraint::Space;

        std::string name{};
        std::uint16_t source{ 0 };                /**< the joint that is read **/
        Property from{ Property::TranslationX };  /**< what is read of it **/
        Space sourceSpace{ Space::Local };        /**< what the source's place is measured from **/
        std::uint16_t joint{ 0 };                 /**< the joint that is posed **/
        Property to{ Property::TranslationX };    /**< what is posed of it **/
        Space jointSpace{ Space::Local };         /**< what the joint is posed relative to **/
        float weight{ 1.0F };

        /**
         * The source's range. A rotation relative to the source's parent counts whole turns. One in
         * the rig's space is read as the angle nearest the middle of the range, so the range can
         * run past half a circle.
         **/
        float inputStart{ 0.0F };
        float inputEnd{ 1.0F };
        float outputStart{ 0.0F };  /**< the joint's range, which can run downwards **/
        float outputEnd{ 1.0F };
        bool on{ true };

        /**
         * Whether the result is added to the joint's own property, or for a scale multiplies it.
         * When false it replaces the property.
         **/
        bool add{ false };
        bool clamp{ true };  /**< whether the joint stops at the ends of its range, or goes on past them **/
    };

    explicit Mapping(const Settings& settings);

    /**
     * @return what it is set up with
     **/
    const Settings& settings() const noexcept;

    void solve(const animation::constraint::Values& values, const Subject& subject, Solved* pose) const override;

 private:
    static animation::constraint::Constraint constraintOf(const Settings& settings);

    Settings settings_;
};

};  // namespace v3d::animation::rig::constraint
