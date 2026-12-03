/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/tests/hip/Hip.h>

#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/device/gpu/HipDevice.h>
#include <moya/libmoya/film/Snapshot.h>
#include <moya/libmoya/scene/Value.h>

#include <cstdint>
#include <stdexcept>
#include <string>
#include <tuple>

#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>

#include "../References.h"

namespace v3d::moya::tracing::hip {
namespace {

namespace film = v3d::moya::film;
namespace scene = v3d::moya::scene;

/**
 * A texture memory, in kilobytes, that holds three of the GPU's pages. textured-floor's chart
 * takes ten, a page for each of its levels but the first, which takes four. Its lookups read more
 * than three, and no one sample of it reads more than three.
 **/
constexpr std::int32_t kSmallPool = 192;

// an RGB build carries no wavelengths, so its pictures are not the committed ones
#ifndef MOYA_RGB

/**
 * Each path scene renders on the GPU as the CPU's committed render, every pixel and the picture's
 * mean within kAllowed standard errors. Both draw the same samples. They differ where a
 * triangle's hardware test rounds a ray to the other side of an edge.
 *
 * Covers the base: 6c8aa8ec ran the stages as kernels on the GPU. Checked by adding each path's
 * radiance five percent too bright in the GPU's accumulate stage, which fails 32 of the 33 scenes.
 **/
BOOST_AUTO_TEST_CASE(moya_hip_paths_every_scene_renders_as_committed_test) {
    device::CpuDevice host;
    // the scenes the GPU renders other than as committed, with the reason: none
    const references::Known known;
    references::pathsAsCommitted(*opened(host), known);
}

#endif

// a render on the GPU gives the same bytes on every run, though its paths finish in any order
BOOST_AUTO_TEST_CASE(moya_hip_paths_a_picture_is_the_same_on_every_run_test) {
    device::CpuDevice host;
    const boost::shared_ptr<device::gpu::HipDevice> gpu = opened(host);
    for (const char * name : { "paths-room", "reference-glass", "volumes-smoke", "volumes-skin", "materials-surfaces" }) {
        BOOST_TEST_CONTEXT(name) {
            const film::Snapshot first = references::rendered(*gpu, name);
            const film::Snapshot second = references::rendered(*gpu, name);
            BOOST_TEST(first.values == second.values);
            BOOST_TEST(first.errors == second.errors);
        }
    }
}

// the paths the surface stage shades are sorted by material, and the order never reaches the
// picture: a scene of many materials gives the same bytes sorted and unsorted. materials-surfaces
// generates paths again after they miss a page
BOOST_AUTO_TEST_CASE(moya_hip_paths_sorting_by_material_leaves_the_picture_test) {
    device::CpuDevice host;
    const boost::shared_ptr<device::gpu::HipDevice> gpu = opened(host);
    for (const char * name : { "materials-lobes", "materials-surfaces", "volumes-glass" }) {
        BOOST_TEST_CONTEXT(name) {
            gpu->sorting(false);
            const film::Snapshot unsorted = references::rendered(*gpu, name);
            gpu->sorting(true);
            const film::Snapshot sorted = references::rendered(*gpu, name);
            BOOST_TEST(sorted.values == unsorted.values);
            BOOST_TEST(sorted.errors == unsorted.errors);
        }
    }
}

// a scene whose textures exceed the GPU's pool of pages renders the bytes a pool that holds them
// all gives. Paths that miss a page are generated again once it is loaded
BOOST_AUTO_TEST_CASE(moya_hip_paths_a_small_pool_renders_as_one_that_holds_every_page_test) {
    device::CpuDevice host;
    const boost::shared_ptr<device::gpu::HipDevice> gpu = opened(host);
    const film::Snapshot held = references::rendered(*gpu, "textured-floor");
    const film::Snapshot small = references::rendered(*gpu, "textured-floor", references::option("textureMemory", scene::Value::integer(kSmallPool)));
    BOOST_TEST(small.values == held.values);
    BOOST_TEST(small.errors == held.errors);
}

// a sample that reads more pages than the pool holds can never finish, so the render is refused
// with that reason. A path of materials-surfaces reads all four of blocks.png's pages
BOOST_AUTO_TEST_CASE(moya_hip_paths_a_sample_whose_pages_do_not_fit_is_refused_test) {
    device::CpuDevice host;
    const boost::shared_ptr<device::gpu::HipDevice> gpu = opened(host);
    const auto small = references::option("textureMemory", scene::Value::integer(kSmallPool));
    BOOST_CHECK_EXCEPTION(std::ignore = references::rendered(*gpu, "materials-surfaces", small), std::runtime_error,
        [](const std::runtime_error & refused) { return std::string(refused.what()).find("pages of texture") != std::string::npos; });
}

};  // namespace
};  // namespace v3d::moya::tracing::hip
