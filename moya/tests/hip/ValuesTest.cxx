/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/device/CpuDevice.h>
#include <moya/tests/hip/support/Hip.h>
#include <moya/tests/support/gpu/GpuCases.h>

#include <boost/test/unit_test.hpp>

namespace v3d::moya::tracing::hip {
namespace {

BOOST_AUTO_TEST_CASE(moya_hip_values_agree_with_the_cpu) {
    device::CpuDevice host(1);
    const auto gpu = opened(host);
    cases::valuesAgreeWithTheCpu(*gpu, *gpu->load(codeObjects(V3D_MOYA_HIP_VALUES)).value());
}

};  // namespace
};  // namespace v3d::moya::tracing::hip
