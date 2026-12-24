/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <string>

/**
 * The moya executable run as a user runs it, from the suite's directory, so that a scene names
 * its files under data/ as the suite's own reads do.
 **/
namespace v3d::moya::tracing::runs {

/** What a run of moya printed, and whether it exited with success. **/
struct Run {
    bool succeeded { false };
    std::string printed;
};

/** Runs the moya executable with the arguments, and keeps what it printed to stdout and stderr. **/
Run moya(const std::string & arguments);

/** Runs moya as moya() does, by the path given, such as a link to it. **/
Run moyaAt(const std::string & executable, const std::string & arguments);

};  // namespace v3d::moya::tracing::runs
