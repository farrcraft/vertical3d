/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Paths.h"

#include <optional>
#include <string>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/system/error_code.hpp>

namespace v3d::editor::store {

namespace {

/**
 * A path as a whole one with no "." or ".." in it.
 **/
boost::filesystem::path whole(const boost::filesystem::path& path) {
    return boost::filesystem::absolute(path).lexically_normal();
}

/**
 * A directory's path without the separator it can end in.
 **/
boost::filesystem::path trimmed(const boost::filesystem::path& directory) {
    return directory.filename() == "." || directory.filename().empty() ? directory.parent_path() : directory;
}

/**
 * A path from a directory to a file as an entry, or nothing when the directory is not above the
 * file.
 **/
std::optional<std::string> inside(const boost::filesystem::path& entry) {
    if (entry.empty() || *entry.begin() == ".." || entry == ".") {
        return std::nullopt;
    }
    return entry.generic_string();
}

};  // namespace

/**
 **/
std::string entryOf(const boost::filesystem::path& file, const boost::filesystem::path& project) {
    const boost::filesystem::path named = whole(file);
    if (const std::optional<std::string> entry = inside(named.lexically_relative(trimmed(whole(project))))) {
        return *entry;
    }
    // the two can name one place in different ways, through a link or in another case
    boost::system::error_code error;
    const boost::filesystem::path real = boost::filesystem::weakly_canonical(named, error);
    const boost::filesystem::path directory = error ? boost::filesystem::path() : boost::filesystem::weakly_canonical(whole(project), error);
    if (!error) {
        if (const std::optional<std::string> entry = inside(real.lexically_relative(trimmed(directory)))) {
            return *entry;
        }
    }
    return named.generic_string();
}

/**
 **/
boost::filesystem::path fileOf(const std::string& entry, const boost::filesystem::path& project) {
    const boost::filesystem::path named(entry);
    return whole(named.is_absolute() ? named : project / named);
}

};  // namespace v3d::editor::store
