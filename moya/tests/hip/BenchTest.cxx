/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/tests/Benched.h>

#include <cmath>
#include <cstddef>
#include <map>
#include <string>
#include <vector>

#include <boost/test/unit_test.hpp>

namespace v3d::moya::tracing::hip {
namespace {

/** The start of the name moya_bench gives a HIP device in its rows. **/
constexpr const char * kGpu = "HIP on ";

/**
 * One short pass at SSE4.2, run by the first case that asks for it. A build with the HIP back end
 * times the GPU after the CPU, so the pass holds the rows of both.
 **/
const benched::Run & shortPass() {
    static const benched::Run run = benched::bench(V3D_MOYA_BENCH_EXECUTABLE, "--quick --isa sse42");
    return run;
}

/** The one row of a scene on a device in the short pass, its cells split at the bars. **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the scene, then the device
std::vector<std::string> rowOf(const std::string & scene, const std::string & device) {
    const std::vector<std::vector<std::string>> rows = benched::rowsOf(shortPass().printed, scene, device);
    BOOST_TEST_REQUIRE(rows.size() == 1U, scene + " on " + device + " in\n" + shortPass().printed);
    return rows.front();
}

// the short pass opens the GPU and traces every fixed scene through HIP RT. Each row holds its
// primitives and a time to build, and both kinds of ray are traced at a rate. The incoherent rays
// meet as many things as the CPU's do, since both trace the same rays through one scene
BOOST_AUTO_TEST_CASE(moya_hip_bench_a_short_pass_traces_every_scene_on_the_gpu_test) {
    BOOST_TEST_REQUIRE(shortPass().succeeded, shortPass().printed);
    BOOST_TEST(shortPass().printed.find("No GPU is timed") == std::string::npos, shortPass().printed);
    for (const char * scene : { "small triangles", "large triangles", "curves", "instances", "motion" }) {
        // the cells after the leading bar: scene, gpu, primitives, gather, build, coherent rate
        // and hits, incoherent rate and hits
        const std::vector<std::string> cells = rowOf(scene, kGpu);
        BOOST_TEST_REQUIRE(cells.size() >= 10U, scene);
        BOOST_TEST(std::stod(cells[3]) > 0.0, scene);
        BOOST_TEST(std::stod(cells[5]) > 0.0, scene);
        BOOST_TEST(std::stod(cells[6]) > 0.0, scene);
        BOOST_TEST(std::stod(cells[8]) > 0.0, scene);
        BOOST_TEST(std::stod(cells[9]) == std::stod(rowOf(scene, "sse42")[10]), scene);
    }
}

// the short pass times the integrator on the GPU over each scene the CPU's tables time. A counted
// render counts the rays the GPU's stages trace. A sample traces as many rays on the GPU as on the
// CPU, within a hundredth, since each sample makes the same choices on both. The textured room
// is the exception, and traces more: a path that misses a page of texture is generated again once
// the page is loaded, and traces its rays again. Each stage takes a share of the time, a medium's
// stage only in a scene of media, and the shares sum to no more than the whole
BOOST_AUTO_TEST_CASE(moya_hip_bench_a_short_pass_counts_the_gpu_s_rays_and_stages_test) {
    BOOST_TEST_REQUIRE(shortPass().succeeded, shortPass().printed);
    for (const char * scene : { "lit room", "textured room", "fog room", "subsurface room", "hair lock" }) {
        // the cells after the leading bar: scene, gpu, primitives, pixels, samples per pixel,
        // samples and rays a second, and rays per sample. Then come the shares of intersect, a
        // medium, a surface, the shadow rays and every other stage
        const std::vector<std::string> cells = rowOf(scene, kGpu);
        BOOST_TEST_REQUIRE(cells.size() >= 14U, scene);
        BOOST_TEST(std::stod(cells[6]) > 0.0, scene);
        BOOST_TEST(std::stod(cells[7]) > std::stod(cells[6]), scene);
        const double perSample = std::stod(cells[8]);
        const double cpuPerSample = std::stod(rowOf(scene, "sse42")[8]);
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

// the short pass times the room with its outputs on the GPU, and a render session over the painted
// room. Each edit rebuilds on the GPU what it rebuilds on the CPU, a camera move nothing, and gives
// a picture in a time
BOOST_AUTO_TEST_CASE(moya_hip_bench_a_short_pass_times_outputs_and_edits_on_the_gpu_test) {
    BOOST_TEST_REQUIRE(shortPass().succeeded, shortPass().printed);
    const std::vector<std::string> outputs = rowOf("lit room with outputs", kGpu);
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
    const std::map<std::string, std::vector<std::string>> gpu = byEdit(kGpu);
    const std::map<std::string, std::vector<std::string>> cpu = byEdit("sse42");
    BOOST_TEST_REQUIRE(gpu.size() == 5U, shortPass().printed);
    for (const auto & [edit, cells] : gpu) {
        BOOST_TEST_REQUIRE(cpu.contains(edit), edit);
        BOOST_TEST(cells[11] == cpu.at(edit)[11], edit);
        BOOST_TEST(std::stod(cells[12]) > 0.0, edit);
    }
    BOOST_TEST(gpu.at("camera move")[11] == "nothing");
}

// the short pass times the painted room and the mixed room on the GPU, unsorted and sorted
//
// Covers the base: 82f1eb00 added the table of sorting. Checked by leaving the mixed room out of
// it, which fails the case.
BOOST_AUTO_TEST_CASE(moya_hip_bench_a_short_pass_times_sorting_on_the_gpu_test) {
    BOOST_TEST_REQUIRE(shortPass().succeeded, shortPass().printed);
    for (const char * scene : { "painted room", "mixed room" }) {
        std::vector<std::vector<std::string>> rows = benched::rowsOf(shortPass().printed, scene, kGpu);
        // the painted room's edits are rows of its name too, of at least 13 cells
        std::erase_if(rows, [](const std::vector<std::string> & cells) { return cells.size() >= 13U; });
        BOOST_TEST_REQUIRE(rows.size() == 1U, scene);
        BOOST_TEST(std::stod(rows.front()[3]) > 0.0, scene);
        BOOST_TEST(std::stod(rows.front()[4]) > 0.0, scene);
    }
}

};  // namespace
};  // namespace v3d::moya::tracing::hip
