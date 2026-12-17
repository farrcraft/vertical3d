/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/tests/support/gpu/GpuBench.h>

#include <boost/test/unit_test.hpp>

namespace v3d::moya::tracing::cuda {
namespace {

BOOST_AUTO_TEST_CASE(moya_cuda_bench_a_short_pass_traces_every_scene_on_the_gpu_test) {
    cases::aShortPassTracesEveryScene("CUDA");
}

BOOST_AUTO_TEST_CASE(moya_cuda_bench_a_short_pass_counts_the_gpu_s_rays_and_stages_test) {
    cases::aShortPassCountsRaysAndStages("CUDA");
}

BOOST_AUTO_TEST_CASE(moya_cuda_bench_a_short_pass_times_outputs_and_edits_on_the_gpu_test) {
    cases::aShortPassTimesOutputsAndEdits("CUDA");
}

BOOST_AUTO_TEST_CASE(moya_cuda_bench_a_short_pass_times_sorting_on_the_gpu_test) {
    cases::aShortPassTimesSorting("CUDA");
}

BOOST_AUTO_TEST_CASE(moya_cuda_bench_a_short_pass_times_guiding_and_walks_on_the_gpu_test) {
    cases::aShortPassTimesGuidingAndWalks("CUDA");
}

};  // namespace
};  // namespace v3d::moya::tracing::cuda
