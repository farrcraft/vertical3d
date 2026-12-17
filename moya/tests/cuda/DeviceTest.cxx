/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/device/gpu/Code.h>
#include <moya/libmoya/device/gpu/CudaDevice.h>
#include <moya/tests/cuda/support/Cuda.h>
#include <moya/tests/support/gpu/GpuCases.h>

#include <cstdint>
#include <stdexcept>
#include <string>

#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec2.hpp>

namespace v3d::moya::tracing::cuda {
namespace {

using device::CpuDevice;
using device::gpu::CudaDevice;

/** The programs the launch cases run, loaded onto the device. **/
boost::shared_ptr<const device::gpu::Code> launches(CudaDevice & gpu) {
    return gpu.load({ V3D_MOYA_CUDA_LAUNCHES }).value();
}

BOOST_AUTO_TEST_CASE(moya_cuda_a_launch_runs_every_pixel_once_test) {
    CpuDevice host(1);
    const auto gpu = opened(host);
    cases::aLaunchRunsEveryPixelOnce(*gpu, *launches(*gpu));
}

BOOST_AUTO_TEST_CASE(moya_cuda_an_image_with_no_pixels_runs_nothing_test) {
    CpuDevice host(1);
    const auto gpu = opened(host);
    cases::anImageWithNoPixelsRunsNothing(*gpu, *launches(*gpu));
}

BOOST_AUTO_TEST_CASE(moya_cuda_a_launch_that_is_not_stopped_runs_every_pixel_test) {
    CpuDevice host(1);
    const auto gpu = opened(host);
    cases::aLaunchThatIsNotStoppedRunsEveryPixel(*gpu, *launches(*gpu));
}

BOOST_AUTO_TEST_CASE(moya_cuda_a_launch_stopped_at_its_start_runs_no_block_test) {
    CpuDevice host(1);
    const auto gpu = opened(host);
    cases::aLaunchStoppedAtItsStartRunsNoBlock(*gpu, *launches(*gpu));
}

BOOST_AUTO_TEST_CASE(moya_cuda_a_launch_stops_between_blocks_test) {
    CpuDevice host(1);
    const auto gpu = opened(host);
    cases::aLaunchStopsBetweenBlocks(*gpu, *launches(*gpu));
}

BOOST_AUTO_TEST_CASE(moya_cuda_every_run_gives_one_picture_test) {
    CpuDevice host(1);
    const auto gpu = opened(host);
    cases::everyRunGivesOnePicture(*gpu, *launches(*gpu));
}

BOOST_AUTO_TEST_CASE(moya_cuda_a_buffer_returns_what_was_copied_in_test) {
    CpuDevice host(1);
    cases::aBufferReturnsWhatWasCopiedIn(*opened(host));
}

BOOST_AUTO_TEST_CASE(moya_cuda_a_copy_larger_than_its_buffer_is_refused_test) {
    CpuDevice host(1);
    cases::aCopyLargerThanItsBufferIsRefused(*opened(host));
}

BOOST_AUTO_TEST_CASE(moya_cuda_every_buffer_is_aligned_for_kernel_code_test) {
    CpuDevice host(1);
    cases::everyBufferIsAlignedForKernelCode(*opened(host));
}

BOOST_AUTO_TEST_CASE(moya_cuda_host_work_runs_on_the_given_cpu_test) {
    CpuDevice host(1);
    cases::hostWorkRunsOnTheGivenCpu(*opened(host), host);
}

BOOST_AUTO_TEST_CASE(moya_cuda_a_work_traces_by_brute_force_test) {
    CpuDevice host(1);
    cases::aWorkTracesByBruteForce(*opened(host));
}

// a launch of a program the module does not hold fails with the program's name
BOOST_AUTO_TEST_CASE(moya_cuda_a_launch_of_no_program_says_which_test) {
    CpuDevice host(1);
    const auto gpu = opened(host);
    const auto code = launches(*gpu);
    const std::uint32_t params = 0;
    try {
        gpu->launch(*code, "moya_nothing", glm::uvec2 { 1, 1 }, params);
        BOOST_ERROR("a launch of no program ran");
    } catch (const std::runtime_error & failure) {
        BOOST_TEST(std::string(failure.what()).find("__raygen__moya_nothing") != std::string::npos, failure.what());
    }
}

// the device is named for CUDA, its GPU and the GPU's architecture
BOOST_AUTO_TEST_CASE(moya_cuda_the_device_names_its_gpu_test) {
    CpuDevice host(1);
    const std::string name = opened(host)->name();
    BOOST_TEST(name.starts_with("CUDA on "), name);
    BOOST_TEST(name.find(", sm_") != std::string::npos, name);
}

};  // namespace
};  // namespace v3d::moya::tracing::cuda
