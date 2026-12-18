/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/type/Failure.h>
#include <moya/libmoya/device/Buffer.h>
#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/device/Device.h>
#include <moya/libmoya/device/cuda/CallablesInput.h>
#include <moya/libmoya/device/gpu/Code.h>
#include <moya/libmoya/device/gpu/CudaDevice.h>
#include <moya/libmoya/kernel/Launch.h>
#include <moya/tests/cuda/support/Cuda.h>
#include <moya/tests/support/gpu/programs/Launches.h>

#include <cstdint>
#include <expected>
#include <fstream>
#include <ios>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec2.hpp>

namespace v3d::moya::tracing::cuda {
namespace {

using device::CpuDevice;
using device::cuda::CallablesInput;
using device::gpu::CudaDevice;

/** The pixels each case's launch runs, in one row. **/
constexpr std::uint32_t kWidth = 64;

/** The text of a file of PTX. **/
std::string textOf(const char * path) {
    std::ifstream stream(path, std::ios::binary);
    return { std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>() };
}

/**
 * The cases' callables: moya_twice, then moya_more, whose module calls a function of the second
 * module, then moya_seven, which keeps that module.
 **/
CallablesInput given() {
    CallablesInput out;
    out.modules = { textOf(V3D_MOYA_CUDA_CALLABLES), textOf(V3D_MOYA_CUDA_ONE) };
    out.callables = { { .module = 0, .function = "__direct_callable__moya_twice" }, { .module = 0, .function = "__direct_callable__moya_more" },
        { .module = 1, .function = "__direct_callable__moya_seven" } };
    return out;
}

/** The programs the cases launch, loaded onto the device. **/
boost::shared_ptr<const device::gpu::Code> launches(CudaDevice & gpu) {
    return gpu.load({ V3D_MOYA_CUDA_LAUNCHES }).value();
}

/** What the callable of a place answers for each pixel's index, through the programs given. **/
std::vector<std::uint32_t> answers(CudaDevice & gpu, const device::gpu::Code & code, std::uint32_t callable) {
    const std::vector<std::uint32_t> none(kWidth, 0U);
    const auto buffer = device::uploaded(gpu, none);
    const launches::Calls params { .answers = device::view<std::uint32_t>(*buffer), .width = kWidth, .callable = callable };
    gpu.launch(code, "moya_call", glm::uvec2 { kWidth, 1 }, params);
    std::vector<std::uint32_t> out(kWidth);
    gpu.download(*buffer, out.data(), out.size() * sizeof(std::uint32_t));
    return out;
}

/** Whether each index's answer is what a function gives it. **/
template <typename F>
bool answered(const std::vector<std::uint32_t> & answers, F && expected) {
    for (std::uint32_t i = 0; i < answers.size(); ++i) {
        if (answers[i] != expected(i)) {
            return false;
        }
    }
    return true;
}

// a pipeline runs each callable by its place, and one calls a function another module defines
BOOST_AUTO_TEST_CASE(moya_cuda_a_pipeline_runs_the_callables_it_is_given_test) {
    CpuDevice host(1);
    const auto gpu = opened(host);
    const std::expected<void, v3d::type::Failure> made = gpu->callables(given());
    BOOST_TEST_REQUIRE(made.has_value());
    const auto code = launches(*gpu);
    BOOST_TEST(answered(answers(*gpu, *code, 0), [](std::uint32_t index) { return index * 2U; }));
    BOOST_TEST(answered(answers(*gpu, *code, 1), [](std::uint32_t index) { return index + 1U; }));
    BOOST_TEST(answered(answers(*gpu, *code, 2), [](std::uint32_t /* index */) { return 7U; }));
}

// a pipeline made before the callables change is linked again with them
BOOST_AUTO_TEST_CASE(moya_cuda_a_pipeline_is_linked_again_when_the_callables_change_test) {
    CpuDevice host(1);
    const auto gpu = opened(host);
    BOOST_TEST_REQUIRE(gpu->callables(given()).has_value());
    const auto code = launches(*gpu);
    BOOST_TEST(answered(answers(*gpu, *code, 0), [](std::uint32_t index) { return index * 2U; }));
    CallablesInput swapped = given();
    std::swap(swapped.callables[0], swapped.callables[1]);
    BOOST_TEST_REQUIRE(gpu->callables(swapped).has_value());
    BOOST_TEST(answered(answers(*gpu, *code, 0), [](std::uint32_t index) { return index + 1U; }));
}

// a module OptiX does not compile is refused, and the callables held stay
BOOST_AUTO_TEST_CASE(moya_cuda_callables_that_do_not_compile_leave_those_held_test) {
    CpuDevice host(1);
    const auto gpu = opened(host);
    BOOST_TEST_REQUIRE(gpu->callables(given()).has_value());
    CallablesInput broken = given();
    broken.modules[1] = "not PTX";
    const std::expected<void, v3d::type::Failure> made = gpu->callables(broken);
    BOOST_TEST_REQUIRE(!made.has_value());
    BOOST_TEST(made.error().reason.find("module 1") != std::string::npos, made.error().reason);
    BOOST_TEST(answered(answers(*gpu, *launches(*gpu), 1), [](std::uint32_t index) { return index + 1U; }));
}

// a callable no module defines is refused by its name, as is one of a module not given
BOOST_AUTO_TEST_CASE(moya_cuda_a_callable_no_module_defines_is_named_test) {
    CpuDevice host(1);
    const auto gpu = opened(host);
    CallablesInput missing = given();
    missing.callables[1].function = "__direct_callable__moya_none";
    const std::expected<void, v3d::type::Failure> made = gpu->callables(missing);
    BOOST_TEST_REQUIRE(!made.has_value());
    BOOST_TEST(made.error().reason.find("__direct_callable__moya_none") != std::string::npos, made.error().reason);
    CallablesInput outside = given();
    outside.callables[2].module = 2;
    BOOST_TEST(!gpu->callables(outside).has_value());
}

// a pipeline whose callables are taken away runs a program that calls none
BOOST_AUTO_TEST_CASE(moya_cuda_callables_taken_away_leave_programs_running_test) {
    CpuDevice host(1);
    const auto gpu = opened(host);
    BOOST_TEST_REQUIRE(gpu->callables(given()).has_value());
    BOOST_TEST_REQUIRE(gpu->callables({}).has_value());
    const auto code = launches(*gpu);
    const std::vector<std::uint32_t> zero(4, 0U);
    const auto buffer = device::uploaded(*gpu, zero);
    const launches::Hashes params { .hashes = device::view<std::uint32_t>(*buffer), .width = 4 };
    gpu->launch(*code, "moya_hash", glm::uvec2 { 4, 1 }, params);
    std::vector<std::uint32_t> hashes(4);
    gpu->download(*buffer, hashes.data(), hashes.size() * sizeof(std::uint32_t));
    BOOST_TEST(hashes[3] == launches::hashOf(kernel::Item { .x = 3, .y = 0 }));
}

};  // namespace
};  // namespace v3d::moya::tracing::cuda
