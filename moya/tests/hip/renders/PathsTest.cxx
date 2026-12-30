/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/device/CpuDevice.h>
#include <moya/tests/hip/support/Hip.h>
#include <moya/tests/support/cases/ConstantColours.h>
#include <moya/tests/support/cases/FaceMaterials.h>
#include <moya/tests/support/References.h>
#include <moya/tests/support/gpu/GpuPaths.h>

#include <boost/test/unit_test.hpp>

namespace v3d::moya::tracing::hip {
namespace {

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

BOOST_AUTO_TEST_CASE(moya_hip_paths_a_mesh_of_many_materials_renders_as_a_mesh_for_each_test) {
    device::CpuDevice host;
    const auto gpu = opened(host);
    cases::faces::renderAsMeshesOfTheirOwn(*gpu);
    cases::faces::renderAlike(*gpu, host);
}

BOOST_AUTO_TEST_CASE(moya_hip_paths_a_constant_surface_emits_its_geometrys_colour_test) {
    device::CpuDevice host;
    const auto gpu = opened(host);
    cases::constant::renderAsMaterialsOfTheirOwn(*gpu);
    cases::constant::renderAlike(*gpu, host);
}

BOOST_AUTO_TEST_CASE(moya_hip_paths_a_picture_is_the_same_on_every_run_test) {
    device::CpuDevice host;
    cases::aPictureIsTheSameOnEveryRun(*opened(host));
}

BOOST_AUTO_TEST_CASE(moya_hip_paths_sorting_by_material_leaves_the_picture_test) {
    device::CpuDevice host;
    cases::sortingByMaterialLeavesThePicture(*opened(host));
}

BOOST_AUTO_TEST_CASE(moya_hip_paths_a_small_pool_renders_as_one_that_holds_every_page_test) {
    device::CpuDevice host;
    cases::aSmallPoolRendersAsOneThatHoldsEveryPage(*opened(host));
}

BOOST_AUTO_TEST_CASE(moya_hip_paths_a_sample_whose_pages_do_not_fit_is_refused_test) {
    device::CpuDevice host;
    cases::aSampleWhosePagesDoNotFitIsRefused(*opened(host));
}

#ifndef MOYA_RGB

BOOST_AUTO_TEST_CASE(moya_hip_paths_a_guided_render_agrees_with_the_cpus_test) {
    device::CpuDevice host;
    cases::aGuidedRenderAgreesWithTheCpus(*opened(host));
}

BOOST_AUTO_TEST_CASE(moya_hip_paths_a_guided_render_trains_the_cpus_field_test) {
    device::CpuDevice host;
    cases::aGuidedRenderTrainsTheCpusField(*opened(host));
}

BOOST_AUTO_TEST_CASE(moya_hip_paths_a_walked_render_agrees_with_the_cpus_test) {
    device::CpuDevice host;
    cases::aWalkedRenderAgreesWithTheCpus(*opened(host));
}

#endif

};  // namespace
};  // namespace v3d::moya::tracing::hip
