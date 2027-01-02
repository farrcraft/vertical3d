/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/constraint/Space.h>
#include <api/interchange/rig/constraint/Words.h>
#include <api/interchange/rig/internal/Named.h>

#include <cmath>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include <boost/json.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include "Joints.h"

// The fields of each kind of constraint. A rig's settings and a skeleton's have the same names for
// what both hold, and each template writes the fields that its settings have.
namespace v3d::interchange::rig::write::internal::solver {

inline float valueOf(float value) {
    return value;
}

inline boost::json::array valueOf(const glm::vec2& value) {
    return { value.x, value.y };
}

inline boost::json::array valueOf(const glm::vec3& value) {
    return { value.x, value.y, value.z };
}

inline boost::json::array valueOf(const glm::quat& value) {
    return { value.x, value.y, value.z, value.w };
}

/**
 * What V3D_rig calls a space.
 **/
inline std::string spaceOf(v3d::animation::constraint::Space space) {
    return v3d::interchange::rig::internal::nameOf(constraint::spaces(), space);
}

/**
 * What V3D_rig calls a property of a joint.
 **/
template <typename Property>
std::string propertyOf(const std::map<std::string, Property, std::less<>>& names, Property property) {
    return v3d::interchange::rig::internal::nameOf(names, property);
}

/**
 * The joints that an Ik poses.
 **/
template <typename Ik>
std::vector<std::uint16_t> posedBy(const Ik& settings) {
    std::vector<std::uint16_t> joints{ settings.first };
    if (settings.second) {
        joints.push_back(*settings.second);
    }
    return joints;
}

/**
 * Why a chain that reaches for a target cannot be written, or nothing when it can.
 *
 * @param settings an Ik's or a ChainIk's
 * @param posed the joints of the chain
 * @param joints every joint there is
 **/
template <typename Chain>
std::optional<std::string> whyNotReaching(const Chain& settings, const std::vector<std::uint16_t>& posed, const Joints& joints) {
    if constexpr (requires { settings.length; }) {
        if (!std::isfinite(settings.length)) {
            return "its length is not finite";
        }
    } else {
        if (!std::isfinite(settings.tip.x + settings.tip.y + settings.tip.z)) {
            return "its tip is not finite";
        }
        if (settings.pole) {
            if (const std::optional<std::string> why = joints.whyNotApart(*settings.pole, posed, "pole")) {
                return why;
            }
        }
    }
    return joints.whyNotApart(settings.target, posed, "target");
}

/**
 * Why a slider cannot be written, whatever its clip holds, or nothing when it can.
 **/
template <typename Slider>
std::optional<std::string> whyNotSliding(const Slider& settings) {
    if (!settings.clip) {
        return "it slides through no clip";
    }
    return std::isfinite(settings.reference) ? std::nullopt : std::optional<std::string>("its reference is not finite");
}

/**
 * Write what an Ik and a ChainIk both hold.
 **/
template <typename Chain>
void writeReach(const Chain& settings, const std::vector<std::uint16_t>& posed, const Joints& joints, boost::json::object* made) {
    (*made)["joints"] = joints.nodesOf(posed);
    (*made)["target"] = joints.node(settings.target);
    if constexpr (requires { settings.length; }) {
        (*made)["length"] = settings.length;
    } else {
        if (settings.pole) {
            (*made)["pole"] = joints.node(*settings.pole);
        }
        (*made)["tip"] = valueOf(settings.tip);
    }
    (*made)["weight"] = settings.weight;
    (*made)["softness"] = settings.softness;
    (*made)["on"] = settings.on;
}

template <typename Ik>
void writeIk(const Ik& settings, const Joints& joints, boost::json::object* made) {
    writeReach(settings, posedBy(settings), joints, made);
    (*made)["bend"] = settings.bend;
    (*made)["compress"] = settings.compress;
    (*made)["stretch"] = settings.stretch;
    (*made)["uniform"] = settings.uniform;
    if constexpr (requires { settings.side; }) {
        if (settings.side) {
            (*made)["side"] = valueOf(*settings.side);
        }
    }
}

template <typename Transform>
void writeTransform(const Transform& settings, const Joints& joints, boost::json::object* made) {
    (*made)["joints"] = joints.nodesOf(settings.joints);
    (*made)["target"] = joints.node(settings.target);
    (*made)["targetSpace"] = spaceOf(settings.from);
    (*made)["jointSpace"] = spaceOf(settings.to);
    (*made)["weight"] = settings.weight;
    (*made)["translation"] = valueOf(settings.translation);
    (*made)["rotation"] = settings.rotation;
    (*made)["scale"] = valueOf(settings.scale);
    if constexpr (requires { settings.shear; }) {
        (*made)["shear"] = settings.shear;
    }
    (*made)["offsetTranslation"] = valueOf(settings.offset.translation);
    (*made)["offsetRotation"] = valueOf(settings.offset.rotation);
    (*made)["offsetScale"] = valueOf(settings.offset.scale);
    if constexpr (requires { settings.offset.shear; }) {
        (*made)["offsetShear"] = valueOf(settings.offset.shear);
    }
    (*made)["on"] = settings.on;
    (*made)["add"] = settings.add;
}

/**
 * @param settings a Mapping's
 * @param names what V3D_rig calls each property
 * @param joints every joint there is
 * @param made the constraint, which is given the fields
 **/
template <typename Mapping, typename Property>
void writeMapping(const Mapping& settings, const std::map<std::string, Property, std::less<>>& names, const Joints& joints, boost::json::object* made) {
    (*made)["source"] = joints.node(settings.source);
    (*made)["sourceProperty"] = propertyOf(names, settings.from);
    (*made)["sourceSpace"] = spaceOf(settings.sourceSpace);
    (*made)["joint"] = joints.node(settings.joint);
    (*made)["jointProperty"] = propertyOf(names, settings.to);
    (*made)["jointSpace"] = spaceOf(settings.jointSpace);
    (*made)["weight"] = settings.weight;
    (*made)["inputStart"] = settings.inputStart;
    (*made)["inputEnd"] = settings.inputEnd;
    (*made)["outputStart"] = settings.outputStart;
    (*made)["outputEnd"] = settings.outputEnd;
    (*made)["on"] = settings.on;
    (*made)["add"] = settings.add;
    (*made)["clamp"] = settings.clamp;
}

/**
 * Write a path, all but the points of a skeleton's curve.
 **/
template <typename Path>
void writePath(const Path& settings, const Joints& joints, boost::json::object* made) {
    (*made)["joints"] = joints.nodesOf(settings.joints);
    if constexpr (requires { settings.slot; }) {
        (*made)["slot"] = settings.slot;
    } else {
        (*made)["target"] = joints.node(settings.target);
        (*made)["axis"] = valueOf(settings.axis);
    }
    constraint::write(settings.layout, made);
    (*made)["weight"] = settings.weight;
    (*made)["position"] = settings.position;
    (*made)["spacing"] = settings.spacing;
    (*made)["translation"] = valueOf(settings.translation);
    (*made)["rotation"] = settings.rotation;
    if constexpr (requires { settings.offset; }) {
        (*made)["offset"] = settings.offset;
    }
    (*made)["on"] = settings.on;
}

template <typename Physics>
void writePhysics(const Physics& settings, const Joints& joints, boost::json::object* made) {
    (*made)["joint"] = joints.node(settings.joint);
    if constexpr (requires { settings.tip; }) {
        (*made)["tip"] = valueOf(settings.tip);
    }
    (*made)["weight"] = settings.weight;
    constraint::write(settings.tuning, made);
    (*made)["translation"] = valueOf(settings.translation);
    (*made)["rotation"] = settings.rotation;
    (*made)["scale"] = settings.scale;
    if constexpr (requires { settings.shear; }) {
        (*made)["shear"] = settings.shear;
    }
    (*made)["on"] = settings.on;
}

/**
 * @param settings a Slider's
 * @param names what V3D_rig calls each property
 * @param joints every joint there is
 * @param animation the animation its clip is written as
 * @param made the constraint, which is given the fields
 **/
template <typename Slider, typename Property>
void writeSlider(const Slider& settings, const std::map<std::string, Property, std::less<>>& names, const Joints& joints, std::size_t animation,
    boost::json::object* made) {
    if (settings.source) {
        (*made)["source"] = joints.node(settings.source->joint);
        (*made)["sourceProperty"] = propertyOf(names, settings.source->property);
        (*made)["sourceSpace"] = spaceOf(settings.source->space);
    }
    (*made)["reference"] = settings.reference;
    (*made)["weight"] = settings.weight;
    (*made)["time"] = settings.time;
    (*made)["inputStart"] = settings.inputStart;
    (*made)["inputEnd"] = settings.inputEnd;
    (*made)["timeStart"] = settings.timeStart;
    if (settings.timeEnd) {
        (*made)["timeEnd"] = *settings.timeEnd;
    }
    (*made)["on"] = settings.on;
    (*made)["add"] = settings.add;
    (*made)["loop"] = settings.loop;
    (*made)["animation"] = animation;
}

};  // namespace v3d::interchange::rig::write::internal::solver
