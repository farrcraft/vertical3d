/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/device/Buffer.h>
#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/device/Device.h>
#include <moya/libmoya/device/Traversal.h>
#include <moya/libmoya/device/cuda/Traversal.h>
#include <moya/libmoya/device/gpu/CudaDevice.h>
#include <moya/libmoya/device/gpu/CudaTraversal.h>
#include <moya/libmoya/geometry/Prototypes.h>
#include <moya/libmoya/kernel/geometry/Hit.h>
#include <moya/libmoya/kernel/geometry/Ray.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Kinds.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/Value.h>
#include <moya/tests/cuda/support/Cuda.h>
#include <moya/tests/cuda/support/programs/Filtered.h>
#include <moya/tests/support/gpu/GpuTracing.h>
#include <moya/tests/support/Tracing.h>

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include <boost/test/unit_test.hpp>

#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::moya::tracing::cuda {
namespace {

namespace device = v3d::moya::device;
namespace geometry = v3d::moya::geometry;
namespace kernel = v3d::moya::kernel;
namespace scene = v3d::moya::scene;
typedef v3d::moya::device::CpuDevice CpuDevice;

/**
 * The rays of the moving case that may disagree with the CPU. OptiX turns an instance between two
 * keys along the straight line between their rotations, not along moya's arc. The keys hold the
 * two within a small angle, so only a ray that grazes an edge may fall to either side.
 **/
constexpr std::size_t kMovedApart = 80;

/** What OptiX built for a traversal, rather than kept. **/
cases::Built builtOf(const device::Traversal & traversal) {
    const auto & held = dynamic_cast<const device::gpu::CudaTraversal &>(traversal);
    return cases::Built { .geometries = held.builtGeometries(), .scenes = held.builtScenes(), .refit = held.updatedGeometries() };
}

/**
 * Traces rays through the prototypes on the GPU, with a filter that refuses hits on odd primitives,
 * or every hit.
 **/
cases::Refused refused(const geometry::Prototypes & prototypes, const std::vector<kernel::geometry::Ray> & rays, bool all) {
    CpuDevice host(1);
    const auto gpu = opened(host);
    const device::gpu::CudaTraversal traversal(*gpu, prototypes, nullptr, std::span<const std::uint32_t> {});
    BOOST_REQUIRE(traversal.structures().has_value());
    const auto code = gpu->load({ V3D_MOYA_CUDA_FILTERED }).value();
    const std::vector<std::uint32_t> zeros(rays.size(), 0U);
    const auto input = device::uploaded(*gpu, rays);
    const auto nearest = gpu->allocate(rays.size() * sizeof(kernel::geometry::Hit));
    const auto any = device::uploaded(*gpu, zeros);
    const auto nearestAsked = device::uploaded(*gpu, zeros);
    const auto anyAsked = device::uploaded(*gpu, zeros);
    const device::cuda::DeviceTraversal & structures = *traversal.structures();
    const Filtered params { .traversal = RefusingTraversal { .handle = structures.handle,
                                .placings = structures.placings,
                                .primitives = structures.primitives,
                                .open = structures.open,
                                .close = structures.close },
        .rays = device::view<kernel::geometry::Ray>(*input),
        .nearest = device::view<kernel::geometry::Hit>(*nearest),
        .any = device::view<std::uint32_t>(*any),
        .nearestAsked = device::view<std::uint32_t>(*nearestAsked),
        .anyAsked = device::view<std::uint32_t>(*anyAsked),
        .all = all ? 1U : 0U };
    gpu->launch(*code, "moya_filtered", glm::uvec2 { static_cast<std::uint32_t>(rays.size()), 1U }, params);
    cases::Refused out { .nearest = std::vector<kernel::geometry::Hit>(rays.size()), .any = zeros, .nearestAsked = zeros, .anyAsked = zeros };
    gpu->download(*nearest, out.nearest.data(), rays.size() * sizeof(kernel::geometry::Hit));
    gpu->download(*any, out.any.data(), rays.size() * sizeof(std::uint32_t));
    gpu->download(*nearestAsked, out.nearestAsked.data(), rays.size() * sizeof(std::uint32_t));
    gpu->download(*anyAsked, out.anyAsked.data(), rays.size() * sizeof(std::uint32_t));
    return out;
}

BOOST_AUTO_TEST_CASE(moya_cuda_the_hierarchy_finds_triangles_through_nested_groups_test) {
    CpuDevice host(0);
    cases::theHierarchyFindsTrianglesThroughNestedGroups(*opened(host));
}

// OptiX reaches these through moya's own tests as intersection programs inside its boxes
BOOST_AUTO_TEST_CASE(moya_cuda_the_hierarchy_finds_points_and_quadrics_test) {
    CpuDevice host(0);
    cases::theHierarchyFindsPointsAndQuadrics(*opened(host));
}

BOOST_AUTO_TEST_CASE(moya_cuda_the_hierarchy_finds_curves_test) {
    CpuDevice host(0);
    cases::theHierarchyFindsCurves(*opened(host));
}

BOOST_AUTO_TEST_CASE(moya_cuda_the_hierarchy_finds_moving_geometry_and_instances_test) {
    CpuDevice host(0);
    cases::theHierarchyFindsMovingGeometryAndInstances(*opened(host), kMovedApart);
}

BOOST_AUTO_TEST_CASE(moya_cuda_the_hierarchy_keeps_depth_and_visibility_test) {
    CpuDevice host(0);
    cases::theHierarchyKeepsDepthAndVisibility(*opened(host));
}

BOOST_AUTO_TEST_CASE(moya_cuda_the_hit_view_is_the_cpus_test) {
    CpuDevice host(0);
    cases::theHitViewIsTheCpus(*opened(host));
}

BOOST_AUTO_TEST_CASE(moya_cuda_a_cut_out_surface_asks_the_filter_test) {
    cases::aCutOutSurfaceAsksTheFilter(refused);
}

BOOST_AUTO_TEST_CASE(moya_cuda_a_cut_out_surface_refused_everywhere_is_passed_through_test) {
    cases::aCutOutSurfaceRefusedEverywhereIsPassedThrough(refused);
}

BOOST_AUTO_TEST_CASE(moya_cuda_the_hierarchy_meets_figures_by_their_order_test) {
    CpuDevice host(0);
    cases::theHierarchyMeetsFiguresByTheirOrder(*opened(host));
}

BOOST_AUTO_TEST_CASE(moya_cuda_a_figures_parts_ask_the_filter_test) {
    cases::aFiguresPartsAskTheFilter(refused);
}

BOOST_AUTO_TEST_CASE(moya_cuda_an_edit_makes_a_mesh_a_part_test) {
    CpuDevice host(0);
    cases::anEditMakesAMeshAPart(*opened(host), builtOf);
}

BOOST_AUTO_TEST_CASE(moya_cuda_an_edit_rebuilds_only_what_it_touched_test) {
    CpuDevice host(0);
    cases::anEditRebuildsOnlyWhatItTouched(*opened(host), builtOf);
}

// building for updating, a mesh given new points of the same count is refit in place, and the
// scene that places it is built again. A mesh given more points is built again
BOOST_AUTO_TEST_CASE(moya_cuda_an_edit_refits_a_mesh_when_building_for_updates_test) {
    std::uint32_t seed = 31;
    scene::Scene scene(scene::kinds());
    shutter(scene);
    const scene::Handle cloud = mesh(scene, "cloud", scattered(200, 10.0F, 0.8F, seed));
    const scene::Handle other = mesh(scene, "other", scattered(200, 10.0F, 0.8F, seed));
    instanced(scene, "cloud", cloud, {}, randomly(10.0F, seed));
    instanced(scene, "other", other, {}, randomly(10.0F, seed));
    cases::applied(scene);
    const std::vector<kernel::geometry::Ray> rays = cases::randomRays(4000, -10.0F, 20.0F, seed);

    CpuDevice host(0);
    const auto gpu = opened(host);
    gpu->building(device::Device::Building::Updating);
    cases::Kept kept(*gpu, builtOf);
    std::size_t hits = 0;
    BOOST_TEST((kept.update(scene) == cases::Built { .geometries = 2, .scenes = 1 }));
    BOOST_TEST(kept.apart(scene, rays, hits) == 0U);

    scene.set(cloud, "P", scene::Value::points(scattered(200, 10.0F, 0.8F, seed)));
    cases::applied(scene);
    BOOST_TEST((kept.update(scene) == cases::Built { .geometries = 0, .scenes = 1, .refit = 1 }));
    BOOST_TEST(kept.apart(scene, rays, hits) == 0U);
    BOOST_TEST(hits > 200U);

    std::vector<std::int32_t> indices(900);
    for (std::size_t i = 0; i < indices.size(); ++i) {
        indices[i] = static_cast<std::int32_t>(i);
    }
    scene.set(cloud, "P", scene::Value::points(scattered(300, 10.0F, 0.8F, seed)));
    scene.set(cloud, "vertices", scene::Value::integers(std::vector<std::int32_t>(300, 3)));
    scene.set(cloud, "indices", scene::Value::integers(indices));
    cases::applied(scene);
    BOOST_TEST((kept.update(scene) == cases::Built { .geometries = 1, .scenes = 1 }));
    BOOST_TEST(kept.apart(scene, rays, hits) == 0U);
}

BOOST_AUTO_TEST_CASE(moya_cuda_a_scene_of_nothing_is_missed_test) {
    CpuDevice host(0);
    cases::aSceneOfNothingIsMissed(*opened(host));
}

};  // namespace
};  // namespace v3d::moya::tracing::cuda
