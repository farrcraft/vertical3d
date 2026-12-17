/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/device/CpuDevice.h>
#include <moya/tests/hip/support/Hip.h>
#include <moya/tests/support/gpu/GpuChoosing.h>

#include <boost/test/unit_test.hpp>

namespace v3d::moya::tracing::hip {
namespace {

BOOST_AUTO_TEST_CASE(moya_hip_devices_open_the_chosen_gpu_test) {
    cases::theChosenGpuOpens("hip", "HIP on ");
}

BOOST_AUTO_TEST_CASE(moya_hip_devices_an_index_the_machine_lacks_renders_on_the_cpu_test) {
    cases::anIndexTheMachineLacksRendersOnTheCpu("hip");
}

BOOST_AUTO_TEST_CASE(moya_hip_moya_renders_on_each_device_test) {
    device::CpuDevice host;
    cases::moyaRendersOnEachDevice(*opened(host), "hip", "HIP on ");
}

BOOST_AUTO_TEST_CASE(moya_hip_moya_renders_on_the_cpu_when_the_chosen_gpu_is_missing_test) {
    cases::moyaRendersOnTheCpuWhenTheChosenGpuIsMissing("hip");
}

};  // namespace
};  // namespace v3d::moya::tracing::hip
