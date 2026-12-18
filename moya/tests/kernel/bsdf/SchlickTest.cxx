/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/kernel/bsdf/Bsdf.h>
#include <moya/libmoya/kernel/bsdf/Closure.h>
#include <moya/libmoya/kernel/bsdf/Model.h>
#include <moya/libmoya/kernel/bsdf/reflectance/GeneralSchlick.h>
#include <moya/libmoya/kernel/bsdf/scattering/Schlick.h>
#include <moya/libmoya/kernel/spectrum/Spectrum.h>
#include <moya/libmoya/kernel/spectrum/Wavelengths.h>
#include <moya/libmoya/kernel/surface/Frame.h>
#include <moya/libmoya/material/Albedos.h>
#include <moya/tests/support/Scattering.h>
#include <moya/tests/support/Tracing.h>

#include <cmath>
#include <cstdint>

#include <boost/test/unit_test.hpp>

#include <glm/vec2.hpp>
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

/** The wavelengths every BSDF here is shaded at. **/
spectrum::SampledWavelengths wavelengths() {
    return spectrum::SampledWavelengths::visible(0.5F);
}

/** A BSDF shaded about +z with the albedo tables the build integrated, and no closures. **/
bsdf::Bsdf shaded() {
    bsdf::Bsdf out;
    out.frame = kernel::surface::Frame::around(glm::vec3 { 0.0F, 0.0F, 1.0F });
    out.geometric = glm::vec3 { 0.0F, 0.0F, 1.0F };
    out.albedos = v3d::moya::material::ggxAlbedos();
    return out;
}

/** A BSDF of one closure, shaded about +z. **/
bsdf::Bsdf alone(const bsdf::Closure & closure) {
    bsdf::Bsdf out = shaded();
    out.wavelengths = wavelengths();
    out.add(closure);
    return out;
}

/** A Schlick reflection of a normal and a grazing reflectance, an exponent and an alpha. **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - reflectances, exponent, alpha
bsdf::Bsdf schlick(float normal, float grazing, float exponent, float alpha) {
    bsdf::Closure closure;
    closure.model = bsdf::Model::Schlick;
    closure.weight = spectrum::SampledSpectrum(1.0F);
    closure.colour = spectrum::SampledSpectrum(1.0F);
    closure.alpha = glm::vec2 { alpha };
    closure.schlick = bsdf::reflectance::GeneralSchlick { .normal = spectrum::SampledSpectrum(normal), .grazing = spectrum::SampledSpectrum(grazing),
        .exponent = exponent };
    return alone(closure);
}

// a Schlick reflection's samples follow its density, near the normal and at grazing, smooth and
// rough, of Schlick's exponent and another
BOOST_AUTO_TEST_CASE(moya_schlick_samples_follow_their_density_test) {
    std::uint32_t seed = 801;
    for (const float alpha : { 0.15F, 0.6F }) {
        for (const float exponent : { 5.0F, 2.0F }) {
            for (const float cosine : { 0.9F, 0.3F }) {
                BOOST_TEST_CONTEXT("alpha " << alpha << ", exponent " << exponent << ", cosine " << cosine) {
                    const Fit fit = densityFit(schlick(0.04F, 1.0F, exponent, alpha), towards(cosine, 0.4F), 300000, seed++);
                    BOOST_TEST(fit.passes(), "chi-squared " << fit.statistic << " over " << fit.freedom);
                }
            }
        }
    }
}

// a Schlick reflection's value is the same with its two directions swapped
BOOST_AUTO_TEST_CASE(moya_schlick_is_reciprocal_test) {
    const bsdf::Bsdf lobe = schlick(0.2F, 0.9F, 3.0F, 0.4F);
    std::uint32_t seed = 811;
    for (int i = 0; i < 500; ++i) {
        const glm::vec3 one = towards(0.05F + (0.95F * next(seed)), 6.2831853F * next(seed));
        const glm::vec3 other = towards(0.05F + (0.95F * next(seed)), 6.2831853F * next(seed));
        BOOST_TEST(lobe.evaluate(one, other)[0] == lobe.evaluate(other, one)[0], boost::test_tools::tolerance(1.0e-4F));
    }
}

/** The albedo a layer below a Schlick reflection is scaled by, at a cosine and an alpha. **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - reflectances, cosine, alpha
float albedoOf(float normal, float grazing, float cosine, float alpha) {
    const bsdf::reflectance::GeneralSchlick factor { .normal = spectrum::SampledSpectrum(normal), .grazing = spectrum::SampledSpectrum(grazing),
        .exponent = 5.0F };
    return bsdf::scattering::Schlick::albedo(v3d::moya::material::ggxAlbedos(), cosine, alpha, factor)[0];
}

// a Schlick reflection of a factor that does not vary reflects the albedo a layer below it is
// scaled by. One whose factor is one everywhere loses no light, the compensation giving back what
// single scattering loses. A factor that varies is taken at outgoing's cosine, as a conductor's
// is, so it is near what one reflects near the normal
BOOST_AUTO_TEST_CASE(moya_schlick_reflects_its_albedo_test) {
    std::uint32_t seed = 821;
    for (const float alpha : { 0.2F, 0.5F, 0.9F }) {
        for (const float cosine : { 0.9F, 0.4F }) {
            BOOST_TEST_CONTEXT("alpha " << alpha << ", cosine " << cosine) {
                const glm::vec3 outgoing = towards(cosine, 1.1F);
                BOOST_TEST(furnace(schlick(0.5F, 0.5F, 5.0F, alpha), outgoing, 300000, seed++) == albedoOf(0.5F, 0.5F, cosine, alpha),
                    boost::test_tools::tolerance(0.03F));
                BOOST_TEST(furnace(schlick(1.0F, 1.0F, 5.0F, alpha), outgoing, 300000, seed++) == 1.0F, boost::test_tools::tolerance(0.03F));
            }
        }
        BOOST_TEST(furnace(schlick(0.04F, 1.0F, 5.0F, alpha), towards(0.95F, 1.1F), 300000, seed++) == albedoOf(0.04F, 1.0F, 0.95F, alpha),
            boost::test_tools::tolerance(0.05F));
    }
}

// the generalised Schlick factor's mean over the hemisphere, weighed by the cosine, is the one it
// gives, for Schlick's exponent and others
BOOST_AUTO_TEST_CASE(moya_schlick_factor_average_is_its_cosine_weighted_mean_test) {
    for (const float exponent : { 1.0F, 2.5F, 5.0F, 8.0F }) {
        const bsdf::reflectance::GeneralSchlick factor { .normal = spectrum::SampledSpectrum(0.1F), .grazing = spectrum::SampledSpectrum(0.8F),
            .exponent = exponent };
        constexpr int kSteps = 20000;
        double sum = 0.0;
        for (int i = 0; i < kSteps; ++i) {
            const float cosine = (static_cast<float>(i) + 0.5F) / static_cast<float>(kSteps);
            sum += 2.0 * static_cast<double>(factor(cosine)[0] * cosine) / kSteps;
        }
        BOOST_TEST_CONTEXT("exponent " << exponent) {
            BOOST_TEST(factor.average()[0] == sum, boost::test_tools::tolerance(1.0e-4));
            BOOST_TEST(factor(1.0F)[0] == 0.1F, boost::test_tools::tolerance(1.0e-5F));
            BOOST_TEST(factor(0.0F)[0] == 0.8F, boost::test_tools::tolerance(1.0e-5F));
        }
    }
}

};  // namespace

};  // namespace v3d::moya::tracing
