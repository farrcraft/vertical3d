/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <string>

#include <boost/filesystem/path.hpp>

namespace v3d::editor::store {

/**
 * What a scene names a file by: its path from the project's directory for a file inside it, and its
 * whole path for any other. It has "/" between directories.
 *
 * @param file the file, which need not be there. A relative one is from the working directory
 * @param project the project's directory, which need not be there
 **/
std::string entryOf(const boost::filesystem::path& file, const boost::filesystem::path& project);

/**
 * The file an entry names, as a whole path. It undoes entryOf().
 *
 * @param entry a path from the project's directory, or a whole one
 * @param project the project's directory
 **/
boost::filesystem::path fileOf(const std::string& entry, const boost::filesystem::path& project);

};  // namespace v3d::editor::store
