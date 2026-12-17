/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/tests/cuda/support/Cuda.h>
#include <moya/tests/support/gpu/GpuLookups.h>

#include <boost/test/unit_test.hpp>

namespace v3d::moya::tracing::cuda {
namespace {

BOOST_AUTO_TEST_CASE(moya_cuda_textures_read_what_the_cpu_reads_test) {
    cases::texturesReadWhatTheCpuReads(opened, { V3D_MOYA_CUDA_LOOKUPS });
}

BOOST_AUTO_TEST_CASE(moya_cuda_textures_a_small_pool_reads_what_the_cpu_reads_test) {
    cases::aSmallPoolReadsWhatTheCpuReads(opened, { V3D_MOYA_CUDA_LOOKUPS });
}

};  // namespace
};  // namespace v3d::moya::tracing::cuda
