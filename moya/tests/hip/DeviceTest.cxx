/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/device/gpu/Code.h>
#include <moya/libmoya/device/gpu/HipDevice.h>
#include <moya/tests/hip/support/Hip.h>
#include <moya/tests/support/gpu/GpuCases.h>

#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>

namespace v3d::moya::tracing::hip {
namespace {

using device::CpuDevice;
using device::gpu::HipDevice;

/** The kernels the launch cases run, loaded onto the device. **/
boost::shared_ptr<const device::gpu::Code> launches(HipDevice & gpu) {
    return gpu.load(codeObjects(V3D_MOYA_HIP_LAUNCHES)).value();
}

BOOST_AUTO_TEST_CASE(moya_hip_a_launch_runs_every_pixel_once_test) {
    CpuDevice host(1);
    const auto gpu = opened(host);
    cases::aLaunchRunsEveryPixelOnce(*gpu, *launches(*gpu));
}

BOOST_AUTO_TEST_CASE(moya_hip_an_image_with_no_pixels_runs_nothing_test) {
    CpuDevice host(1);
    const auto gpu = opened(host);
    cases::anImageWithNoPixelsRunsNothing(*gpu, *launches(*gpu));
}

BOOST_AUTO_TEST_CASE(moya_hip_a_launch_that_is_not_stopped_runs_every_pixel_test) {
    CpuDevice host(1);
    const auto gpu = opened(host);
    cases::aLaunchThatIsNotStoppedRunsEveryPixel(*gpu, *launches(*gpu));
}

BOOST_AUTO_TEST_CASE(moya_hip_a_launch_stopped_at_its_start_runs_no_block_test) {
    CpuDevice host(1);
    const auto gpu = opened(host);
    cases::aLaunchStoppedAtItsStartRunsNoBlock(*gpu, *launches(*gpu));
}

BOOST_AUTO_TEST_CASE(moya_hip_a_launch_stops_between_blocks_test) {
    CpuDevice host(1);
    const auto gpu = opened(host);
    cases::aLaunchStopsBetweenBlocks(*gpu, *launches(*gpu));
}

BOOST_AUTO_TEST_CASE(moya_hip_every_run_gives_one_picture_test) {
    CpuDevice host(1);
    const auto gpu = opened(host);
    cases::everyRunGivesOnePicture(*gpu, *launches(*gpu));
}

BOOST_AUTO_TEST_CASE(moya_hip_a_buffer_returns_what_was_copied_in_test) {
    CpuDevice host(1);
    cases::aBufferReturnsWhatWasCopiedIn(*opened(host));
}

BOOST_AUTO_TEST_CASE(moya_hip_a_copy_larger_than_its_buffer_is_refused_test) {
    CpuDevice host(1);
    cases::aCopyLargerThanItsBufferIsRefused(*opened(host));
}

BOOST_AUTO_TEST_CASE(moya_hip_every_buffer_is_aligned_for_kernel_code_test) {
    CpuDevice host(1);
    cases::everyBufferIsAlignedForKernelCode(*opened(host));
}

BOOST_AUTO_TEST_CASE(moya_hip_host_work_runs_on_the_given_cpu_test) {
    CpuDevice host(1);
    cases::hostWorkRunsOnTheGivenCpu(*opened(host), host);
}

BOOST_AUTO_TEST_CASE(moya_hip_a_work_traces_by_brute_force_test) {
    CpuDevice host(1);
    cases::aWorkTracesByBruteForce(*opened(host));
}

};  // namespace
};  // namespace v3d::moya::tracing::hip
