/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "GpuPaths.h"

#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/film/Compare.h>
#include <moya/libmoya/film/Estimate.h>
#include <moya/libmoya/film/Snapshot.h>
#include <moya/libmoya/film/State.h>
#include <moya/libmoya/guide/Field.h>
#include <moya/libmoya/integrate/Render.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/Value.h>
#include <moya/tests/support/References.h>

#include <cmath>
#include <cstdint>
#include <numeric>
#include <optional>
#include <stdexcept>
#include <string>
#include <tuple>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/test/unit_test.hpp>

#include <glm/vec2.hpp>

namespace v3d::moya::tracing::cases {

namespace {

namespace film = v3d::moya::film;
namespace guide = v3d::moya::guide;
namespace integrate = v3d::moya::integrate;
namespace scene = v3d::moya::scene;

/**
 * A texture memory, in kilobytes, that holds three of the GPU's pages. textured-floor's chart
 * takes ten, a page for each of its levels but the first, which takes four. Its lookups read more
 * than three, and no one sample of it reads more than three.
 **/
constexpr std::int32_t kSmallPool = 192;

/**
 * How far apart the CPU's and a GPU's sums of what a field took may lie, as a share of the CPU's.
 * Both draw the same samples, and differ where a triangle's hardware test rounds a ray to the
 * other side of an edge.
 **/
constexpr double kTakenApart = 0.001;

/** A change that guides a render. **/
void guiding(scene::Scene & scene) {
    references::option("guiding", scene::Value::integer(1))(scene);
}

/** The sum of what a checkpoint's field took since its last update. **/
double takenIn(const film::State & state) {
    const std::optional<guide::Field> field = guide::Field::read(state.guide);
    BOOST_TEST_REQUIRE(field.has_value());
    const std::vector<std::uint64_t> sums = field.has_value() ? field->taken().sums : std::vector<std::uint64_t> {};
    return static_cast<double>(std::accumulate(sums.begin(), sums.end(), std::uint64_t { 0 }));
}

/** The mean luminance of a whole picture, with its standard error. **/
film::Estimate wholeOf(const film::Snapshot & picture) {
    return film::mean(picture, glm::uvec2 { 0U }, glm::uvec2 { static_cast<std::uint32_t>(picture.resolution.x), static_cast<std::uint32_t>(picture.resolution.y) });
}

/** A checkpoint's path in the temporary directory, with no file there. **/
std::string checkpointNamed(const std::string & name) {
    const boost::filesystem::path path = boost::filesystem::temp_directory_path() / ("v3d_gpu_guiding_" + name + ".exr");
    boost::system::error_code ignored;
    boost::filesystem::remove(path, ignored);
    return path.string();
}

};  // namespace

void aPictureIsTheSameOnEveryRun(GpuDevice & gpu) {
    for (const char * name : { "paths-room", "reference-glass", "volumes-smoke", "volumes-skin", "materials-surfaces" }) {
        BOOST_TEST_CONTEXT(name) {
            const film::Snapshot first = references::rendered(gpu, name);
            const film::Snapshot second = references::rendered(gpu, name);
            BOOST_TEST(first.values == second.values);
            BOOST_TEST(first.errors == second.errors);
        }
    }
}

void sortingByMaterialLeavesThePicture(GpuDevice & gpu) {
    // materials-surfaces generates paths again after they miss a page
    for (const char * name : { "materials-lobes", "materials-surfaces", "volumes-glass" }) {
        BOOST_TEST_CONTEXT(name) {
            gpu.sorting(false);
            const film::Snapshot unsorted = references::rendered(gpu, name);
            gpu.sorting(true);
            const film::Snapshot sorted = references::rendered(gpu, name);
            BOOST_TEST(sorted.values == unsorted.values);
            BOOST_TEST(sorted.errors == unsorted.errors);
        }
    }
}

void aSmallPoolRendersAsOneThatHoldsEveryPage(GpuDevice & gpu) {
    const film::Snapshot held = references::rendered(gpu, "textured-floor");
    const film::Snapshot small = references::rendered(gpu, "textured-floor", references::option("textureMemory", scene::Value::integer(kSmallPool)));
    BOOST_TEST(small.values == held.values);
    BOOST_TEST(small.errors == held.errors);
}

void aSampleWhosePagesDoNotFitIsRefused(GpuDevice & gpu) {
    // a path of materials-surfaces reads all four of blocks.png's pages
    const auto small = references::option("textureMemory", scene::Value::integer(kSmallPool));
    BOOST_CHECK_EXCEPTION(std::ignore = references::rendered(gpu, "materials-surfaces", small), std::runtime_error,
        [](const std::runtime_error & refused) { return std::string(refused.what()).find("pages of texture") != std::string::npos; });
}

#ifndef MOYA_RGB

void aGuidedRenderAgreesWithTheCpus(GpuDevice & gpu) {
    device::CpuDevice host;
    const film::Snapshot guided = references::rendered(gpu, "paths-room", guiding);
    const film::Snapshot plain = references::rendered(gpu, "paths-room");
    BOOST_TEST(guided.values != plain.values);
    BOOST_TEST(references::pathDiffers(guided, references::rendered(host, "paths-room", guiding)) == "");
    const film::Snapshot again = references::rendered(gpu, "paths-room", guiding);
    BOOST_TEST(again.values == guided.values);
    BOOST_TEST(again.errors == guided.errors);
}

void aGuidedRenderTrainsTheCpusField(GpuDevice & gpu) {
    // stopped after three passes of 16 samples, the field has been updated at each power of two up
    // to 32, and holds what the samples since took
    const integrate::Checkpoints checkpoints { .path = checkpointNamed("trains"), .stop = [](std::uint32_t passes) { return passes == 3U; } };
    device::CpuDevice host;
    const double onCpu = takenIn(references::checkpointed(host, "paths-room", checkpoints, guiding));
    const double onGpu = takenIn(references::checkpointed(gpu, "paths-room", checkpoints, guiding));
    boost::system::error_code ignored;
    boost::filesystem::remove(checkpoints.path, ignored);
    BOOST_TEST(onCpu > 0.0);
    BOOST_TEST(std::abs(onGpu - onCpu) < kTakenApart * onCpu, "the GPU's field took " << onGpu << " where the CPU's took " << onCpu);
}

void aWalkedRenderAgreesWithTheCpus(GpuDevice & gpu) {
    device::CpuDevice host;
    const film::Snapshot walked = references::rendered(gpu, "volumes-glass", references::glassFromBeside(true));
    const film::Snapshot plain = references::rendered(gpu, "volumes-glass", references::glassFromBeside(false));
    BOOST_TEST(film::sigmas(wholeOf(walked), wholeOf(plain)) > 8.0F);
    BOOST_TEST(wholeOf(walked).value > wholeOf(plain).value);
    BOOST_TEST(references::pathDiffers(walked, references::rendered(host, "volumes-glass", references::glassFromBeside(true))) == "");
    const film::Snapshot again = references::rendered(gpu, "volumes-glass", references::glassFromBeside(true));
    BOOST_TEST(again.values == walked.values);
    BOOST_TEST(again.errors == walked.errors);
}

#endif

};  // namespace v3d::moya::tracing::cases
