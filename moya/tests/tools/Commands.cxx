/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Commands.h"

#include <moya/tests/support/Runs.h>

#include <cstddef>
#include <cstdint>
#include <fstream>
#include <ios>
#include <iterator>
#include <string>

#include <boost/filesystem.hpp>

namespace v3d::moya::tracing::commands {

std::string logged(const std::string & arguments, runs::Run * run) {
    const boost::filesystem::path log("v3d.log");
    boost::system::error_code ignored;
    const std::uintmax_t before = boost::filesystem::exists(log) ? boost::filesystem::file_size(log, ignored) : 0;
    *run = runs::moya(arguments);
    std::ifstream stream(log.string(), std::ios::binary);
    stream.seekg(static_cast<std::streamoff>(before));
    return { std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>() };
}

std::string bytesOf(const boost::filesystem::path & path) {
    std::ifstream stream(path.string(), std::ios::binary);
    return { std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>() };
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the file's name, then what it holds
boost::filesystem::path stageOf(const std::string & name, const std::string & text) {
    const boost::filesystem::path made = boost::filesystem::temp_directory_path() / ("v3d_moya_command_line_" + name + ".usda");
    std::ofstream written(made.string(), std::ios::binary);
    written << "#usda 1.0\n" << text;
    return made;
}

std::string parametersIn(std::string printed, const std::string & object) {
    std::erase(printed, '\r');
    // an object's line starts a line, where a handle naming it is within one
    printed.insert(0, "\n");
    const std::size_t named = printed.find("\n" + object + "\n");
    if (named == std::string::npos) {
        return {};
    }
    const std::size_t start = named + object.size() + 2;
    std::size_t end = start;
    while (end < printed.size() && printed[end] == ' ') {
        end = printed.find('\n', end) + 1;
    }
    return printed.substr(start, end - start);
}

};  // namespace v3d::moya::tracing::commands
