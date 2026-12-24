/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/device/Buffer.h>
#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/device/Device.h>
#include <moya/libmoya/device/Traversal.h>
#include <moya/libmoya/device/gpu/HipDevice.h>
#include <moya/libmoya/device/gpu/HipTraversal.h>
#include <moya/libmoya/geometry/Prototypes.h>
#include <moya/libmoya/kernel/geometry/Hit.h>
#include <moya/libmoya/kernel/geometry/Ray.h>
#include <moya/tests/hip/support/Hip.h>
#include <moya/tests/hip/support/programs/Filtered.h>
#include <moya/tests/support/gpu/GpuTracing.h>

#include <cstdint>
#include <vector>

#include <boost/test/unit_test.hpp>

#include <glm/vec2.hpp>

namespace v3d::moya::tracing::hip {
namespace {

namespace device = v3d::moya::device;
namespace geometry = v3d::moya::geometry;
namespace kernel = v3d::moya::kernel;
typedef v3d::moya::device::CpuDevice CpuDevice;

/** What HIP RT built for a traversal, rather than kept. **/
cases::Built builtOf(const device::Traversal & traversal) {
    const auto & held = dynamic_cast<const device::gpu::HipTraversal &>(traversal);
    return cases::Built { .geometries = held.builtGeometries(), .scenes = held.builtScenes() };
}

/**
 * Traces rays through the prototypes on the GPU, with a filter that refuses hits on odd primitives,
 * or every hit.
 **/
cases::Refused refused(const geometry::Prototypes & prototypes, const std::vector<kernel::geometry::Ray> & rays, bool all) {
    CpuDevice host(1);
    const auto gpu = opened(host);
    const device::gpu::HipTraversal traversal(*gpu, prototypes);
    const auto code = gpu->load(codeObjects(V3D_MOYA_HIP_FILTERED)).value();
    const std::vector<std::uint32_t> zeros(rays.size(), 0U);
    const auto input = device::uploaded(*gpu, rays);
    const auto nearest = gpu->allocate(rays.size() * sizeof(kernel::geometry::Hit));
    const auto any = device::uploaded(*gpu, zeros);
    const auto nearestAsked = device::uploaded(*gpu, zeros);
    const auto anyAsked = device::uploaded(*gpu, zeros);
    const Filtered params { .traversal = *traversal.hierarchy(),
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

BOOST_AUTO_TEST_CASE(moya_hip_the_hierarchy_finds_triangles_through_nested_groups_test) {
    CpuDevice host(0);
    cases::theHierarchyFindsTrianglesThroughNestedGroups(*opened(host));
}

// HIP RT reaches these through moya's own tests inside its boxes
BOOST_AUTO_TEST_CASE(moya_hip_the_hierarchy_finds_points_and_quadrics_test) {
    CpuDevice host(0);
    cases::theHierarchyFindsPointsAndQuadrics(*opened(host));
}

BOOST_AUTO_TEST_CASE(moya_hip_the_hierarchy_finds_curves_test) {
    CpuDevice host(0);
    cases::theHierarchyFindsCurves(*opened(host));
}

// HIP RT moves instances as moya does, so every ray agrees
BOOST_AUTO_TEST_CASE(moya_hip_the_hierarchy_finds_moving_geometry_and_instances_test) {
    CpuDevice host(0);
    cases::theHierarchyFindsMovingGeometryAndInstances(*opened(host), 0U);
}

BOOST_AUTO_TEST_CASE(moya_hip_the_hierarchy_keeps_depth_and_visibility_test) {
    CpuDevice host(0);
    cases::theHierarchyKeepsDepthAndVisibility(*opened(host));
}

BOOST_AUTO_TEST_CASE(moya_hip_the_hit_view_is_the_cpus_test) {
    CpuDevice host(0);
    cases::theHitViewIsTheCpus(*opened(host));
}

BOOST_AUTO_TEST_CASE(moya_hip_a_cut_out_surface_asks_the_filter_test) {
    cases::aCutOutSurfaceAsksTheFilter(refused);
}

BOOST_AUTO_TEST_CASE(moya_hip_a_cut_out_surface_refused_everywhere_is_passed_through_test) {
    cases::aCutOutSurfaceRefusedEverywhereIsPassedThrough(refused);
}

BOOST_AUTO_TEST_CASE(moya_hip_the_hierarchy_meets_figures_by_their_order_test) {
    CpuDevice host(0);
    cases::theHierarchyMeetsFiguresByTheirOrder(*opened(host));
}

BOOST_AUTO_TEST_CASE(moya_hip_a_figures_parts_ask_the_filter_test) {
    cases::aFiguresPartsAskTheFilter(refused);
}

BOOST_AUTO_TEST_CASE(moya_hip_an_edit_makes_a_mesh_a_part_test) {
    CpuDevice host(0);
    cases::anEditMakesAMeshAPart(*opened(host), builtOf);
}

BOOST_AUTO_TEST_CASE(moya_hip_an_edit_rebuilds_only_what_it_touched_test) {
    CpuDevice host(0);
    cases::anEditRebuildsOnlyWhatItTouched(*opened(host), builtOf);
}

BOOST_AUTO_TEST_CASE(moya_hip_a_scene_of_nothing_is_missed_test) {
    CpuDevice host(0);
    cases::aSceneOfNothingIsMissed(*opened(host));
}

};  // namespace
};  // namespace v3d::moya::tracing::hip
