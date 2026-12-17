/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/tests/hip/support/Hip.h>
#include <moya/tests/support/gpu/GpuLookups.h>

#include <boost/test/unit_test.hpp>

namespace v3d::moya::tracing::hip {
namespace {

BOOST_AUTO_TEST_CASE(moya_hip_textures_read_what_the_cpu_reads_test) {
    cases::texturesReadWhatTheCpuReads(opened, codeObjects(V3D_MOYA_HIP_LOOKUPS));
}

BOOST_AUTO_TEST_CASE(moya_hip_textures_a_small_pool_reads_what_the_cpu_reads_test) {
    cases::aSmallPoolReadsWhatTheCpuReads(opened, codeObjects(V3D_MOYA_HIP_LOOKUPS));
}

};  // namespace
};  // namespace v3d::moya::tracing::hip
