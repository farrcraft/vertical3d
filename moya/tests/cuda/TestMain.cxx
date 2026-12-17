/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

// Boost.Test linked as a DLL, as on Windows, leaves main to the suite, which probes first. Linked
// statically, as on Linux, it brings its own main, and the probe runs in the function that main
// calls before any case.
#ifdef BOOST_TEST_DYN_LINK
#define BOOST_TEST_MODULE v3dlib_moya_cuda
#define BOOST_TEST_NO_MAIN
#endif
#include <moya/tests/cuda/support/Cuda.h>

#include <cstdio>
#include <cstdlib>
#include <exception>
#include <string>

#include <boost/test/unit_test.hpp>

/**
 * A suite that needs a CUDA device, and says so rather than passing when there is none.
 *
 * Every case runs kernel code on an NVIDIA GPU. A run where every case skipped would exit zero and
 * read as a pass, so the probe runs before the framework starts. Without a device, the process
 * prints why and exits with kSkipped, which ctest reports as skipped.
 **/
namespace {

/** Whether a device is present, saying why not when it is not. A probe that fails says so too. **/
bool present() noexcept {
    try {
        const std::string reason = v3d::moya::tracing::cuda::unavailable();
        if (!reason.empty()) {
            std::fprintf(stderr, "moya's CUDA suite is skipped: %s\n", reason.c_str());
            return false;
        }
        return true;
    } catch (const std::exception & failure) {
        std::fprintf(stderr, "moya's CUDA suite is skipped: the probe failed: %s\n", failure.what());
        return false;
    } catch (...) {
        std::fprintf(stderr, "moya's CUDA suite is skipped: the probe failed\n");
        return false;
    }
}

};  // namespace

#ifdef BOOST_TEST_DYN_LINK
int main(int argc, char * argv[]) {
    if (!present()) {
        return v3d::moya::tracing::cuda::kSkipped;
    }
    return ::boost::unit_test::unit_test_main(&init_unit_test, argc, argv);
}
#else
::boost::unit_test::test_suite * init_unit_test_suite(int /*argc*/, char * /*argv*/[]) {
    if (!present()) {
        std::exit(v3d::moya::tracing::cuda::kSkipped);
    }
    ::boost::unit_test::framework::master_test_suite().p_name.value = "v3dlib_moya_cuda";
    return nullptr;
}
#endif
