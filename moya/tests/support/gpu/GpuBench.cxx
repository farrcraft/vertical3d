/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "GpuBench.h"

#include <moya/tests/support/Benched.h>

#include <cmath>
#include <cstddef>
#include <map>
#include <string>
#include <vector>

#include <boost/test/unit_test.hpp>

namespace v3d::moya::tracing::cases {
namespace {

/** One short pass at the oldest instruction set, run by the first case that asks for it. **/
const benched::Run & shortPass() {
    static const benched::Run run = benched::bench(V3D_MOYA_BENCH_EXECUTABLE, "--quick --isa " + benched::oldestIsa());
    return run;
}

/** The start of the name moya_bench gives a back end's device in its rows. **/
std::string deviceOf(const std::string & backend) {
    return backend + " on ";
}

/** The one row of a scene on a device in the short pass, its cells split at the bars. **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the scene, then the device
std::vector<std::string> rowOf(const std::string & scene, const std::string & device) {
    const std::vector<std::vector<std::string>> rows = benched::rowsOf(shortPass().printed, scene, device);
    BOOST_TEST_REQUIRE(rows.size() == 1U, scene + " on " + device + " in\n" + shortPass().printed);
    return rows.front();
}

};  // namespace

void aShortPassTracesEveryScene(const std::string & backend) {
    BOOST_TEST_REQUIRE(shortPass().succeeded, shortPass().printed);
    BOOST_TEST(shortPass().printed.find("No " + backend + " GPU is timed") == std::string::npos, shortPass().printed);
    for (const char * scene : { "small triangles", "large triangles", "curves", "instances", "cards", "figure", "motion" }) {
        // the cells after the leading bar: scene, gpu, primitives, gather, build, coherent rate
        // and hits, incoherent rate and hits
        const std::vector<std::string> cells = rowOf(scene, deviceOf(backend));
        BOOST_TEST_REQUIRE(cells.size() >= 10U, scene);
        BOOST_TEST(std::stod(cells[3]) > 0.0, scene);
        BOOST_TEST(std::stod(cells[5]) > 0.0, scene);
        BOOST_TEST(std::stod(cells[6]) > 0.0, scene);
        BOOST_TEST(std::stod(cells[8]) > 0.0, scene);
        BOOST_TEST(std::stod(cells[9]) == std::stod(rowOf(scene, benched::oldestIsa())[10]), scene);
    }
}

void aShortPassCountsRaysAndStages(const std::string & backend) {
    BOOST_TEST_REQUIRE(shortPass().succeeded, shortPass().printed);
    for (const char * scene : { "lit room", "textured room", "fog room", "subsurface room", "hair lock" }) {
        // the cells after the leading bar: scene, gpu, primitives, pixels, samples per pixel,
        // samples and rays a second, and rays per sample. Then come the shares of intersect, a
        // medium, a surface, the shadow rays and every other stage
        const std::vector<std::string> cells = rowOf(scene, deviceOf(backend));
        BOOST_TEST_REQUIRE(cells.size() >= 14U, scene);
        BOOST_TEST(std::stod(cells[6]) > 0.0, scene);
        BOOST_TEST(std::stod(cells[7]) > std::stod(cells[6]), scene);
        const double perSample = std::stod(cells[8]);
        const double cpuPerSample = std::stod(rowOf(scene, benched::oldestIsa())[8]);
        if (std::string(scene) == "textured room") {
            BOOST_TEST(perSample > cpuPerSample, scene << ": " << perSample << " against the CPU's " << cpuPerSample);
        } else {
            BOOST_TEST(std::abs(perSample - cpuPerSample) <= 0.01 * cpuPerSample, scene << ": " << perSample << " against the CPU's " << cpuPerSample);
        }
        double whole = 0.0;
        for (std::size_t i = 9; i < 14U; ++i) {
            whole += std::stod(cells[i]);
        }
        BOOST_TEST(std::stod(cells[9]) > 0.0, scene);
        BOOST_TEST(std::stod(cells[11]) > 0.0, scene);
        BOOST_TEST(std::stod(cells[12]) > 0.0, scene);
        BOOST_TEST(whole <= 100.0, scene);
        const bool media = std::string(scene) == "fog room" || std::string(scene) == "subsurface room";
        BOOST_TEST((std::stod(cells[10]) > 0.0) == media, scene);
    }
}

void aShortPassTimesOutputsAndEdits(const std::string & backend) {
    BOOST_TEST_REQUIRE(shortPass().succeeded, shortPass().printed);
    const std::vector<std::string> outputs = rowOf("lit room with outputs", deviceOf(backend));
    BOOST_TEST_REQUIRE(outputs.size() >= 7U);
    BOOST_TEST(std::stod(outputs[3]) > 0.0);
    const auto byEdit = [](const std::string & device) {
        std::map<std::string, std::vector<std::string>> out;
        for (const std::vector<std::string> & cells : benched::rowsOf(shortPass().printed, "painted room", device)) {
            // the edits' rows have at least 13 cells, and the GPU's rows of sorting fewer
            if (cells.size() >= 13U) {
                out[cells[3]] = cells;
            }
        }
        return out;
    };
    const std::map<std::string, std::vector<std::string>> gpu = byEdit(deviceOf(backend));
    const std::map<std::string, std::vector<std::string>> cpu = byEdit(benched::oldestIsa());
    BOOST_TEST_REQUIRE(gpu.size() == 5U, shortPass().printed);
    for (const auto & [edit, cells] : gpu) {
        BOOST_TEST_REQUIRE(cpu.contains(edit), edit);
        BOOST_TEST(cells[11] == cpu.at(edit)[11], edit);
        BOOST_TEST(std::stod(cells[12]) > 0.0, edit);
    }
    BOOST_TEST(gpu.at("camera move")[11] == "nothing");
}

void aShortPassTimesSorting(const std::string & backend) {
    BOOST_TEST_REQUIRE(shortPass().succeeded, shortPass().printed);
    for (const char * scene : { "painted room", "mixed room" }) {
        std::vector<std::vector<std::string>> rows = benched::rowsOf(shortPass().printed, scene, deviceOf(backend));
        // the painted room's edits are rows of its name too, of at least 13 cells
        std::erase_if(rows, [](const std::vector<std::string> & cells) { return cells.size() >= 13U; });
        BOOST_TEST_REQUIRE(rows.size() == 1U, scene);
        BOOST_TEST(std::stod(rows.front()[3]) > 0.0, scene);
        BOOST_TEST(std::stod(rows.front()[4]) > 0.0, scene);
    }
}

void aShortPassTimesGuidingAndWalks(const std::string & backend) {
    BOOST_TEST_REQUIRE(shortPass().succeeded, shortPass().printed);
    for (const char * scene : { "guided room", "caustic ball" }) {
        const std::vector<std::vector<std::string>> rows = benched::rowsOf(shortPass().printed, scene, deviceOf(backend));
        BOOST_TEST_REQUIRE(rows.size() == 2U, scene);
        // the cells after the leading bar: scene, gpu, sampling, pixels, samples per pixel, the
        // milliseconds, the samples a second, the error and the error at the twin's time
        for (const std::vector<std::string> & cells : rows) {
            BOOST_TEST_REQUIRE(cells.size() >= 10U, scene);
            BOOST_TEST(std::stod(cells[6]) > 0.0, scene);
            BOOST_TEST(std::stod(cells[7]) > 0.0, scene);
            BOOST_TEST(std::stod(cells[8]) > 0.0, scene);
        }
        BOOST_TEST(rows[0][8] != rows[1][8], scene);
    }
}

};  // namespace v3d::moya::tracing::cases
