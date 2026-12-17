/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/device/CpuDevice.h>
#include <moya/tests/cuda/support/Cuda.h>
#include <moya/tests/support/References.h>
#include <moya/tests/support/gpu/GpuRecords.h>

#include <boost/test/unit_test.hpp>

namespace v3d::moya::tracing::cuda {
namespace {

// an RGB build carries no wavelengths, so its pictures are not the committed ones
#ifndef MOYA_RGB

// each compositing scene renders on the GPU as the CPU's committed render. The beauty and every
// channel lie within the allowed number of the beauty's errors. Each Cryptomatte ID and manifest
// matches exactly, and each pixel's deep samples match by their count and their flattened picture
BOOST_AUTO_TEST_CASE(moya_cuda_records_every_compositing_scene_renders_as_committed_test) {
    device::CpuDevice host;
    // the scenes the GPU renders other than as committed, with the reason: none
    const references::Known known;
    references::compositingAsCommitted(*opened(host), known);
}

#endif

BOOST_AUTO_TEST_CASE(moya_cuda_records_a_picture_is_the_same_on_every_run_test) {
    device::CpuDevice host;
    cases::aRecordIsTheSameOnEveryRun(*opened(host));
}

BOOST_AUTO_TEST_CASE(moya_cuda_records_a_trail_holds_the_cpus_events_test) {
    device::CpuDevice host;
    cases::aTrailHoldsTheCpusEvents(*opened(host), host);
}

BOOST_AUTO_TEST_CASE(moya_cuda_records_an_adaptive_render_stops_the_same_pixels_on_every_run_test) {
    device::CpuDevice host;
    cases::anAdaptiveRenderStopsTheSamePixelsOnEveryRun(*opened(host), host);
}

};  // namespace
};  // namespace v3d::moya::tracing::cuda
