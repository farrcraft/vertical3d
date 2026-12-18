/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "GpuCases.h"

#include <moya/libmoya/device/Buffer.h>
#include <moya/libmoya/device/Device.h>
#include <moya/libmoya/device/Work.h>
#include <moya/libmoya/geometry/Geometry.h>
#include <moya/libmoya/geometry/Instance.h>
#include <moya/libmoya/geometry/Prototypes.h>
#include <moya/libmoya/kernel/Launch.h>
#include <moya/libmoya/kernel/geometry/Hit.h>
#include <moya/libmoya/kernel/geometry/Ray.h>
#include <moya/libmoya/kernel/light/Light.h>
#include <moya/libmoya/kernel/spectrum/Spectrum.h>
#include <moya/libmoya/view/Tracing.h>
#include <moya/tests/support/gpu/programs/Launches.h>
#include <moya/tests/support/gpu/programs/Values.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <random>
#include <stdexcept>
#include <utility>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/geometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::moya::tracing::cases {

namespace {

using launches::Counts;
using launches::Hashes;
using launches::hashOf;

namespace light = v3d::moya::kernel::light;

constexpr std::size_t kCases = 1024;

/**
 * How far a drawn GPU value may lie from the CPU's, relative to the larger. Both devices compile
 * kernel code without fused multiply and add, and round arithmetic and square roots correctly,
 * so a BSDF's value and density agree exactly. A draw also takes sines, arc cosines and
 * logarithms, which the device's library rounds differently from the host's by a unit or two in
 * the last place. A light seen nearly edge on, or from close by, multiplies that: its solid angle
 * is the difference of angles that nearly cancel.
 **/
constexpr float kRelative = 1.0e-3F;

/** How far apart two drawn values near zero may lie, where a relative difference means nothing. **/
constexpr float kAbsolute = 1.0e-5F;

/**
 * How often a launch over an image of the given size runs each of its pixels, with whether every
 * pixel ran. A launch with no stop is given an empty one.
 **/
std::pair<std::vector<std::uint32_t>, bool> counted(GpuDevice & gpu, const Code & code, std::uint32_t width, std::uint32_t height,
    const std::function<bool()> & stop) {
    const std::vector<std::uint32_t> zeros(static_cast<std::size_t>(width) * height, 0U);
    const auto buffer = device::uploaded(gpu, zeros);
    const Counts params { .counts = device::view<std::uint32_t>(*buffer), .width = width };
    const bool ran = gpu.launch(code, "moya_count", glm::uvec2 { width, height }, params, stop);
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

bool close(float cpu, float gpu) {
    if (std::isnan(cpu) || std::isnan(gpu)) {
        return std::isnan(cpu) && std::isnan(gpu);
    }
    const float apart = std::abs(cpu - gpu);
    return apart <= kAbsolute || apart <= kRelative * std::max(std::abs(cpu), std::abs(gpu));
}

/**
 * Whether two points or directions lie close. A coordinate near zero says nothing of how far apart
 * they are, so their distance is held to kRelative of the larger length, or of the light's size of
 * one unit where both are shorter.
 **/
bool close(const glm::vec3 & cpu, const glm::vec3 & gpu) {
    return glm::length(cpu - gpu) <= kRelative * std::max({ 1.0F, glm::length(cpu), glm::length(gpu) });
}

/** A direction drawn evenly over the sphere. **/
glm::vec3 direction(std::mt19937 & random) {
    std::uniform_real_distribution<float> unit(-1.0F, 1.0F);
    for (;;) {
        const glm::vec3 drawn { unit(random), unit(random), unit(random) };
        const float length = glm::length(drawn);
        if (length > 0.1F && length <= 1.0F) {
            return drawn / length;
        }
    }
}

/**
 * The values cases. Each has a normal, an outgoing direction above it and any incoming direction,
 * so that some pairs reflect and some transmit. It has a point anywhere about the light, a shaped
 * light taken in turn, and a pixel, sample and dimension of the sequence.
 **/
std::vector<values::Inputs> inputsOf() {
    // NOLINTNEXTLINE(bugprone-random-generator-seed) - every run checks the same cases
    std::mt19937 random(2026);
    std::uniform_real_distribution<float> unit(0.0F, 1.0F);
    std::uniform_real_distribution<float> around(-3.0F, 5.0F);
    const light::Shape shapes[] = { light::Shape::Rect, light::Shape::Disk, light::Shape::Sphere, light::Shape::Cylinder };
    std::vector<values::Inputs> out(kCases);
    for (std::size_t i = 0; i < kCases; ++i) {
        values::Inputs & in = out[i];
        in.normal = glm::normalize(glm::vec3 { 0.3F * unit(random), 0.3F * unit(random), 1.0F });
        in.outgoing = direction(random);
        if (glm::dot(in.outgoing, in.normal) < 0.0F) {
            in.outgoing = -in.outgoing;
        }
        in.incoming = direction(random);
        in.u = glm::vec2 { unit(random), unit(random) };
        in.choice = unit(random);
        in.wavelength = unit(random);
        in.from = glm::vec3 { around(random), around(random), around(random) };
        in.shape = static_cast<std::uint32_t>(shapes[i % std::size(shapes)]);
        in.pixel = glm::uvec2 { static_cast<std::uint32_t>(i * 37 % 640), static_cast<std::uint32_t>(i * 101 % 480) };
        in.sample = static_cast<std::uint32_t>(i % 64);
        in.dimension = static_cast<std::uint32_t>(i % 9);
    }
    return out;
}

};  // namespace

// an image whose sides are not multiples of a block has partial blocks at its right and bottom,
// and a block on HIP is covered by whole groups of threads that run past its edges
void aLaunchRunsEveryPixelOnce(GpuDevice & gpu, const Code & launches) {
    for (const auto & [width, height] : std::vector<std::pair<std::uint32_t, std::uint32_t>> { { 300, 270 }, { 1, 1 }, { 256, 256 }, { 257, 3 } }) {
        const auto [counts, ran] = counted(gpu, launches, width, height, {});
        BOOST_TEST_CONTEXT(width << " by " << height) {
            BOOST_TEST(ran);
            for (const std::uint32_t runs : counts) {
                BOOST_TEST(runs == 1U);
            }
        }
    }
}

void anImageWithNoPixelsRunsNothing(GpuDevice & gpu, const Code & launches) {
    const std::vector<std::uint32_t> zero { 0U };
    const auto buffer = device::uploaded(gpu, zero);
    const Counts params { .counts = device::view<std::uint32_t>(*buffer), .width = 0 };
    gpu.launch(launches, "moya_count", glm::uvec2 { 0, 5 }, params);
    gpu.launch(launches, "moya_count", glm::uvec2 { 5, 0 }, params);
    std::uint32_t out = 1;
    gpu.download(*buffer, &out, sizeof(out));
    BOOST_TEST(out == 0U);
}

void aLaunchThatIsNotStoppedRunsEveryPixel(GpuDevice & gpu, const Code & launches) {
    const auto [counts, ran] = counted(gpu, launches, 300, 270, [] { return false; });
    BOOST_TEST(ran);
    for (const std::uint32_t runs : counts) {
        BOOST_TEST(runs == 1U);
    }
}

void aLaunchStoppedAtItsStartRunsNoBlock(GpuDevice & gpu, const Code & launches) {
    const auto [counts, ran] = counted(gpu, launches, 300, 270, [] { return true; });
    BOOST_TEST(!ran);
    for (const std::uint32_t runs : counts) {
        BOOST_TEST(runs == 0U);
    }
}

void aLaunchStopsBetweenBlocks(GpuDevice & gpu, const Code & launches) {
    constexpr std::uint32_t kSide = GpuDevice::kBlock;
    std::atomic<std::uint32_t> asked { 0 };
    const auto [counts, ran] = counted(gpu, launches, 3 * kSide, 2 * kSide, [&] { return ++asked == 3U; });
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

void everyRunGivesOnePicture(GpuDevice & gpu, const Code & launches) {
    constexpr std::uint32_t kWidth = 531;
    constexpr std::uint32_t kHeight = 277;
    const auto hashed = [&] {
        const auto buffer = gpu.allocate(static_cast<std::size_t>(kWidth) * kHeight * sizeof(std::uint32_t));
        gpu.launch(launches, "moya_hash", glm::uvec2 { kWidth, kHeight }, Hashes { .hashes = device::view<std::uint32_t>(*buffer), .width = kWidth });
        std::vector<std::uint32_t> out(static_cast<std::size_t>(kWidth) * kHeight);
        gpu.download(*buffer, out.data(), out.size() * sizeof(std::uint32_t));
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

void aBufferReturnsWhatWasCopiedIn(GpuDevice & gpu) {
    const std::vector<float> in { 1.0F, -2.5F, 3.25F };
    const auto buffer = gpu.allocate(in.size() * sizeof(float));
    BOOST_TEST(buffer->bytes() == in.size() * sizeof(float));
    gpu.upload(*buffer, in.data(), in.size() * sizeof(float));
    std::vector<float> out(in.size());
    gpu.download(*buffer, out.data(), out.size() * sizeof(float));
    BOOST_TEST(out == in, boost::test_tools::per_element());
    BOOST_TEST(device::view<float>(*buffer).size == 3U);
}

void aCopyLargerThanItsBufferIsRefused(GpuDevice & gpu) {
    const auto buffer = gpu.allocate(4);
    const std::vector<std::uint8_t> bytes(8, 0);
    std::vector<std::uint8_t> out(8, 0);
    BOOST_CHECK_THROW(gpu.upload(*buffer, bytes.data(), bytes.size()), std::out_of_range);
    BOOST_CHECK_THROW(gpu.download(*buffer, out.data(), out.size()), std::out_of_range);
}

void everyBufferIsAlignedForKernelCode(GpuDevice & gpu) {
    std::vector<boost::shared_ptr<device::Buffer>> buffers;
    std::size_t misaligned = 0;
    for (std::size_t bytes = 1; bytes <= 256; ++bytes) {
        buffers.push_back(gpu.allocate(bytes));
        if (reinterpret_cast<std::uintptr_t>(buffers.back()->address()) % device::Buffer::kAlignment != 0) {
            ++misaligned;
        }
    }
    BOOST_TEST(misaligned == 0U);
}

void hostWorkRunsOnTheGivenCpu(GpuDevice & gpu, CpuDevice & host) {
    device::Device & any = gpu;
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

void aWorkTracesByBruteForce(GpuDevice & gpu) {
    const view::Tracing tracing(gpu, triangle(), view::Tracer::BruteForce, 0.0F);
    kernel::geometry::Ray through;
    through.origin = glm::vec3 { 0.0F, 0.0F, 5.0F };
    through.direction = glm::vec3 { 0.0F, 0.0F, -1.0F };
    kernel::geometry::Ray past = through;
    past.origin = glm::vec3 { 4.0F, 4.0F, 5.0F };
    const std::vector<kernel::geometry::Ray> rays { through, past };
    const auto input = device::uploaded(gpu, rays);
    const auto nearest = gpu.allocate(rays.size() * sizeof(kernel::geometry::Hit));
    const auto any = gpu.allocate(rays.size() * sizeof(std::uint32_t));
    const device::Work::RayInputs inputs { .rays = device::view<kernel::geometry::Ray>(*input),
        .nearest = device::view<kernel::geometry::Hit>(*nearest),
        .any = device::view<std::uint32_t>(*any),
        .width = 2 };
    gpu.work()->trace(glm::uvec2 { 2, 1 }, inputs, tracing.traversal());
    std::vector<kernel::geometry::Hit> hits(rays.size());
    gpu.download(*nearest, hits.data(), hits.size() * sizeof(kernel::geometry::Hit));
    std::vector<std::uint32_t> flags(rays.size());
    gpu.download(*any, flags.data(), flags.size() * sizeof(std::uint32_t));
    BOOST_TEST(hits[0].found());
    BOOST_TEST(hits[0].distance == 5.0F);
    BOOST_TEST(!hits[1].found());
    BOOST_TEST(flags[0] == 1U);
    BOOST_TEST(flags[1] == 0U);
}

void valuesAgreeWithTheCpu(GpuDevice & gpu, const Code & values) {
    const std::vector<values::Inputs> inputs = inputsOf();
    BOOST_TEST_MESSAGE(gpu.name());
    const boost::shared_ptr<device::Buffer> sent = device::uploaded(gpu, inputs);
    const boost::shared_ptr<device::Buffer> received = gpu.allocate(inputs.size() * sizeof(values::Values));
    const values::ValuesParams params { .inputs = device::view<values::Inputs>(*sent), .values = device::view<values::Values>(*received) };
    gpu.launch(values, "moya_values", glm::uvec2 { static_cast<std::uint32_t>(inputs.size()), 1 }, params);
    std::vector<values::Values> computed(inputs.size());
    gpu.download(*received, computed.data(), computed.size() * sizeof(values::Values));

    std::size_t sampled = 0;
    std::size_t lit = 0;
    for (std::size_t i = 0; i < inputs.size(); ++i) {
        const values::Values cpu = values::valuesOf(inputs[i]);
        BOOST_TEST_CONTEXT("case " << i) {
            for (int k = 0; k < kernel::spectrum::kSamples; ++k) {
                BOOST_TEST(cpu.evaluated[k] == computed[i].evaluated[k]);
                BOOST_TEST(close(cpu.drawnValue[k], computed[i].drawnValue[k]), cpu.drawnValue[k] << " against " << computed[i].drawnValue[k]);
            }
            BOOST_TEST(cpu.density == computed[i].density);
            BOOST_TEST(close(cpu.drawnDensity, computed[i].drawnDensity), cpu.drawnDensity << " against " << computed[i].drawnDensity);
            BOOST_TEST(close(cpu.drawn, computed[i].drawn));
            BOOST_TEST(close(cpu.lit, computed[i].lit));
            BOOST_TEST(close(cpu.towards, computed[i].towards));
            BOOST_TEST(close(cpu.litDensity, computed[i].litDensity), cpu.litDensity << " against " << computed[i].litDensity);
            BOOST_TEST(close(cpu.pointDensity, computed[i].pointDensity), cpu.pointDensity << " against " << computed[i].pointDensity);
            BOOST_TEST(cpu.sobol.x == computed[i].sobol.x);
            BOOST_TEST(cpu.sobol.y == computed[i].sobol.y);
        }
        sampled += cpu.drawnDensity > 0.0F ? 1 : 0;
        lit += cpu.litDensity > 0.0F ? 1 : 0;
    }

    // Most cases draw a direction and a point, so the comparison covers more than zeros.
    BOOST_TEST(sampled > kCases / 2);
    BOOST_TEST(lit > kCases / 2);
}

};  // namespace v3d::moya::tracing::cases
