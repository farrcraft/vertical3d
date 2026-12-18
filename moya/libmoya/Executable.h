/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <boost/filesystem/path.hpp>

namespace v3d::moya {

/**
 * The directory of the running executable, where what moya loads at run time is installed beside
 * it unless a host placed it elsewhere.
 *
 * @throws std::runtime_error when the operating system does not give the executable's path
 **/
boost::filesystem::path executableDirectory();

/**
 * The directory moya loads its run-time files from: the CPU's libraries, the GPU back ends'
 * libraries and MaterialX's standard libraries. It is the running executable's, unless a host
 * placed them elsewhere through placeRuntime().
 *
 * @throws std::runtime_error when it is the executable's, and the operating system does not give
 *         the executable's path
 **/
boost::filesystem::path runtimeDirectory();

/**
 * Makes runtimeDirectory() the directory given, for a host that keeps moya's run-time files beside
 * a module of its own rather than beside its executable. Called before moya loads any of them,
 * since a file already loaded is not loaded again.
 **/
void placeRuntime(const boost::filesystem::path & directory);

};  // namespace v3d::moya
