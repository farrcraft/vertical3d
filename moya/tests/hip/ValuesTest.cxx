/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/device/Buffer.h>
#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/device/Device.h>
#include <moya/libmoya/device/gpu/HipDevice.h>
#include <moya/libmoya/device/gpu/Code.h>
#include <moya/libmoya/kernel/light/Light.h>
#include <moya/libmoya/kernel/spectrum/Spectrum.h>
#include <moya/tests/Values.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <random>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>

#include <glm/geometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include "Hip.h"

namespace v3d::moya::tracing::hip {
namespace {

namespace light = v3d::moya::kernel::light;

using values::Inputs;
using values::Values;
using values::ValuesParams;
using values::valuesOf;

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
 * The cases. Each has a normal, an outgoing direction above it and any incoming direction, so that
 * some pairs reflect and some transmit. It has a point anywhere about the light, a shaped light
 * taken in turn, and a pixel, sample and dimension of the sequence.
 **/
std::vector<Inputs> cases() {
    // NOLINTNEXTLINE(bugprone-random-generator-seed) - every run checks the same cases
    std::mt19937 random(2026);
    std::uniform_real_distribution<float> unit(0.0F, 1.0F);
    std::uniform_real_distribution<float> around(-3.0F, 5.0F);
    const light::Shape shapes[] = { light::Shape::Rect, light::Shape::Disk, light::Shape::Sphere, light::Shape::Cylinder };
    std::vector<Inputs> out(kCases);
    for (std::size_t i = 0; i < kCases; ++i) {
        Inputs & in = out[i];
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

// The BSDF library, light sampling and the ZSobol sequence, run on the GPU for fixed inputs, give
// the CPU's values. The sequence is integer arithmetic and agrees exactly.
BOOST_AUTO_TEST_CASE(moya_hip_values_agree_with_the_cpu) {
    const std::vector<Inputs> inputs = cases();
    device::CpuDevice host(1);
    const boost::shared_ptr<device::gpu::HipDevice> gpu = opened(host);
    BOOST_TEST_MESSAGE(gpu->name());
    const boost::shared_ptr<const device::gpu::Code> code = gpu->load(codeObjects(V3D_MOYA_HIP_VALUES)).value();

    const boost::shared_ptr<device::Buffer> sent = device::uploaded(*gpu, inputs);
    const boost::shared_ptr<device::Buffer> received = gpu->allocate(inputs.size() * sizeof(Values));
    const ValuesParams params { .inputs = device::view<Inputs>(*sent), .values = device::view<Values>(*received) };
    gpu->launch(*code, "moya_values", glm::uvec2 { static_cast<std::uint32_t>(inputs.size()), 1 }, params);
    std::vector<Values> computed(inputs.size());
    gpu->download(*received, computed.data(), computed.size() * sizeof(Values));

    std::size_t sampled = 0;
    std::size_t lit = 0;
    for (std::size_t i = 0; i < inputs.size(); ++i) {
        const Values cpu = valuesOf(inputs[i]);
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

};  // namespace
};  // namespace v3d::moya::tracing::hip
