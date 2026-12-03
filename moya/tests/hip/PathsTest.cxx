/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/tests/hip/Hip.h>
#include <moya/tests/hip/Rendered.h>

#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/device/gpu/HipDevice.h>
#include <moya/libmoya/film/Compare.h>
#include <moya/libmoya/film/Snapshot.h>
#include <moya/libmoya/scene/Value.h>

#include <cmath>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <tuple>

#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>

namespace v3d::moya::tracing::hip {
namespace {

namespace film = v3d::moya::film;
namespace scene = v3d::moya::scene;

/**
 * The reference scenes the HIP device's integrator renders: every one the path tracer's reference
 * case renders. They hold every kind of primitive, displacement, mesh, linked and IES lights, depth
 * of field and motion. They hold cut-out surfaces, OpenPBR's lobes, textures, media, grids,
 * subsurface walks and hair.
 **/
constexpr const char * kScenes[] = {
    "paths-furnace",
    "paths-room",
    "paths-shapes",
    "paths-standard",
    "paths-mesh",
    "paths-linked",
    "paths-ies",
    "materials-furnace",
    "materials-lobes",
    "materials-surfaces",
    "materials-displaced",
    "volumes-fog",
    "volumes-chromatic",
    "volumes-glass",
    "volumes-smoke",
    "volumes-fire",
    "volumes-marble",
    "volumes-skin",
    "volumes-hair",
    "raytrace-lit-quad",
    "raytrace-spheres",
    "raytrace-triangle",
    "reference-area",
    "reference-bump",
    "reference-displaced",
    "reference-focus",
    "reference-glass",
    "reference-motion",
    "reference-polygon",
    "reference-shaded",
    "reference-shadow",
    "spec-cube",
    "textured",
};

/**
 * How many standard errors a pixel of the GPU's picture may lie from the CPU's, as the reference
 * cases allow between a render and its committed one. Both draw the same samples. They differ
 * where a triangle's hardware test rounds a ray to the other side of an edge, and where HIP RT
 * asks about the cut-out surfaces along a ray in another order.
 **/
constexpr float kAllowed = 5.0F;

/**
 * A texture memory, in kilobytes, that holds three of the GPU's pages. textured-floor's chart
 * takes ten, a page for each of its levels but the first, which takes four. Its lookups read more
 * than three, and no one sample of it reads more than three.
 **/
constexpr std::int32_t kSmallPool = 192;

/**
 * How many standard errors the GPU's picture lies from the CPU's: the further of its furthest pixel
 * and of its mean luminance over the whole picture.
 **/
float apart(const film::Snapshot & picture, const film::Snapshot & reference) {
    const float pixel = film::furthest(picture, reference).sigmas;
    return std::fmax(pixel, film::sigmas(film::mean(picture, { 0, 0 }, picture.resolution), film::mean(reference, { 0, 0 }, reference.resolution)));
}

// each reference scene renders on the GPU as it does on the CPU, every pixel and the picture's
// mean within kAllowed standard errors
BOOST_AUTO_TEST_CASE(moya_hip_paths_every_scene_renders_as_on_the_cpu_test) {
    device::CpuDevice host;
    const boost::shared_ptr<device::gpu::HipDevice> gpu = opened(host);
    for (const char * name : kScenes) {
        BOOST_TEST_CONTEXT(name) {
            const film::Snapshot picture = rendered(*gpu, name);
            const film::Snapshot reference = rendered(host, name);
            BOOST_REQUIRE(picture.resolution == reference.resolution);
            const film::Furthest furthest = film::furthest(picture, reference);
            BOOST_TEST(furthest.sigmas < kAllowed, "pixel " << furthest.pixel.x << ", " << furthest.pixel.y << " lies " << furthest.sigmas << " errors away");
            BOOST_TEST(apart(picture, reference) < kAllowed, "the picture lies " << apart(picture, reference) << " errors away");
            BOOST_TEST(furthest.unmeasured == 0U);
        }
    }
}

// a render on the GPU gives the same bytes on every run, though its paths finish in any order
BOOST_AUTO_TEST_CASE(moya_hip_paths_a_picture_is_the_same_on_every_run_test) {
    device::CpuDevice host;
    const boost::shared_ptr<device::gpu::HipDevice> gpu = opened(host);
    for (const char * name : { "paths-room", "reference-glass", "volumes-smoke", "volumes-skin", "materials-surfaces" }) {
        BOOST_TEST_CONTEXT(name) {
            const film::Snapshot first = rendered(*gpu, name);
            const film::Snapshot second = rendered(*gpu, name);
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
            const film::Snapshot unsorted = rendered(*gpu, name);
            gpu->sorting(true);
            const film::Snapshot sorted = rendered(*gpu, name);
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
    const film::Snapshot held = rendered(*gpu, "textured-floor");
    const film::Snapshot small = rendered(*gpu, "textured-floor", option("textureMemory", scene::Value::integer(kSmallPool)));
    BOOST_TEST(small.values == held.values);
    BOOST_TEST(small.errors == held.errors);
}

// a sample that reads more pages than the pool holds can never finish, so the render is refused
// with that reason. A path of materials-surfaces reads all four of blocks.png's pages
BOOST_AUTO_TEST_CASE(moya_hip_paths_a_sample_whose_pages_do_not_fit_is_refused_test) {
    device::CpuDevice host;
    const boost::shared_ptr<device::gpu::HipDevice> gpu = opened(host);
    BOOST_CHECK_EXCEPTION(std::ignore = rendered(*gpu, "materials-surfaces", option("textureMemory", scene::Value::integer(kSmallPool))), std::runtime_error,
        [](const std::runtime_error & refused) { return std::string(refused.what()).find("pages of texture") != std::string::npos; });
}

};  // namespace
};  // namespace v3d::moya::tracing::hip
