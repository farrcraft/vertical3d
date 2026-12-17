/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/kernel/bsdf/Bsdf.h>
#include <moya/libmoya/kernel/bsdf/Closure.h>
#include <moya/libmoya/kernel/bsdf/Lobe.h>
#include <moya/libmoya/kernel/bsdf/Model.h>
#include <moya/libmoya/kernel/bsdf/Sample.h>
#include <moya/libmoya/kernel/bsdf/scattering/Burley.h>
#include <moya/libmoya/kernel/spectrum/Spectrum.h>
#include <moya/libmoya/kernel/surface/Frame.h>
#include <moya/libmoya/material/Albedos.h>
#include <moya/tests/support/Scattering.h>
#include <moya/tests/support/Tracing.h>

#include <cmath>
#include <cstdint>

#include <boost/test/unit_test.hpp>

#include <glm/vec3.hpp>

namespace v3d::moya::tracing {
namespace {

namespace bsdf = v3d::moya::kernel::bsdf;
namespace spectrum = v3d::moya::kernel::spectrum;

/** A direction of a polar cosine about z, turned about it. **/
glm::vec3 towards(float cosine, float turn) {
    const float across = std::sqrt(1.0F - (cosine * cosine));
    return glm::vec3 { across * std::cos(turn), across * std::sin(turn), cosine };
}

/** A BSDF of one Burley lobe of a roughness and a flat colour, shaded about +z. **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the roughness, then the colour
bsdf::Bsdf burley(float roughness, float colour = 1.0F) {
    bsdf::Bsdf out;
    out.frame = kernel::surface::Frame::around(glm::vec3 { 0.0F, 0.0F, 1.0F });
    out.geometric = glm::vec3 { 0.0F, 0.0F, 1.0F };
    out.albedos = v3d::moya::material::ggxAlbedos();
    bsdf::Closure closure;
    closure.model = bsdf::Model::Burley;
    closure.weight = spectrum::SampledSpectrum(1.0F);
    closure.colour = spectrum::SampledSpectrum(colour);
    closure.roughness = roughness;
    out.add(closure);
    return out;
}

/** The integral of a BSDF's value times the cosine over the hemisphere, for outgoing. **/
double reflected(const bsdf::Bsdf & scattering, const glm::vec3 & outgoing) {
    constexpr int kSide = 400;
    constexpr double kPi = 3.14159265358979;
    double out = 0.0;
    for (int row = 0; row < kSide; ++row) {
        const double polar = 0.5 * kPi * (row + 0.5) / kSide;
        for (int column = 0; column < kSide; ++column) {
            const double turn = 2.0 * kPi * (column + 0.5) / kSide;
            const glm::vec3 incoming { static_cast<float>(std::sin(polar) * std::cos(turn)), static_cast<float>(std::sin(polar) * std::sin(turn)),
                static_cast<float>(std::cos(polar)) };
            out += static_cast<double>(scattering.evaluate(outgoing, incoming)[0]) * std::cos(polar) * std::sin(polar) * (0.5 * kPi / kSide) * (2.0 * kPi / kSide);
        }
    }
    return out;
}

// a Burley lobe's samples follow its density, smooth and rough, near the normal and at grazing,
// and from below the surface
BOOST_AUTO_TEST_CASE(moya_burley_samples_follow_their_density_test) {
    std::uint32_t seed = 701;
    for (const float roughness : { 0.0F, 0.5F, 1.0F }) {
        for (const float cosine : { 0.9F, 0.2F, -0.6F }) {
            BOOST_TEST_CONTEXT("roughness " << roughness << ", cosine " << cosine) {
                const Fit fit = densityFit(burley(roughness), towards(cosine, 0.3F), 300000, seed++);
                BOOST_TEST(fit.passes(), "chi-squared " << fit.statistic << " over " << fit.freedom);
            }
        }
    }
}

// a Burley lobe's value is the same with its two directions swapped
BOOST_AUTO_TEST_CASE(moya_burley_is_reciprocal_test) {
    const bsdf::Bsdf lobe = burley(0.7F, 0.6F);
    std::uint32_t seed = 711;
    for (int i = 0; i < 500; ++i) {
        const glm::vec3 one = towards(0.05F + (0.95F * next(seed)), 6.2831853F * next(seed));
        const glm::vec3 other = towards(0.05F + (0.95F * next(seed)), 6.2831853F * next(seed));
        BOOST_TEST(lobe.evaluate(one, other)[0] == lobe.evaluate(other, one)[0], boost::test_tools::tolerance(1.0e-5F));
    }
}

// a white Burley lobe reflects its albedo: its value times the cosine integrates to MaterialX's
// fit, and its samples' mean weight is the same. A smooth lobe loses light at grazing and a rough
// one gains it there, so neither is Lambert's
BOOST_AUTO_TEST_CASE(moya_burley_reflects_its_albedo_test) {
    std::uint32_t seed = 721;
    for (const float roughness : { 0.0F, 0.5F, 1.0F }) {
        for (const float cosine : { 0.95F, 0.6F, 0.2F }) {
            BOOST_TEST_CONTEXT("roughness " << roughness << ", cosine " << cosine) {
                const bsdf::Bsdf lobe = burley(roughness);
                const glm::vec3 outgoing = towards(cosine, 0.8F);
                const double integral = reflected(lobe, outgoing);
                BOOST_TEST(bsdf::scattering::Burley::albedo(cosine, roughness) == integral, boost::test_tools::tolerance(0.02));
                BOOST_TEST(furnace(lobe, outgoing, 200000, seed++) == integral, boost::test_tools::tolerance(0.01));
            }
        }
    }
    BOOST_TEST(bsdf::scattering::Burley::albedo(0.2F, 0.0F) < 0.9F);
    BOOST_TEST(bsdf::scattering::Burley::albedo(0.2F, 1.0F) > 1.0F);
    BOOST_TEST(bsdf::scattering::Burley::albedo(1.0F, 0.0F) == 1.0F - (1.0F / 42.0F), boost::test_tools::tolerance(1.0e-4F));
}

// a coloured lobe reflects its colour times a white one's value, on either side of the surface,
// and nothing across it. Its bounces are diffuse
BOOST_AUTO_TEST_CASE(moya_burley_is_tinted_and_reflects_on_either_side_test) {
    const glm::vec3 outgoing = towards(0.7F, 0.2F);
    const glm::vec3 incoming = towards(0.4F, 2.0F);
    const float white = burley(0.6F).evaluate(outgoing, incoming)[0];
    BOOST_TEST(white > 0.0F);
    BOOST_TEST(burley(0.6F, 0.25F).evaluate(outgoing, incoming)[0] == 0.25F * white, boost::test_tools::tolerance(1.0e-5F));
    const glm::vec3 below { outgoing.x, outgoing.y, -outgoing.z };
    const glm::vec3 under { incoming.x, incoming.y, -incoming.z };
    bsdf::Bsdf flipped = burley(0.6F);
    flipped.geometric = glm::vec3 { 0.0F, 0.0F, -1.0F };
    BOOST_TEST(flipped.evaluate(below, under)[0] == white, boost::test_tools::tolerance(1.0e-5F));
    BOOST_TEST(burley(0.6F).evaluate(outgoing, under)[0] == 0.0F);
    const bsdf::Sample sample = burley(0.6F).sample(outgoing, { 0.3F, 0.7F }, 0.5F);
    BOOST_TEST_REQUIRE(sample.found());
    BOOST_TEST((sample.lobe == bsdf::Lobe::Diffuse));
    BOOST_TEST(sample.diffuse);
}

};  // namespace

};  // namespace v3d::moya::tracing
