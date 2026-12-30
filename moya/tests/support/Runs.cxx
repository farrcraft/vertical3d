/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Runs.h"

#include <cstdlib>
#include <fstream>
#include <ios>
#include <iterator>
#include <string>

#include <boost/filesystem.hpp>

namespace v3d::moya::tracing::runs {

Run moya(const std::string & arguments) {
    return moyaAt(V3D_MOYA_EXECUTABLE, arguments);
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the program, then its arguments
Run moyaAt(const std::string & executable, const std::string & arguments) {
    const boost::filesystem::path printed = boost::filesystem::temp_directory_path() / boost::filesystem::unique_path("v3d_moya_run_%%%%%%%%.txt");
    std::string command = "\"" + executable + "\" " + arguments + " > \"" + printed.string() + "\" 2>&1";
#ifdef _WIN32
    // cmd.exe drops the first and last quote of a command that starts with one
    command = "\"" + command + "\"";
#endif
    Run run;
    // NOLINTNEXTLINE(bugprone-command-processor) - the case runs the real executable
    run.succeeded = std::system(command.c_str()) == 0;
    std::ifstream stream(printed.string(), std::ios::binary);
    run.printed.assign(std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>());
    stream.close();
    boost::system::error_code ignored;
    boost::filesystem::remove(printed, ignored);
    return run;
}

};  // namespace v3d::moya::tracing::runs
