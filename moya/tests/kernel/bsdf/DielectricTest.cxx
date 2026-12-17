/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/kernel/bsdf/Bsdf.h>
#include <moya/libmoya/kernel/bsdf/Closure.h>
#include <moya/libmoya/kernel/bsdf/reflectance/Cauchy.h>
#include <moya/libmoya/kernel/bsdf/reflectance/Fresnel.h>
#include <moya/libmoya/kernel/bsdf/scattering/Dielectric.h>
#include <moya/libmoya/kernel/bsdf/scattering/Ggx.h>
#include <moya/libmoya/kernel/bsdf/Lobe.h>
#include <moya/libmoya/kernel/bsdf/Model.h>
#include <moya/libmoya/kernel/bsdf/Sample.h>
#include <moya/libmoya/kernel/spectrum/Spectrum.h>
#include <moya/libmoya/kernel/spectrum/Wavelengths.h>
#include <moya/libmoya/kernel/surface/Frame.h>
#include <moya/libmoya/material/Albedos.h>
#include <moya/tests/support/Scattering.h>
#include <moya/tests/support/Tracing.h>

#include <cmath>
#include <cstdint>

#include <boost/test/unit_test.hpp>

#include <glm/geometric.hpp>
#include <glm/vec3.hpp>

namespace v3d::moya::tracing {
namespace {

namespace bsdf = v3d::moya::kernel::bsdf;
namespace spectrum = v3d::moya::kernel::spectrum;

/**
 * The wavelengths and the third number that lead a dispersive sample by the wavelength at a place
 * of four spread through the visible range, or by an RGB build's channel. The number then reads
 * as choice. lambda is the leading wavelength, and place its place among the wavelengths.
 **/
struct Led {
    spectrum::SampledWavelengths wavelengths;
    float choice { 0.0F };
    float lambda { 0.0F };
    int place { 0 };
};

/** A direction of a polar cosine about z, turned about it. A negative cosine lies below. **/
glm::vec3 towards(float cosine, float turn) {
    const float across = std::sqrt(1.0F - (cosine * cosine));
    return glm::vec3 { across * std::cos(turn), across * std::sin(turn), cosine };
}

/**
 * A BSDF of one white dielectric of a roughness, an index and an anisotropy, thin-walled or not,
 * shaded about +z with the albedo tables the build integrated.
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the roughness, then the index
bsdf::Bsdf glass(float roughness, float ior, bool thin = false, float anisotropy = 0.0F) {
    bsdf::Bsdf out;
    out.frame = kernel::surface::Frame::around(glm::vec3 { 0.0F, 0.0F, 1.0F });
    out.geometric = glm::vec3 { 0.0F, 0.0F, 1.0F };
    out.albedos = v3d::moya::material::ggxAlbedos();
    bsdf::Closure closure;
    closure.model = bsdf::Model::Dielectric;
    closure.weight = spectrum::SampledSpectrum(1.0F);
    closure.alpha = bsdf::scattering::Ggx::alphas(roughness, anisotropy);
    closure.ior = ior;
    closure.thin = thin;
    out.add(closure);
    return out;
}

/**
 * A BSDF of one white dielectric of a roughness that disperses about an index by an Abbe number,
 * at a scale of one, at wavelengths.
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the roughness, the index, then the number
bsdf::Bsdf prism(float roughness, float ior, float abbe, const spectrum::SampledWavelengths & wavelengths) {
    bsdf::Bsdf out = glass(roughness, ior);
    out.closures[0].dispersion = bsdf::reflectance::Cauchy::of(ior, 1.0F, abbe);
    out.wavelengths = wavelengths;
    return out;
}

/**
 * An index at a wavelength by Cauchy's formula, A + B / λ², whose A and B an index at the d line
 * and an Abbe number fix.
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the index, the number, then the wavelength
double cauchy(double ior, double abbe, double lambda) {
    const double line = bsdf::reflectance::kLineD;
    const double blue = bsdf::reflectance::kLineF;
    const double red = bsdf::reflectance::kLineC;
    const double term = (ior - 1.0) / (abbe * ((1.0 / (blue * blue)) - (1.0 / (red * red))));
    return ior - (term / (line * line)) + (term / (lambda * lambda));
}

Led ledBy(int which, float choice) {
#ifdef MOYA_RGB
    return Led { .wavelengths = spectrum::SampledWavelengths::visible(0.0F),
        .choice = (static_cast<float>(which) + choice) / 3.0F,
        .lambda = spectrum::kRgbWavelengths[which],
        .place = which };
#else
    constexpr float kSpread[4] = { 450.0F, 520.0F, 600.0F, 680.0F };
    Led out { .choice = choice, .lambda = kSpread[which], .place = 0 };
    for (int i = 0; i < 4; ++i) {
        out.wavelengths.lambda[i] = kSpread[(which + i) % 4];
        out.wavelengths.pdf[i] = 1.0F;
    }
    return out;
#endif
}

// Fresnel's equations meet their closed forms: ((eta - 1) / (eta + 1)) squared at normal
// incidence, the perpendicular half alone at Brewster's angle, and all of it beyond the critical
// angle and at grazing. A thin slab reflects 2R / (1 + R) at normal incidence
BOOST_AUTO_TEST_CASE(moya_dielectric_fresnel_meets_its_closed_forms_test) {
    for (const float eta : { 1.33F, 1.5F, 2.4F }) {
        BOOST_TEST_CONTEXT("eta " << eta) {
            const float normal = ((eta - 1.0F) / (eta + 1.0F)) * ((eta - 1.0F) / (eta + 1.0F));
            BOOST_TEST(bsdf::reflectance::Fresnel::reflected(1.0F, eta) == normal, boost::test_tools::tolerance(1.0e-5F));
            BOOST_TEST(bsdf::reflectance::Fresnel::reflected(1.0F, 1.0F / eta) == normal, boost::test_tools::tolerance(1.0e-5F));
            const float brewster = 1.0F / std::sqrt(1.0F + (eta * eta));
            const float through = std::sqrt(1.0F - ((1.0F - (brewster * brewster)) / (eta * eta)));
            const float perpendicular = (brewster - (eta * through)) / (brewster + (eta * through));
            BOOST_TEST(bsdf::reflectance::Fresnel::reflected(brewster, eta) == 0.5F * perpendicular * perpendicular, boost::test_tools::tolerance(1.0e-4F));
            const float critical = std::sqrt(1.0F - (1.0F / (eta * eta)));
            BOOST_TEST(bsdf::reflectance::Fresnel::reflected(critical - 0.01F, 1.0F / eta) == 1.0F);
            BOOST_TEST(bsdf::reflectance::Fresnel::reflected(critical + 0.01F, 1.0F / eta) < 1.0F);
            BOOST_TEST(bsdf::reflectance::Fresnel::reflected(0.0F, eta) == 1.0F, boost::test_tools::tolerance(1.0e-5F));
            BOOST_TEST(bsdf::reflectance::Fresnel::slab(1.0F, eta) == 2.0F * normal / (1.0F + normal), boost::test_tools::tolerance(1.0e-5F));
        }
    }
    BOOST_TEST(bsdf::reflectance::Fresnel::reflected(0.7F, 1.0F) == 0.0F);
}

// a refraction keeps Snell's law: the sines of the two angles are in the ratio of the indices, on
// the far side of the normal, and none is found beyond the critical angle
BOOST_AUTO_TEST_CASE(moya_dielectric_a_refraction_keeps_snells_law_test) {
    const glm::vec3 normal { 0.0F, 0.0F, 1.0F };
    const glm::vec3 from = towards(0.6F, 0.3F);
    glm::vec3 bent { 0.0F };
    BOOST_TEST_REQUIRE(bsdf::reflectance::Fresnel::refract(from, normal, 1.5F, bent));
    BOOST_TEST(bent.z < 0.0F);
    BOOST_TEST(glm::length(bent) == 1.0F, boost::test_tools::tolerance(1.0e-5F));
    const float sineIn = std::sqrt(1.0F - (from.z * from.z));
    const float sineOut = std::sqrt(1.0F - (bent.z * bent.z));
    BOOST_TEST(sineIn == 1.5F * sineOut, boost::test_tools::tolerance(1.0e-4F));
    BOOST_TEST(bent.x * from.x < 0.0F);
    BOOST_TEST(!bsdf::reflectance::Fresnel::refract(towards(0.3F, 0.0F), normal, 1.0F / 1.5F, bent));
}

// a rough dielectric's samples follow its density over both hemispheres, entering and leaving,
// anisotropic, and as a thin slab
BOOST_AUTO_TEST_CASE(moya_dielectric_samples_follow_their_density_test) {
    std::uint32_t seed = 201;
    for (const bool thin : { false, true }) {
        for (const float roughness : { 0.3F, 0.7F }) {
            for (const float cosine : { 0.9F, 0.35F, -0.8F, -0.4F }) {
                BOOST_TEST_CONTEXT("thin " << thin << ", roughness " << roughness << ", cosine " << cosine) {
                    const Fit fit = densityFit(glass(roughness, 1.5F, thin), towards(cosine, 0.6F), 500000, seed++);
                    BOOST_TEST(fit.passes(), "chi-squared " << fit.statistic << " over " << fit.freedom);
                }
            }
        }
    }
    const Fit stretched = densityFit(glass(0.5F, 1.5F, false, 0.6F), towards(0.7F, 1.2F), 500000, seed++);
    BOOST_TEST(stretched.passes(), "chi-squared " << stretched.statistic << " over " << stretched.freedom);
}

// a dielectric's value over the square of the index on outgoing's side is the same with its two
// directions swapped, reflected or transmitted. A thin slab's is the same unweighted
BOOST_AUTO_TEST_CASE(moya_dielectric_is_reciprocal_across_the_interface_test) {
    constexpr float kIor = 1.5F;
    const bsdf::Bsdf interface = glass(0.45F, kIor);
    const bsdf::Bsdf slab = glass(0.45F, kIor, true);
    const auto squared = [](const glm::vec3 & direction) { return direction.z > 0.0F ? 1.0F : kIor * kIor; };
    std::uint32_t seed = 211;
    int crossed = 0;
    for (int i = 0; i < 1000; ++i) {
        const float sign = next(seed) < 0.5F ? -1.0F : 1.0F;
        const glm::vec3 one = towards(sign * (0.05F + (0.95F * next(seed))), 6.2831853F * next(seed));
        const glm::vec3 other = towards((next(seed) < 0.5F ? -1.0F : 1.0F) * (0.05F + (0.95F * next(seed))), 6.2831853F * next(seed));
        crossed += one.z * other.z < 0.0F ? 1 : 0;
        const float forward = interface.evaluate(one, other)[0] / squared(one);
        const float backward = interface.evaluate(other, one)[0] / squared(other);
        BOOST_TEST(forward == backward, boost::test_tools::tolerance(2.0e-3F));
        BOOST_TEST(slab.evaluate(one, other)[0] == slab.evaluate(other, one)[0], boost::test_tools::tolerance(2.0e-3F));
    }
    BOOST_TEST(crossed > 300);
    BOOST_TEST(interface.evaluate(towards(0.8F, 0.0F), towards(-0.7F, 3.0F))[0] > 0.0F);
}

// a white rough dielectric keeps all the energy that reaches it, entering and leaving, as a thin
// slab, and at an index between the table's points. Without the compensation a rough one loses
// much at a grazing angle
BOOST_AUTO_TEST_CASE(moya_dielectric_a_white_furnace_keeps_all_its_energy_test) {
    std::uint32_t seed = 221;
    for (const float ior : { 1.5F, 1.33F, 2.2F }) {
        for (const float roughness : { 0.2F, 0.5F, 1.0F }) {
            for (const float cosine : { 0.9F, 0.3F, -0.9F, -0.3F }) {
                BOOST_TEST_CONTEXT("ior " << ior << ", roughness " << roughness << ", cosine " << cosine) {
                    const float crossing = cosine > 0.0F ? ior * ior : 1.0F / (ior * ior);
                    BOOST_TEST(furnace(glass(roughness, ior), towards(cosine, 1.1F), 200000, seed++, crossing) == 1.0F, boost::test_tools::tolerance(0.02F));
                    BOOST_TEST(furnace(glass(roughness, ior, true), towards(cosine, 1.1F), 100000, seed++) == 1.0F, boost::test_tools::tolerance(0.02F));
                }
            }
        }
    }
    const kernel::bsdf::Albedos albedos = v3d::moya::material::ggxAlbedos();
    BOOST_TEST(albedos.dielectricAt(0.2F, 1.0F, 1.5F, false) < 0.9F);
    BOOST_TEST(albedos.dielectricAverageAt(1.0e-4F, 1.5F, true) == 1.0F, boost::test_tools::tolerance(1.0e-3F));
}

// a smooth dielectric is specular: at normal incidence it reflects ((eta - 1) / (eta + 1)) squared
// and transmits the rest straight on, over eta squared as radiance. From inside beyond the critical
// angle it reflects everything. A thin slab passes light through unbent
BOOST_AUTO_TEST_CASE(moya_dielectric_a_smooth_dielectric_is_specular_test) {
    const bsdf::Bsdf smooth = glass(0.0F, 1.5F);
    const glm::vec3 straight { 0.0F, 0.0F, 1.0F };
    const bsdf::Sample reflected = smooth.sample(straight, { 0.5F, 0.5F }, 0.01F);
    BOOST_TEST_REQUIRE(reflected.found());
    BOOST_TEST(reflected.specular);
    BOOST_TEST((reflected.lobe == bsdf::Lobe::Specular));
    BOOST_TEST(reflected.value[0] == 0.04F, boost::test_tools::tolerance(1.0e-4F));
    BOOST_TEST(reflected.density == 0.04F, boost::test_tools::tolerance(1.0e-4F));
    BOOST_TEST(glm::distance(reflected.incoming, straight) < 1.0e-6F);

    const bsdf::Sample through = smooth.sample(straight, { 0.5F, 0.5F }, 0.5F);
    BOOST_TEST_REQUIRE(through.found());
    BOOST_TEST(through.specular);
    BOOST_TEST((through.lobe == bsdf::Lobe::Transmission));
    BOOST_TEST(through.value[0] == 0.96F / 2.25F, boost::test_tools::tolerance(1.0e-4F));
    BOOST_TEST(through.density == 0.96F, boost::test_tools::tolerance(1.0e-4F));
    BOOST_TEST(glm::distance(through.incoming, -straight) < 1.0e-6F);
    BOOST_TEST(smooth.evaluate(straight, -straight)[0] == 0.0F);

    const bsdf::Sample trapped = smooth.sample(towards(-0.5F, 0.4F), { 0.5F, 0.5F }, 0.99F);
    BOOST_TEST_REQUIRE(trapped.found());
    BOOST_TEST(trapped.incoming.z < 0.0F);
    BOOST_TEST(trapped.value[0] == 1.0F);

    const glm::vec3 slanted = towards(0.6F, 0.4F);
    const bsdf::Sample unbent = glass(0.0F, 1.5F, true).sample(slanted, { 0.5F, 0.5F }, 0.9F);
    BOOST_TEST_REQUIRE(unbent.found());
    BOOST_TEST(glm::distance(unbent.incoming, -slanted) < 1.0e-6F);
    BOOST_TEST(unbent.value[0] == 1.0F - bsdf::reflectance::Fresnel::slab(0.6F, 1.5F), boost::test_tools::tolerance(1.0e-5F));

    const bsdf::Sample passed = glass(0.5F, 1.0F).sample(slanted, { 0.5F, 0.5F }, 0.5F);
    BOOST_TEST_REQUIRE(passed.found());
    BOOST_TEST(passed.specular);
    BOOST_TEST(glm::distance(passed.incoming, -slanted) < 1.0e-6F);
}

// a rough dielectric's sample that crosses the surface is a transmission, and one that stays on
// its side glossy
BOOST_AUTO_TEST_CASE(moya_dielectric_a_rough_sample_names_its_lobe_test) {
    const bsdf::Bsdf rough = glass(0.4F, 1.5F);
    const glm::vec3 outgoing = towards(0.8F, 0.0F);
    int transmitted = 0;
    int reflected = 0;
    std::uint32_t seed = 231;
    for (int i = 0; i < 200; ++i) {
        const bsdf::Sample drawn = rough.sample(outgoing, { next(seed), next(seed) }, next(seed));
        if (!drawn.found()) {
            continue;
        }
        BOOST_TEST(!drawn.specular);
        if (drawn.incoming.z < 0.0F) {
            BOOST_TEST((drawn.lobe == bsdf::Lobe::Transmission));
            ++transmitted;
        } else {
            BOOST_TEST((drawn.lobe == bsdf::Lobe::Glossy));
            ++reflected;
        }
    }
    BOOST_TEST(transmitted > 100);
    BOOST_TEST(reflected > 0);
}

// Cauchy's formula holds OpenPBR's dispersion. The index at the d line is the dielectric's own.
// The index at F less the index at C is the index less one over the Abbe number, which the scale
// divides. A scale or an Abbe number of zero is none. A closure turned over reads the inverse of
// its ratio at each wavelength
BOOST_AUTO_TEST_CASE(moya_dielectric_cauchys_formula_holds_openpbrs_dispersion_test) {
    for (const float ior : { 1.5F, 2.4F }) {
        for (const float scale : { 1.0F, 0.5F }) {
            BOOST_TEST_CONTEXT("ior " << ior << ", scale " << scale) {
                const bsdf::reflectance::Cauchy formula = bsdf::reflectance::Cauchy::of(ior, scale, 20.0F);
                BOOST_TEST(formula.present());
                BOOST_TEST(formula.factor(bsdf::reflectance::kLineD) == 1.0F, boost::test_tools::tolerance(1.0e-6F));
                const float spread = ior * (formula.factor(bsdf::reflectance::kLineF) - formula.factor(bsdf::reflectance::kLineC));
                BOOST_TEST(spread == (ior - 1.0F) * scale / 20.0F, boost::test_tools::tolerance(1.0e-4F));
                BOOST_TEST(ior * formula.factor(450.0F) == static_cast<float>(cauchy(ior, 20.0 / scale, 450.0)), boost::test_tools::tolerance(1.0e-5F));
            }
        }
    }
    BOOST_TEST(!bsdf::reflectance::Cauchy::of(1.5F, 0.0F, 20.0F).present());
    BOOST_TEST(!bsdf::reflectance::Cauchy::of(1.5F, 1.0F, 0.0F).present());

    bsdf::Closure inside;
    inside.model = bsdf::Model::Dielectric;
    inside.ior = 1.0F / 1.5F;
    inside.dispersion = bsdf::reflectance::Cauchy::of(1.5F, 1.0F, 20.0F);
    bsdf::scattering::Dielectric::upright(inside);
    BOOST_TEST(inside.flipped);
    BOOST_TEST(inside.dispersive());
    BOOST_TEST(inside.iorAt(450.0F) == 1.0F / ((1.0F / 1.5F) * inside.dispersion.factor(450.0F)), boost::test_tools::tolerance(1.0e-6F));
    inside.thin = true;
    BOOST_TEST(!inside.dispersive());
}

// a smooth prism refracts the wavelength that leads by Snell's law at that wavelength's own index,
// so blue bends most. Only that wavelength carries light along its direction, and the others have
// no chance of it
BOOST_AUTO_TEST_CASE(moya_dielectric_a_prism_refracts_each_wavelength_by_its_own_index_test) {
    const glm::vec3 outgoing = towards(0.6F, 0.3F);
    const float sineIn = 0.8F;
    float bluest = 0.0F;
    float reddest = 0.0F;
    for (int which = 0; which < spectrum::kSamples; ++which) {
        const Led led = ledBy(which, 0.999F);
        BOOST_TEST_CONTEXT("wavelength " << led.lambda) {
            const bsdf::Sample through = prism(0.0F, 1.5F, 20.0F, led.wavelengths).sample(outgoing, { 0.5F, 0.5F }, led.choice);
            BOOST_TEST_REQUIRE(through.found());
            BOOST_TEST(through.specular);
            BOOST_TEST(through.dispersed);
            BOOST_TEST((through.lobe == bsdf::Lobe::Transmission));
            const float sineOut = std::sqrt(1.0F - (through.incoming.z * through.incoming.z));
            BOOST_TEST(sineIn == static_cast<float>(cauchy(1.5, 20.0, led.lambda)) * sineOut, boost::test_tools::tolerance(1.0e-4F));
            for (int i = 0; i < spectrum::kSamples; ++i) {
                BOOST_TEST((through.value[i] > 0.0F) == (i == led.place), "place " << i);
                BOOST_TEST((through.densities[i] > 0.0F) == (i == led.place), "place " << i);
            }
            BOOST_TEST(through.density == through.densities[led.place] / static_cast<float>(spectrum::kSamples), boost::test_tools::tolerance(1.0e-6F));
            if (led.lambda < 500.0F) {
                bluest = sineOut;
            } else if (led.lambda > 600.0F) {
                reddest = sineOut;
            }
        }
    }
    BOOST_TEST(bluest > 0.0F);
    BOOST_TEST(bluest < reddest - 1.0e-3F);
}

// a smooth prism reflects every wavelength along one direction, each by its own Fresnel factor,
// and the density is their mean
BOOST_AUTO_TEST_CASE(moya_dielectric_a_prism_reflects_every_wavelength_by_its_own_fresnel_factor_test) {
    const Led led = ledBy(0, 0.001F);
    const bsdf::Bsdf smooth = prism(0.0F, 1.5F, 20.0F, led.wavelengths);
    const glm::vec3 outgoing = towards(0.3F, 0.3F);
    const bsdf::Sample reflected = smooth.sample(outgoing, { 0.5F, 0.5F }, led.choice);
    BOOST_TEST_REQUIRE(reflected.found());
    BOOST_TEST((reflected.lobe == bsdf::Lobe::Specular));
    BOOST_TEST(glm::distance(reflected.incoming, glm::vec3 { -outgoing.x, -outgoing.y, outgoing.z }) < 1.0e-6F);
    float mean = 0.0F;
    for (int i = 0; i < spectrum::kSamples; ++i) {
        const float own = bsdf::reflectance::Fresnel::reflected(0.3F, static_cast<float>(cauchy(1.5, 20.0, led.wavelengths.at(i))));
        BOOST_TEST(reflected.value[i] == own, boost::test_tools::tolerance(1.0e-4F));
        BOOST_TEST(reflected.densities[i] == own, boost::test_tools::tolerance(1.0e-4F));
        mean += own / static_cast<float>(spectrum::kSamples);
    }
    BOOST_TEST(reflected.value[0] != reflected.value[spectrum::kSamples - 1]);
    BOOST_TEST(reflected.density == mean, boost::test_tools::tolerance(1.0e-4F));
}

// a white dispersive dielectric keeps all the energy that reaches it, smooth and rough, entering
// and leaving, over the wavelengths a path draws. Each wavelength's sample is weighed by its own
// value over the density the wavelengths share
BOOST_AUTO_TEST_CASE(moya_dielectric_a_dispersive_white_furnace_keeps_all_its_energy_test) {
    std::uint32_t seed = 241;
    for (const float roughness : { 0.0F, 0.3F, 0.8F }) {
        for (const float cosine : { 0.8F, 0.3F, -0.8F, -0.5F }) {
            BOOST_TEST_CONTEXT("roughness " << roughness << ", cosine " << cosine) {
                bsdf::Bsdf drawn = prism(roughness, 1.5F, 10.0F, spectrum::SampledWavelengths::visible(0.0F));
                const glm::vec3 outgoing = towards(cosine, 1.1F);
                constexpr int kDrawn = 200000;
                double sum = 0.0;
                for (int i = 0; i < kDrawn; ++i) {
                    drawn.wavelengths = spectrum::SampledWavelengths::visible(next(seed));
                    const bsdf::Sample sample = drawn.sample(outgoing, { next(seed), next(seed) }, next(seed));
                    if (!sample.found()) {
                        continue;
                    }
                    const bool crossed = sample.incoming.z * outgoing.z < 0.0F;
                    for (int j = 0; j < spectrum::kSamples; ++j) {
                        const float ior = drawn.closures[0].iorAt(drawn.wavelengths.at(j));
                        const float squared = cosine > 0.0F ? ior * ior : 1.0F / (ior * ior);
                        const float crossing = crossed ? squared : 1.0F;
                        sum += static_cast<double>(sample.projected[j] * crossing / sample.density) / spectrum::kSamples;
                    }
                }
                BOOST_TEST(sum / kDrawn == 1.0, boost::test_tools::tolerance(0.02));
            }
        }
    }
}

// a rough dispersive dielectric's density is the mean of its wavelengths' densities weighed by the
// path's chances. A wavelength of no chance has ended. It has no value, and the density is the
// leading wavelength's alone, as a glass of that wavelength's index gives it
BOOST_AUTO_TEST_CASE(moya_dielectric_a_dispersive_density_weighs_the_wavelengths_by_their_chances_test) {
    const Led led = ledBy(0, 0.5F);
    bsdf::Bsdf rough = prism(0.4F, 1.5F, 20.0F, led.wavelengths);
    const glm::vec3 outgoing = towards(0.7F, 0.2F);
    std::uint32_t seed = 251;
    int crossed = 0;
    for (int i = 0; i < 200; ++i) {
        const bsdf::Sample sample = rough.sample(outgoing, { next(seed), next(seed) }, next(seed));
        if (!sample.found()) {
            continue;
        }
        crossed += sample.incoming.z < 0.0F ? 1 : 0;
        BOOST_TEST(sample.dispersed);
        BOOST_TEST(sample.density == sample.densities.average(), boost::test_tools::tolerance(1.0e-5F));
        BOOST_TEST(sample.density == rough.density(outgoing, sample.incoming), boost::test_tools::tolerance(1.0e-5F));
    }
    BOOST_TEST(crossed > 100);

    rough.chances = spectrum::SampledSpectrum(0.0F);
    rough.chances[led.place] = static_cast<float>(spectrum::kSamples);
    const bsdf::Bsdf alone = glass(0.4F, rough.closures[0].iorAt(led.wavelengths.at(led.place)));
    for (const glm::vec3 & incoming : { towards(-0.6F, 2.9F), towards(0.5F, 3.5F) }) {
        const spectrum::SampledSpectrum value = rough.evaluate(outgoing, incoming);
        for (int i = 0; i < spectrum::kSamples; ++i) {
            BOOST_TEST((value[i] > 0.0F) == (i == led.place), "place " << i);
        }
        BOOST_TEST(value[led.place] == alone.evaluate(outgoing, incoming)[led.place], boost::test_tools::tolerance(1.0e-5F));
        BOOST_TEST(rough.density(outgoing, incoming) == alone.density(outgoing, incoming), boost::test_tools::tolerance(1.0e-5F));
    }
}

};  // namespace

};  // namespace v3d::moya::tracing
