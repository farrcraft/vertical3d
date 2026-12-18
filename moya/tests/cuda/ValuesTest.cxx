/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/device/CpuDevice.h>
#include <moya/tests/cuda/support/Cuda.h>
#include <moya/tests/support/gpu/GpuCases.h>

#include <boost/test/unit_test.hpp>

namespace v3d::moya::tracing::cuda {
namespace {

BOOST_AUTO_TEST_CASE(moya_cuda_values_agree_with_the_cpu) {
    device::CpuDevice host(1);
    const auto gpu = opened(host);
    cases::valuesAgreeWithTheCpu(*gpu, *gpu->load({ V3D_MOYA_CUDA_VALUES }).value());
}

};  // namespace
};  // namespace v3d::moya::tracing::cuda
