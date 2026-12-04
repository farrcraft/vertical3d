/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "GpuPaths.h"

#include <moya/libmoya/film/Snapshot.h>
#include <moya/libmoya/scene/Value.h>

#include <cstdint>
#include <stdexcept>
#include <string>
#include <tuple>

#include <boost/test/unit_test.hpp>

#include "References.h"

namespace v3d::moya::tracing::cases {

namespace {

namespace film = v3d::moya::film;
namespace scene = v3d::moya::scene;

/**
 * A texture memory, in kilobytes, that holds three of the GPU's pages. textured-floor's chart
 * takes ten, a page for each of its levels but the first, which takes four. Its lookups read more
 * than three, and no one sample of it reads more than three.
 **/
constexpr std::int32_t kSmallPool = 192;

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

};  // namespace v3d::moya::tracing::cases
