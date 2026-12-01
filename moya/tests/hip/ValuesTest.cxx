/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/kernel/light/Light.h>
#include <moya/libmoya/kernel/spectrum/Spectrum.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <random>
#include <vector>

#include <boost/test/unit_test.hpp>

#include <glm/geometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include "Hip.h"
#include "Values.h"

namespace v3d::moya::tracing::hip {
namespace {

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
    const Module module(codeObjects(V3D_MOYA_HIP_VALUES));
    BOOST_TEST_MESSAGE("code object " << module.path());

    const Buffer sent(inputs.size() * sizeof(Inputs));
    const Buffer received(inputs.size() * sizeof(Values));
    sent.upload(inputs.data());
    const void * from = sent.address();
    const void * to = received.address();
    auto count = static_cast<std::uint32_t>(inputs.size());
    void * arguments[] = { static_cast<void *>(&from), static_cast<void *>(&to), static_cast<void *>(&count) };
    module.launch("moya_values", count, arguments);
    std::vector<Values> gpu(inputs.size());
    received.download(gpu.data());

    std::size_t sampled = 0;
    std::size_t lit = 0;
    for (std::size_t i = 0; i < inputs.size(); ++i) {
        const Values cpu = valuesOf(inputs[i]);
        BOOST_TEST_CONTEXT("case " << i) {
            for (int k = 0; k < kernel::spectrum::kSamples; ++k) {
                BOOST_TEST(cpu.evaluated[k] == gpu[i].evaluated[k]);
                BOOST_TEST(close(cpu.drawnValue[k], gpu[i].drawnValue[k]), cpu.drawnValue[k] << " against " << gpu[i].drawnValue[k]);
            }
            BOOST_TEST(cpu.density == gpu[i].density);
            BOOST_TEST(close(cpu.drawnDensity, gpu[i].drawnDensity), cpu.drawnDensity << " against " << gpu[i].drawnDensity);
            BOOST_TEST(close(cpu.drawn, gpu[i].drawn));
            BOOST_TEST(close(cpu.lit, gpu[i].lit));
            BOOST_TEST(close(cpu.towards, gpu[i].towards));
            BOOST_TEST(close(cpu.litDensity, gpu[i].litDensity), cpu.litDensity << " against " << gpu[i].litDensity);
            BOOST_TEST(close(cpu.pointDensity, gpu[i].pointDensity), cpu.pointDensity << " against " << gpu[i].pointDensity);
            BOOST_TEST(cpu.sobol.x == gpu[i].sobol.x);
            BOOST_TEST(cpu.sobol.y == gpu[i].sobol.y);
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
