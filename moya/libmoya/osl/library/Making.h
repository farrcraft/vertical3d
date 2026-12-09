/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstddef>
#include <cstdint>

namespace v3d::moya::osl::library {

/**
 * Receives a text: the name of an attribute a group reads, or why a call failed. The text lives
 * until the function returns.
 **/
using Named = void (*)(void * context, const char * text, std::size_t size);

/** What making a group gives back besides the group. **/
struct Making {
    /** Given the floats of each output, one for each output named. **/
    std::uint32_t * floats { nullptr };

    /** What each function below is given as its first argument. **/
    void * context { nullptr };

    /** Given the name of each attribute the group reads of the point, with no object named. **/
    Named needed { nullptr };

    /** Given why the group is not made. **/
    Named failed { nullptr };

    /** Set to 1 when the group reads attributes whose names are known only while it runs. **/
    std::uint32_t unknown { 0 };
};

};  // namespace v3d::moya::osl::library
