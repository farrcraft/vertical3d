/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/device/Buffer.h>
#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/device/Device.h>
#include <moya/libmoya/device/gpu/HipDevice.h>
#include <moya/libmoya/device/Work.h>
#include <moya/libmoya/device/gpu/Code.h>
#include <moya/libmoya/geometry/Geometry.h>
#include <moya/libmoya/geometry/Instance.h>
#include <moya/libmoya/geometry/Prototypes.h>
#include <moya/libmoya/kernel/geometry/Hit.h>
#include <moya/libmoya/kernel/geometry/Ray.h>
#include <moya/libmoya/kernel/Launch.h>
#include <moya/libmoya/view/Tracing.h>

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include "Hip.h"
#include "Launches.h"

namespace v3d::moya::tracing::hip {
namespace {

using device::CpuDevice;
using device::gpu::HipDevice;

/** The kernels these cases launch, loaded onto the device. **/
boost::shared_ptr<const device::gpu::Code> launches(HipDevice & gpu) {
    return gpu.load(codeObjects(V3D_MOYA_HIP_LAUNCHES)).value();
}

/**
 * How often a launch over an image of the given size runs each of its pixels, with whether every
 * pixel ran. A launch with no stop is given an empty one.
 **/
std::pair<std::vector<std::uint32_t>, bool> counted(HipDevice & gpu, std::uint32_t width, std::uint32_t height, const std::function<bool()> & stop) {
    const auto code = launches(gpu);
    const std::vector<std::uint32_t> zeros(static_cast<std::size_t>(width) * height, 0U);
    const auto buffer = device::uploaded(gpu, zeros);
    const Counts params { .counts = device::view<std::uint32_t>(*buffer), .width = width };
    const bool ran = gpu.launch(*code, "moya_count", glm::uvec2 { width, height }, params, stop);
    std::vector<std::uint32_t> out(zeros.size());
    gpu.download(*buffer, out.data(), out.size() * sizeof(std::uint32_t));
    return { out, ran };
}

/** One triangle across the origin, facing along z, in the world. **/
geometry::Prototypes triangle() {
    geometry::Prototypes prototypes;
    prototypes.points = { glm::vec3 { -1.0F, -1.0F, 0.0F }, glm::vec3 { 1.0F, -1.0F, 0.0F }, glm::vec3 { 0.0F, 1.0F, 0.0F } };
    prototypes.faces = { 0 };
    prototypes.geometries.push_back(geometry::Geometry { .first = 0, .count = 1, .points = { .first = 0, .count = 3 } });
    prototypes.instances.push_back(geometry::Instance { .id = 7, .visibility = kernel::geometry::kEveryRay });
    prototypes.world.instances.push_back(0);
    return prototypes;
}

// an image whose sides are not multiples of a block has partial blocks at its right and bottom,
// and a block is covered by whole groups of threads that run past its edges
BOOST_AUTO_TEST_CASE(moya_hip_a_launch_runs_every_pixel_once_test) {
    CpuDevice host(1);
    const auto gpu = opened(host);
    for (const auto & [width, height] : std::vector<std::pair<std::uint32_t, std::uint32_t>> { { 300, 270 }, { 1, 1 }, { 256, 256 }, { 257, 3 } }) {
        const auto [counts, ran] = counted(*gpu, width, height, {});
        BOOST_TEST_CONTEXT(width << " by " << height) {
            BOOST_TEST(ran);
            for (const std::uint32_t runs : counts) {
                BOOST_TEST(runs == 1U);
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(moya_hip_an_image_with_no_pixels_runs_nothing_test) {
    CpuDevice host(1);
    const auto gpu = opened(host);
    const auto code = launches(*gpu);
    const std::vector<std::uint32_t> zero { 0U };
    const auto buffer = device::uploaded(*gpu, zero);
    const Counts params { .counts = device::view<std::uint32_t>(*buffer), .width = 0 };
    gpu->launch(*code, "moya_count", glm::uvec2 { 0, 5 }, params);
    gpu->launch(*code, "moya_count", glm::uvec2 { 5, 0 }, params);
    std::uint32_t out = 1;
    gpu->download(*buffer, &out, sizeof(out));
    BOOST_TEST(out == 0U);
}

// a launch whose stop never answers true runs every pixel once, and says so
BOOST_AUTO_TEST_CASE(moya_hip_a_launch_that_is_not_stopped_runs_every_pixel_test) {
    CpuDevice host(1);
    const auto gpu = opened(host);
    const auto [counts, ran] = counted(*gpu, 300, 270, [] { return false; });
    BOOST_TEST(ran);
    for (const std::uint32_t runs : counts) {
        BOOST_TEST(runs == 1U);
    }
}

// a launch stopped at its start runs no block
BOOST_AUTO_TEST_CASE(moya_hip_a_launch_stopped_at_its_start_runs_no_block_test) {
    CpuDevice host(1);
    const auto gpu = opened(host);
    const auto [counts, ran] = counted(*gpu, 300, 270, [] { return true; });
    BOOST_TEST(!ran);
    for (const std::uint32_t runs : counts) {
        BOOST_TEST(runs == 0U);
    }
}

// a launch stopped at its third block runs the two before it whole, and no pixel of any other
BOOST_AUTO_TEST_CASE(moya_hip_a_launch_stops_between_blocks_test) {
    CpuDevice host(1);
    const auto gpu = opened(host);
    constexpr std::uint32_t kSide = HipDevice::kBlock;
    std::atomic<std::uint32_t> asked { 0 };
    const auto [counts, ran] = counted(*gpu, 3 * kSide, 2 * kSide, [&] { return ++asked == 3U; });
    BOOST_TEST(!ran);
    // blocks run row by row, so the first two are the left and middle of the top row
    for (std::uint32_t y = 0; y < 2 * kSide; ++y) {
        for (std::uint32_t x = 0; x < 3 * kSide; ++x) {
            const std::uint32_t expected = y < kSide && x < 2 * kSide ? 1U : 0U;
            if (counts[(static_cast<std::size_t>(y) * 3 * kSide) + x] != expected) {
                BOOST_ERROR("pixel " << x << ", " << y << " ran " << counts[(static_cast<std::size_t>(y) * 3 * kSide) + x] << " times");
                return;
            }
        }
    }
}

// a launch gives the same bytes on every run, and they are the host's
BOOST_AUTO_TEST_CASE(moya_hip_every_run_gives_one_picture_test) {
    CpuDevice host(1);
    const auto gpu = opened(host);
    const auto code = launches(*gpu);
    constexpr std::uint32_t kWidth = 531;
    constexpr std::uint32_t kHeight = 277;
    const auto hashed = [&] {
        const auto buffer = gpu->allocate(static_cast<std::size_t>(kWidth) * kHeight * sizeof(std::uint32_t));
        gpu->launch(*code, "moya_hash", glm::uvec2 { kWidth, kHeight }, Hashes { .hashes = device::view<std::uint32_t>(*buffer), .width = kWidth });
        std::vector<std::uint32_t> out(static_cast<std::size_t>(kWidth) * kHeight);
        gpu->download(*buffer, out.data(), out.size() * sizeof(std::uint32_t));
        return out;
    };
    std::vector<std::uint32_t> expected;
    for (std::uint32_t y = 0; y < kHeight; ++y) {
        for (std::uint32_t x = 0; x < kWidth; ++x) {
            expected.push_back(hashOf(kernel::Item { x, y }));
        }
    }
    const std::vector<std::uint32_t> first = hashed();
    const std::vector<std::uint32_t> second = hashed();
    BOOST_TEST(first == expected, boost::test_tools::per_element());
    BOOST_TEST(second == first, boost::test_tools::per_element());
}

BOOST_AUTO_TEST_CASE(moya_hip_a_buffer_returns_what_was_copied_in_test) {
    CpuDevice host(1);
    const auto gpu = opened(host);
    const std::vector<float> in { 1.0F, -2.5F, 3.25F };
    const auto buffer = gpu->allocate(in.size() * sizeof(float));
    BOOST_TEST(buffer->bytes() == in.size() * sizeof(float));
    gpu->upload(*buffer, in.data(), in.size() * sizeof(float));
    std::vector<float> out(in.size());
    gpu->download(*buffer, out.data(), out.size() * sizeof(float));
    BOOST_TEST(out == in, boost::test_tools::per_element());
    BOOST_TEST(device::view<float>(*buffer).size == 3U);
}

BOOST_AUTO_TEST_CASE(moya_hip_a_copy_larger_than_its_buffer_is_refused_test) {
    CpuDevice host(1);
    const auto gpu = opened(host);
    const auto buffer = gpu->allocate(4);
    const std::vector<std::uint8_t> bytes(8, 0);
    std::vector<std::uint8_t> out(8, 0);
    BOOST_CHECK_THROW(gpu->upload(*buffer, bytes.data(), bytes.size()), std::out_of_range);
    BOOST_CHECK_THROW(gpu->download(*buffer, out.data(), out.size()), std::out_of_range);
}

BOOST_AUTO_TEST_CASE(moya_hip_every_buffer_is_aligned_for_kernel_code_test) {
    CpuDevice host(1);
    const auto gpu = opened(host);
    std::vector<boost::shared_ptr<device::Buffer>> buffers;
    std::size_t misaligned = 0;
    for (std::size_t bytes = 1; bytes <= 256; ++bytes) {
        buffers.push_back(gpu->allocate(bytes));
        if (reinterpret_cast<std::uintptr_t>(buffers.back()->address()) % device::Buffer::kAlignment != 0) {
            ++misaligned;
        }
    }
    BOOST_TEST(misaligned == 0U);
}

// host work runs on the CPU the device was opened with
BOOST_AUTO_TEST_CASE(moya_hip_host_work_runs_on_the_given_cpu_test) {
    CpuDevice host(1);
    const auto gpu = opened(host);
    device::Device & any = *gpu;
    BOOST_TEST(&any.host() == &host);
    const auto work = any.work();
    BOOST_TEST(work->ready().has_value());
    // a work counts nothing until it is asked to, and then starts from no ray and no stage
    BOOST_TEST(!work->counts().has_value());
    work->count(glm::uvec2 { 4, 3 });
    const std::optional<device::Work::Counts> counts = work->counts();
    BOOST_TEST_REQUIRE(counts.has_value());
    if (counts) {
        BOOST_TEST(counts->nearest == 0U);
        BOOST_TEST(counts->any == 0U);
        BOOST_TEST(counts->kernels.empty());
    }
}

// rays traced on the GPU through the brute-force traversal meet the triangle as on the CPU
BOOST_AUTO_TEST_CASE(moya_hip_a_work_traces_by_brute_force_test) {
    CpuDevice host(1);
    const auto gpu = opened(host);
    const view::Tracing tracing(*gpu, triangle(), view::Tracer::BruteForce, 0.0F);
    kernel::geometry::Ray through;
    through.origin = glm::vec3 { 0.0F, 0.0F, 5.0F };
    through.direction = glm::vec3 { 0.0F, 0.0F, -1.0F };
    kernel::geometry::Ray past = through;
    past.origin = glm::vec3 { 4.0F, 4.0F, 5.0F };
    const std::vector<kernel::geometry::Ray> rays { through, past };
    const auto input = device::uploaded(*gpu, rays);
    const auto nearest = gpu->allocate(rays.size() * sizeof(kernel::geometry::Hit));
    const auto any = gpu->allocate(rays.size() * sizeof(std::uint32_t));
    const device::Work::RayInputs inputs { .rays = device::view<kernel::geometry::Ray>(*input),
        .nearest = device::view<kernel::geometry::Hit>(*nearest),
        .any = device::view<std::uint32_t>(*any),
        .width = 2 };
    gpu->work()->trace(glm::uvec2 { 2, 1 }, inputs, tracing.traversal());
    std::vector<kernel::geometry::Hit> hits(rays.size());
    gpu->download(*nearest, hits.data(), hits.size() * sizeof(kernel::geometry::Hit));
    std::vector<std::uint32_t> flags(rays.size());
    gpu->download(*any, flags.data(), flags.size() * sizeof(std::uint32_t));
    BOOST_TEST(hits[0].found());
    BOOST_TEST(hits[0].distance == 5.0F);
    BOOST_TEST(!hits[1].found());
    BOOST_TEST(flags[0] == 1U);
    BOOST_TEST(flags[1] == 0U);
}

};  // namespace
};  // namespace v3d::moya::tracing::hip
