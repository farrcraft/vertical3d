/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/tests/support/Benched.h>

#include <moya/libmoya/device/CpuLibrary.h>
#include <moya/libmoya/device/cpu/Isa.h>

#include <cstdlib>
#include <fstream>
#include <ios>
#include <iterator>
#include <sstream>
#include <string>
#include <vector>

#include <boost/filesystem.hpp>
#include <boost/system/error_code.hpp>

namespace v3d::moya::tracing::benched {

std::string oldestIsa() {
    return device::isaName(device::cpu::kOldestIsa);
}

Run bench(const std::string & executable, const std::string & arguments) {
    const boost::filesystem::path printed = boost::filesystem::temp_directory_path() / boost::filesystem::unique_path("v3d_moya_bench_%%%%%%%%.txt");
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

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the text, the scene, then the device
std::vector<std::vector<std::string>> rowsOf(const std::string & printed, const std::string & scene, const std::string & device) {
    std::string start = "| ";
    start.append(scene).append(" | ").append(device);
    std::vector<std::vector<std::string>> out;
    std::istringstream lines(printed);
    std::string line;
    while (std::getline(lines, line)) {
        if (line.rfind(start, 0) != 0) {
            continue;
        }
        std::vector<std::string> cells;
        std::istringstream split(line);
        std::string cell;
        while (std::getline(split, cell, '|')) {
            cell.erase(0, cell.find_first_not_of(' '));
            cell.erase(cell.find_last_not_of(" \r") + 1);
            cells.push_back(cell);
        }
        out.push_back(cells);
    }
    return out;
}

};  // namespace v3d::moya::tracing::benched
