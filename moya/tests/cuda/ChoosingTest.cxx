/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/device/CpuDevice.h>
#include <moya/tests/cuda/support/Cuda.h>
#include <moya/tests/support/gpu/GpuChoosing.h>

#include <boost/test/unit_test.hpp>

namespace v3d::moya::tracing::cuda {
namespace {

BOOST_AUTO_TEST_CASE(moya_cuda_devices_open_the_chosen_gpu_test) {
    cases::theChosenGpuOpens("cuda", "CUDA on ");
}

BOOST_AUTO_TEST_CASE(moya_cuda_devices_an_index_the_machine_lacks_renders_on_the_cpu_test) {
    cases::anIndexTheMachineLacksRendersOnTheCpu("cuda");
}

BOOST_AUTO_TEST_CASE(moya_cuda_moya_renders_on_each_device_test) {
    device::CpuDevice host;
    cases::moyaRendersOnEachDevice(*opened(host), "cuda", "CUDA on ");
}

BOOST_AUTO_TEST_CASE(moya_cuda_moya_renders_on_the_cpu_when_the_chosen_gpu_is_missing_test) {
    cases::moyaRendersOnTheCpuWhenTheChosenGpuIsMissing("cuda");
}

};  // namespace
};  // namespace v3d::moya::tracing::cuda
