/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/tests/support/Runs.h>

#include <string>

#include <boost/filesystem.hpp>

/**
 * The scene, the files and the readings that more than one file of moya's command-line cases
 * shares.
 **/
namespace v3d::moya::tracing::commands {

/** The scene every case reads, from the suite's data. **/
inline constexpr const char * kScene = "--file data/raytrace/raytrace-spheres.rib";

/**
 * Runs moya as moya() does, and gives what the run added to the log, v3d.log in the suite's
 * directory, where moya writes its log.
 **/
std::string logged(const std::string & arguments, runs::Run * run);

/** A file's bytes. **/
std::string bytesOf(const boost::filesystem::path & path);

/** A USD file holding a text, in the system's temporary directory. **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the file's name, then what it holds
boost::filesystem::path stageOf(const std::string & name, const std::string & text);

/**
 * The parameters of one object of a description moya printed, without the line that names it, or
 * empty when it printed no such object. Its lines end in LF, as Windows' CRLF is read as one.
 **/
std::string parametersIn(std::string printed, const std::string & object);

};  // namespace v3d::moya::tracing::commands
