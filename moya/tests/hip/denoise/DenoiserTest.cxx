/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/device/gpu/HipDevice.h>
#include <moya/tests/hip/support/Hip.h>
#include <moya/tests/support/cases/Denoising.h>

#include <string>

#include <boost/test/unit_test.hpp>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

namespace v3d::moya::tracing::hip {
namespace {

// the denoiser's cases, run on the GPU, where OIDN's HIP device denoises the GPU's own memory. On
// HIP 6, which that device does not load, OIDN denoises copies on the CPU instead.

BOOST_AUTO_TEST_SUITE(moya_hip_denoiser)

BOOST_AUTO_TEST_CASE(moya_hip_denoiser_resolves_pictures_as_a_snapshot_reads_them_test) {
    device::CpuDevice host;
    cases::denoising::resolvedAsASnapshotReads(*opened(host));
}

BOOST_AUTO_TEST_CASE(moya_hip_denoiser_denoised_twice_is_the_same_test) {
    device::CpuDevice host;
    const auto device = opened(host);
    cases::denoising::denoisedTwiceIsTheSame(*device, device->name().find("amdhip64_6.dll") != std::string::npos);
}

#ifdef _WIN32
// OIDN's HIP device loads HIP 7 by name, so on HIP 6 it is never asked for, and the process holds
// one runtime. Whether HIP 7 is loaded is the platform's answer, not the device's
BOOST_AUTO_TEST_CASE(moya_hip_denoiser_loads_no_second_runtime_test) {
    device::CpuDevice host;
    const auto device = opened(host);
    const bool sixth = device->name().find("amdhip64_6.dll") != std::string::npos;
    BOOST_TEST(device->denoising().refused.empty() == !sixth, device->denoising().refused);
    const bool before = GetModuleHandleW(L"amdhip64_7.dll") != nullptr;
    cases::denoising::denoisedTwiceIsTheSame(*device, sixth);
    BOOST_TEST((GetModuleHandleW(L"amdhip64_7.dll") != nullptr) == before);
}
#endif

BOOST_AUTO_TEST_CASE(moya_hip_denoiser_near_the_cpu_test) {
    device::CpuDevice host;
    cases::denoising::nearTheCpu(*opened(host), host);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
};  // namespace v3d::moya::tracing::hip
