/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/device/gpu/CudaDevice.h>
#include <moya/tests/cuda/support/Cuda.h>
#include <moya/tests/support/cases/Denoising.h>

#include <boost/test/unit_test.hpp>

namespace v3d::moya::tracing::cuda {
namespace {

// the denoiser's cases, run on the GPU, where OIDN's CUDA device denoises the GPU's own memory

BOOST_AUTO_TEST_SUITE(moya_cuda_denoiser)

BOOST_AUTO_TEST_CASE(moya_cuda_denoiser_resolves_pictures_as_a_snapshot_reads_them_test) {
    device::CpuDevice host;
    cases::denoising::resolvedAsASnapshotReads(*opened(host));
}

BOOST_AUTO_TEST_CASE(moya_cuda_denoiser_denoised_twice_is_the_same_test) {
    device::CpuDevice host;
    cases::denoising::denoisedTwiceIsTheSame(*opened(host));
}

BOOST_AUTO_TEST_CASE(moya_cuda_denoiser_near_the_cpu_test) {
    device::CpuDevice host;
    cases::denoising::nearTheCpu(*opened(host), host);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
};  // namespace v3d::moya::tracing::cuda
