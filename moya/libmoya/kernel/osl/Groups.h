/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/Array.h>
#include <moya/libmoya/kernel/bsdf/Nodes.h>
#include <moya/libmoya/kernel/Float.h>
#include <moya/libmoya/kernel/osl/Group.h>
#include <moya/libmoya/kernel/osl/Scene.h>
#include <moya/libmoya/kernel/Qualifiers.h>

#include <cmath>
#include <cstdint>

#include <glm/common.hpp>

namespace v3d::moya::kernel::osl {

/** The bytes a GPU holds OSL's shader globals in. **/
inline constexpr std::uint32_t kGlobalsBytes = 512;

/** The bytes of memory a point gives its group's closures on a GPU. **/
inline constexpr std::uint32_t kClosureBytes = 4096;

/** The largest float an input of integers holds as a whole number. **/
inline constexpr float kMostInteger = 2147483520.0F;

/**
 * Every group of a render a GPU runs, by the number a material's program names it by, and the
 * scene the services read.
 **/
struct Groups {
    /** An output of a group: the four-byte values it writes, and whether they are integers. **/
    struct Output {
        std::uint32_t floats { 0 };
        std::uint32_t integer { 0 };
    };

    Array<Group> groups;

    /** 1 for each input's float held as an integer, 0 for one held as a float. **/
    Array<std::uint32_t> integerInputs;

    Array<Output> outputs;

    Scene scene{};

    /** The floats a group writes: its outputs', and its closures' flattened after them. **/
    MOYA_KERNEL std::uint32_t floats(const Group & group) const {
        std::uint32_t out = group.closures != 0U ? bsdf::kFlattenedFloats : 0U;
        for (std::uint32_t i = 0; i < group.outputCount; ++i) {
            out += outputs[group.outputs + i].floats;
        }
        return out;
    }

    /**
     * The group of a number, where it runs from count floats of inputs into size floats. It has a
     * callable of its own, its inputs are count, its outputs fit within size and within
     * kMostGroupFloats, and its data within kGroupDataBytes. Null for a group that does not run
     * there.
     **/
    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the group, then inputs and outputs
    MOYA_KERNEL const Group * runnable(std::uint32_t group, std::uint32_t count, std::uint32_t size) const {
        if (group >= groups.size) {
            return nullptr;
        }
        const Group & found = groups[group];
        const std::uint32_t written = floats(found) - (found.closures != 0U ? bsdf::kFlattenedFloats : 0U);
        const bool fits = found.callable >= kFirstGroupCallable && found.inputCount == count && count <= kMostGroupFloats && written <= kMostGroupFloats && floats(found) <= size &&
            found.groupdata <= kGroupDataBytes;
        return fits ? &found : nullptr;
    }
};

/**
 * The four bytes of user data an input's float is given as. A float is given as it is. An
 * integer is the whole number nearest it, held within an int's range, and 0 where it is not
 * finite.
 **/
MOYA_KERNEL inline std::uint32_t userValue(float value, bool integer) {
    if (!integer) {
        return glm::floatBitsToUint(value);
    }
    float held = isFinite(value) ? value : 0.0F;
    if (held < -kMostInteger) {
        held = -kMostInteger;
    } else if (held > kMostInteger) {
        held = kMostInteger;
    }
    const auto whole = static_cast<std::int32_t>(std::round(held));  // checked: finite, and held within an int's range
    return static_cast<std::uint32_t>(whole);
}

/** The float of four bytes of an output: the float itself, or an integer's value. **/
MOYA_KERNEL inline float outputValue(std::uint32_t bits, bool integer) {
    if (integer) {
        return static_cast<float>(static_cast<std::int32_t>(bits));
    }
    return glm::uintBitsToFloat(bits);
}

};  // namespace v3d::moya::kernel::osl
