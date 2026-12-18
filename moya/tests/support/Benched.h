/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <string>
#include <vector>

/**
 * Runs moya_bench and reads its tables, for the cases of moya's suite and of the HIP suite that
 * check what it prints.
 **/
namespace v3d::moya::tracing::benched {

/** What a run of moya_bench printed, and whether it exited with success. **/
struct Run {
    bool succeeded { false };
    std::string printed;
};

/**
 * Runs the moya_bench at a path with the arguments, and keeps what it printed to stdout and
 * stderr.
 **/
Run bench(const std::string & executable, const std::string & arguments);

/**
 * The name of this architecture's oldest instruction set, as moya_bench's tables name it. Every
 * processor of the architecture runs it, so a short pass asks for it.
 **/
std::string oldestIsa();

/**
 * The cells of each row of a table that starts with a scene's name, followed by a device's name
 * that starts with the one given, split at the bars. The first cell is the empty one before the
 * leading bar, so the scene's name is the second and the device's the third.
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the text, the scene, then the device
std::vector<std::vector<std::string>> rowsOf(const std::string & printed, const std::string & scene, const std::string & device);

};  // namespace v3d::moya::tracing::benched
