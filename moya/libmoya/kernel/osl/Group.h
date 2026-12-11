/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/program/Program.h>

#include <cstdint>

namespace v3d::moya::kernel::osl {

/** The direct callable of a GPU's services that makes OSL's shader globals of a point. **/
inline constexpr std::uint32_t kGlobalsCallable = 0;

/** The direct callable of a GPU's services that flattens the closures a group left in Ci. **/
inline constexpr std::uint32_t kFlattenCallable = 1;

/** The first direct callable of a group. **/
inline constexpr std::uint32_t kFirstGroupCallable = 2;

/**
 * The most bytes of group data a group holds on its callable's stack. A GPU runs no group whose
 * data is larger.
 **/
inline constexpr std::uint32_t kGroupDataBytes = 2048;

/** The most floats of a group's inputs, and of its outputs, as many as a program's registers. **/
inline constexpr std::uint32_t kMostGroupFloats = program::kRegisters;

/**
 * A group a GPU runs as a direct callable of its pipeline, by the callable's place among the
 * pipeline's callables, which is below kFirstGroupCallable for a group the pipeline does not
 * hold. Its inputs' flags are the count from a first of Groups::integerInputs, and its outputs the
 * count from a first of Groups::outputs. A group of closures has its Ci flattened after its
 * outputs.
 **/
struct Group {
    std::uint32_t callable { 0 };

    /** The bytes of the group's group data. **/
    std::uint32_t groupdata { 0 };

    std::uint32_t inputs { 0 };
    std::uint32_t inputCount { 0 };
    std::uint32_t outputs { 0 };
    std::uint32_t outputCount { 0 };

    /** 1 for a group whose closures are flattened after its outputs. **/
    std::uint32_t closures { 0 };
};

};  // namespace v3d::moya::kernel::osl
