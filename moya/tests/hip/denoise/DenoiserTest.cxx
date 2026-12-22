/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/device/gpu/HipDevice.h>
#include <moya/tests/hip/support/Hip.h>
#include <moya/tests/support/cases/Denoising.h>

#include <boost/test/unit_test.hpp>

namespace v3d::moya::tracing::hip {
namespace {

// the denoiser's cases, run on the GPU, where OIDN's HIP device denoises the GPU's own memory. With
// a runtime that device does not load, OIDN denoises copies on the CPU instead.

BOOST_AUTO_TEST_SUITE(moya_hip_denoiser)

BOOST_AUTO_TEST_CASE(moya_hip_denoiser_resolves_pictures_as_a_snapshot_reads_them_test) {
    device::CpuDevice host;
    cases::denoising::resolvedAsASnapshotReads(*opened(host));
}

BOOST_AUTO_TEST_CASE(moya_hip_denoiser_denoised_twice_is_the_same_test) {
    device::CpuDevice host;
    const auto device = opened(host);
    cases::denoising::denoisedTwiceIsTheSame(*device, !oidnFindsItsRuntime());
}

BOOST_AUTO_TEST_CASE(moya_hip_denoiser_near_the_cpu_test) {
    device::CpuDevice host;
    cases::denoising::nearTheCpu(*opened(host), host);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
};  // namespace v3d::moya::tracing::hip
