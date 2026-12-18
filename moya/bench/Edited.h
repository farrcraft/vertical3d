/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/integrate/Built.h>

#include <string>

namespace v3d::moya::bench {

/**
 * One build of an interactive render: the edit before it, what it rebuilt, and the seconds from
 * the edit to its first picture. A host of the delegate gives the seconds from the edit to the end
 * of its sync and execute too, which a session has none of.
 **/
struct Edited {
    std::string edit;
    integrate::Built built;
    double first { 0.0 };
    double sync { 0.0 };
};

};  // namespace v3d::moya::bench
