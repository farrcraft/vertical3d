/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/Pose.h>
#include <api/animation/constraint/Constraint.h>
#include <api/animation/constraint/Solver.h>
#include <api/animation/constraint/Space.h>
#include <api/animation/constraint/Values.h>

#include <cstddef>
#include <cstdint>
#include <string>

#include <glm/gtc/quaternion.hpp>

namespace v3d::animation::constraint {

/**
 * One property of a skeleton's joint driven by a property of another, such as a wheel's turn by how
 * far its axle has moved.
 *
 * A range of the source's property is taken onto a range of the joint's.
 **/
class Mapping final : public Solver {
 public:
    static constexpr std::size_t INPUT_START = 1;   /**< the number the source's range starts at **/
    static constexpr std::size_t INPUT_END = 2;     /**< the number the source's range ends at **/
    static constexpr std::size_t OUTPUT_START = 3;  /**< the number the start of the source's range gives **/
    static constexpr std::size_t OUTPUT_END = 4;    /**< the number the end of the source's range gives **/
    static constexpr std::size_t ADD = 1;           /**< the switch that adds to the joint's own property **/
    static constexpr std::size_t CLAMP = 2;         /**< the switch that stops the joint at the ends of its range **/

    /**
     * One number of a joint's place. A rotation is in radians about one of the joint's own axes,
     * and leaves out any turn about the other two.
     **/
    enum class Property : std::uint8_t {
        TranslationX,
        TranslationY,
        TranslationZ,
        RotationX,
        RotationY,
        RotationZ,
        ScaleX,
        ScaleY,
        ScaleZ
    };

    /**
     * What the constraint is set up with. A clip can key every value from the weight down.
     **/
    struct Settings final {
        std::string name{};
        std::uint16_t source{ 0 };                       /**< the joint that is read **/
        Property from{ Property::TranslationX };         /**< what is read of it **/
        Space sourceSpace{ Space::Local };               /**< what the source's place is measured from **/
        glm::quat sourceRest = glm::identity<glm::quat>();  /**< the source's turn where its angles are 0 **/
        std::uint16_t joint{ 0 };                        /**< the joint that is posed **/
        Property to{ Property::TranslationX };           /**< what is posed of it **/
        Space jointSpace{ Space::Local };                /**< what the joint is posed relative to **/
        glm::quat jointRest = glm::identity<glm::quat>();   /**< the joint's turn where its angles are 0 **/
        float weight{ 1.0F };

        /**
         * The source's range. A rotation is read as the angle nearest the middle of it, so the
         * range can run past half a circle.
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

    void solve(const Values& values, const Subject& subject, Solved* pose) const override;

 private:
    /**
     * Which of a joint's three values a property is of.
     **/
    enum class Channel : std::uint8_t {
        Translation,
        Rotation,
        Scale
    };

    static constexpr int AXES = 3;  /**< how many properties each channel has, in the order of the axes **/

    static Constraint constraintOf(const Settings& settings);
    static Channel channelOf(Property property);
    static glm::length_t axisOf(Property property);

    /**
     * One property of a place.
     *
     * @param place the joint's
     * @param property which one
     * @param rest the turn an angle is measured from
     **/
    static float valueOf(const Pose::Joint& place, Property property, const glm::quat& rest);

    /**
     * Change one property of a place.
     *
     * @param value what the property becomes, or what is added to it
     * @param values whether to add, and the weight
     * @param place written to
     **/
    void change(float value, const Values& values, Pose::Joint* place) const;

    Settings settings_;
};

};  // namespace v3d::animation::constraint
