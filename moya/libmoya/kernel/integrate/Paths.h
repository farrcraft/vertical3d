/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/bsdf/AtSurface.h>
#include <moya/libmoya/kernel/bsdf/Bsdf.h>
#include <moya/libmoya/kernel/bsdf/Lobe.h>
#include <moya/libmoya/kernel/bsdf/Sample.h>
#include <moya/libmoya/kernel/film/FilterSample.h>
#include <moya/libmoya/kernel/geometry/Hit.h>
#include <moya/libmoya/kernel/geometry/Ray.h>
#include <moya/libmoya/kernel/geometry/Traversal.h>
#include <moya/libmoya/kernel/integrate/Covered.h>
#include <moya/libmoya/kernel/integrate/Dimensions.h>
#include <moya/libmoya/kernel/integrate/Event.h>
#include <moya/libmoya/kernel/integrate/figure/Past.h>
#include <moya/libmoya/kernel/integrate/Inputs.h>
#include <moya/libmoya/kernel/integrate/LightSamples.h>
#include <moya/libmoya/kernel/integrate/manifold/Caustics.h>
#include <moya/libmoya/kernel/integrate/manifold/Chained.h>
#include <moya/libmoya/kernel/integrate/media/Media.h>
#include <moya/libmoya/kernel/integrate/media/Tracking.h>
#include <moya/libmoya/kernel/integrate/opacity/Keeping.h>
#include <moya/libmoya/kernel/integrate/opacity/Opacity.h>
#include <moya/libmoya/kernel/integrate/PathState.h>
#include <moya/libmoya/kernel/integrate/Settings.h>
#include <moya/libmoya/kernel/integrate/Stage.h>
#include <moya/libmoya/kernel/Launch.h>
#include <moya/libmoya/kernel/light/Dome.h>
#include <moya/libmoya/kernel/light/Emission.h>
#include <moya/libmoya/kernel/light/Light.h>
#include <moya/libmoya/kernel/light/Lights.h>
#include <moya/libmoya/kernel/Qualifiers.h>
#include <moya/libmoya/kernel/spectrum/Colorimetry.h>
#include <moya/libmoya/kernel/spectrum/Spectrum.h>
#include <moya/libmoya/kernel/spectrum/Wavelengths.h>
#include <moya/libmoya/kernel/surface/Footprint.h>
#include <moya/libmoya/kernel/surface/Material.h>
#include <moya/libmoya/kernel/surface/ShadingPoint.h>
#include <moya/libmoya/kernel/surface/Surfaces.h>
#include <moya/libmoya/kernel/texture/Texels.h>

#include <cmath>
#include <cstdint>
#include <limits>

#include <glm/geometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::moya::kernel::integrate {

/** What a path does at a blended surface: whether it goes straight on, and by what chance. **/
struct Blending {
    /** Whether the surface reflects anything a path at its depth can gather. **/
    bool reflects { true };

    bool goesOn { false };
    float chance { 0.0F };

    /** How far past the surface a path that goes on starts, as a share of the distance to it. **/
    float past { figure::kPast };
};

/**
 * The generate stage: a camera sample's state. Its place in the pixel is drawn from the pixel
 * filter, with the filter's weight, and its point on the lens, its time and its wavelengths are
 * drawn after it. It carries a throughput of one and chances of one, and has gathered no light,
 * and its cone is the camera's for its ray. It starts inside the closed surfaces around() finds,
 * when any material encloses a medium, and with no chain of casters. Its first event is the
 * camera.
 **/
template <geometry::Traversal T, texture::Texels X, typename S>
MOYA_KERNEL void generate(const Paths<T, X> & paths, const glm::uvec2 & pixel, std::uint32_t sample, S & state) {
    const film::FilterSample placed = paths.filter.sample(paths.sampler.get2D(pixel, sample, kFilter));
    // a pixel is the film's own, and the camera sees it at its place in the image
    const glm::uvec2 imaged = pixel + paths.sampler.origin;
    const glm::vec2 raster = glm::vec2 { static_cast<float>(imaged.x), static_cast<float>(imaged.y) } + 0.5F + placed.offset;
    MOYA_PATH(state, pixel) = pixel;
    MOYA_PATH(state, sample) = sample;
    MOYA_PATH(state, ray) = paths.camera.ray(raster, paths.sampler.get2D(pixel, sample, kLens), paths.sampler.get1D(pixel, sample, kTime));
    MOYA_PATH(state, cone) = paths.camera.cone(MOYA_PATH(state, ray));
    MOYA_PATH(state, wavelengths) = spectrum::SampledWavelengths::visible(paths.sampler.get1D(pixel, sample, kWavelengths));
    MOYA_PATH(state, weight) = placed.weight;
    MOYA_PATH(state, throughput) = spectrum::SampledSpectrum(1.0F);
    MOYA_PATH(state, chances) = spectrum::SampledSpectrum(1.0F);
    MOYA_PATH(state, lightChances) = spectrum::SampledSpectrum(1.0F);
    MOYA_PATH(state, radiance) = spectrum::SampledSpectrum(0.0F);
    MOYA_PATH(state, expression) = 0U;
    MOYA_PATH(state, chained) = manifold::Chained {};
    MOYA_PATH(state, media) = paths.surfaces.media != 0U ? around(paths, MOYA_PATH(state, ray)) : media::Media {};
    advance(paths, state, Event {});
}

/**
 * The scatter stage at a shading point: a direction drawn from the BSDF, the throughput carried
 * along it, and the ray that leaves. False when the path ends there: at a depth limit, for a
 * sample the BSDF refused, or by Russian roulette.
 *
 * The throughput is multiplied by the sample's projected value over its density. A specular
 * sample's holds no cosine, and the path marks the sample specular. A dispersed sample's density
 * is the mean of its wavelengths' densities weighed by the path's chances. The chances are then
 * rescaled by those densities over it, so a wavelength that could not have drawn the direction
 * ends. A bounce within its depth limit records its event, whether or not Russian roulette ends
 * the path after it.
 *
 * While the field trains, the path keeps the point for it to train on, unless the sample is
 * specular or enters a subsurface's medium. It keeps the light it has gathered, and its
 * throughput times the density before Russian roulette.
 *
 * The cone that leaves starts as wide as the footprint it arrived with, and spreads as the
 * surface's curvature and the sampled lobe's roughness spread it.
 *
 * From the settings' roulette depth on, a path survives with the chance of its largest throughput,
 * held to one, and a survivor's throughput is divided by that chance.
 *
 * walks says whether the sample was drawn from a closure that enters the medium a subsurface
 * gives, and closure is the place of the closure it was drawn from.
 **/
template <geometry::Traversal T, texture::Texels X, typename S>
MOYA_KERNEL bool scatter(const Paths<T, X> & paths, const surface::ShadingPoint & point, const bsdf::Bsdf & scattering, const glm::vec3 & outgoing,
    S & state, bool & walks, std::uint32_t & closure) {  // NOLINT(bugprone-easily-swappable-parameters) - whether it walks, then the closure
    const std::uint32_t bounce = MOYA_PATH(state, bounces);
    if (depthOf(state) >= paths.settings.maxDepth) {
        return false;
    }
    const glm::uvec2 pixel = MOYA_PATH(state, pixel);
    const std::uint32_t sample = MOYA_PATH(state, sample);
    const std::uint64_t mark = texture::started(paths.textures);
    const bsdf::Sample drawn = scattering.sample(outgoing, paths.sampler.get2D(pixel, sample, bounceDimension(bounce, kScatter)),
        paths.sampler.get1D(pixel, sample, bounceDimension(bounce, kScatterChoice)));
    if (scattering.haired()) {
        texture::finished(paths.textures, texture::Work::Hair, mark);
    }
    if (!drawn.found()) {
        return false;
    }
    if (!counted(paths.settings, drawn.lobe, state)) {
        return false;
    }
    walks = scattering.closures[drawn.closure].walks;
    closure = drawn.closure;
    advance(paths, state, scatteredBy(drawn));
    if (paths.guide.trains() && !drawn.specular && !walks) {
        verticesOf(state).keep(paths.guide, point.position, drawn.incoming, MOYA_PATH(state, radiance), MOYA_PATH(state, throughput) * drawn.projected);
    }
    MOYA_PATH(state, throughput) *= drawn.projected / drawn.density;
    if (drawn.dispersed) {
        MOYA_PATH(state, chances) = MOYA_PATH(state, chances) * drawn.densities / drawn.density;
    }
    MOYA_PATH(state, density) = drawn.density;
    MOYA_PATH(state, lightChances) = MOYA_PATH(state, chances);
    MOYA_PATH(state, specular) = drawn.specular ? 1U : 0U;
    MOYA_PATH(state, from) = point.position;
    MOYA_PATH(state, normal) = point.shading;
    const bool crossed = drawn.lobe == bsdf::Lobe::Transmission;
    if (drawn.diffuse || (walks && crossed)) {
        MOYA_PATH(state, seen) = Seen::Diffused;
    }
    MOYA_PATH(state, cone) =
        surface::bounced(MOYA_PATH(state, cone), point.footprint.width(), crossed ? 0.0F : paths.surfaces.curvature(point), drawn.roughness, crossed);
    MOYA_PATH(state, bounces) = bounce + 1U;
    if (depthOf(state) >= paths.settings.rouletteDepth) {
        const float survival = std::fmin(1.0F, MOYA_PATH(state, throughput).maximum());
        if (!(paths.sampler.get1D(pixel, sample, bounceDimension(bounce, kRoulette)) < survival)) {
            return false;
        }
        MOYA_PATH(state, throughput) /= survival;
    }
    MOYA_PATH(state, ray) = leavingRay(point, drawn.incoming, MOYA_PATH(state, ray).time, geometry::kIndirectRay);
    if (paths.surfaces.figures != 0U) {
        MOYA_PATH(state, within) = 0.0F;
    }
    return true;
}

/**
 * The share of a light that a ray met carries back, at a point of the light's shape, a point of a
 * mesh light's triangle, or a point along the ray to a distant light. A camera ray's carries all
 * of it, since nothing else samples the light for it, but none of a mesh light's unless camera
 * rays see it. A bounce's carries none of a light that does not light the set of linked lights of
 * the shading point it left, or that only a light sample finds. A specular bounce's carries all
 * of it, whatever the strategy, since no light sample could have drawn its direction. Otherwise
 * it carries the power heuristic's weight of the BSDF's sample against the light's: all of it
 * when the BSDF alone finds lights, and none when light samples alone do.
 **/
template <typename S>
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the light, the triangle, then the time
MOYA_KERNEL float metShare(const light::Lights & lights, const surface::Surfaces & surfaces, const Settings & settings, std::uint32_t place,
    std::uint32_t primitive, float time, const glm::vec3 & met, const S & state) {  // NOLINT(bugprone-easily-swappable-parameters)
    if (MOYA_PATH(state, bounces) == 0U) {
        const light::Light & light = lights.lights[place];
        // a light with a shape is hidden from the camera by its instance, and a mesh light and a
        // dome by their own flag
        const bool flagged = light.shape == light::Shape::Mesh || light.shape == light::Shape::Dome;
        return !flagged || light.camera ? 1.0F : 0.0F;
    }
    const std::uint32_t set = MOYA_PATH(state, linked);
    if (!lights.links.lights(set, place) || light::sampledAlone(lights.lights[place])) {
        return 0.0F;
    }
    if (MOYA_PATH(state, specular) != 0U || settings.strategy == Strategy::Bsdf) {
        return 1.0F;
    }
    if (settings.strategy == Strategy::Light) {
        return 0.0F;
    }
    const glm::vec3 & from = MOYA_PATH(state, from);
    const float density = pickChance(lights, surfaces, settings, set, place, primitive, from, MOYA_PATH(state, normal), time) *
        lightDensity(lights, surfaces, place, primitive, from, met, time);
    return powerHeuristic(MOYA_PATH(state, density), density);
}

/**
 * What a ray that leaves the scene meets, each light gathered by its share: every dome light, and
 * each distant light with an angle whose cone holds the ray. A camera ray sees the dome lights
 * and no distant light. Each light it gathers records its event.
 **/
template <geometry::Traversal T, texture::Texels X, typename S>
MOYA_KERNEL spectrum::SampledSpectrum leaving(const Paths<T, X> & paths, const geometry::Ray & ray, const S & state) {
    const spectrum::SampledWavelengths & wavelengths = MOYA_PATH(state, wavelengths);
    spectrum::SampledSpectrum out(0.0F);
    const float time = paths.surfaces.held(ray.time);
    const glm::vec3 towards = glm::normalize(ray.direction);
    for (std::uint32_t i = 0; i < paths.lights.domes.size; ++i) {
        const std::uint32_t place = paths.lights.domes[i];
        const glm::vec3 met = MOYA_PATH(state, from) + towards;
        const float share = manifold::walkedShare(paths, state, place, geometry::kNoPrimitive, time, met, towards,
            metShare(paths.lights, paths.surfaces, paths.settings, place, geometry::kNoPrimitive, time, met, state));
        if (share > 0.0F) {
            const spectrum::SampledSpectrum piece = light::domeRadiance(paths.lights, place, paths.lights.placement(place, time), towards, paths.table, wavelengths) * share;
            out += piece;
            gathered(paths, state, litBy(paths.lights.lights[place]), MOYA_PATH(state, throughput) * piece);
        }
    }
    if (MOYA_PATH(state, bounces) == 0U) {
        return out;
    }
    for (std::uint32_t i = 0; i < paths.lights.distant.size; ++i) {
        const std::uint32_t place = paths.lights.distant[i];
        const spectrum::SampledSpectrum emitted =
            light::fromAfar(paths.lights.lights[place], paths.lights.placement(place, time), towards, paths.table, wavelengths);
        if (emitted.black()) {
            continue;
        }
        const glm::vec3 met = MOYA_PATH(state, from) + towards;
        const float share = manifold::walkedShare(paths, state, place, geometry::kNoPrimitive, time, met, towards,
            metShare(paths.lights, paths.surfaces, paths.settings, place, geometry::kNoPrimitive, time, met, state));
        if (share > 0.0F) {
            const spectrum::SampledSpectrum piece = emitted * share;
            out += piece;
            gathered(paths, state, litBy(paths.lights.lights[place]), MOYA_PATH(state, throughput) * piece);
        }
    }
    return out;
}

/**
 * Whether a path passes by the surface a hit met, as no bounce, as passesBy() says. It goes on
 * from just past the hit, or from the same place where the hit is on a part of a figure.
 **/
template <texture::Texels X, typename S>
MOYA_KERNEL bool passedBy(const surface::Surfaces & surfaces, const X & textures, S & state, const geometry::Hit & hit, const surface::ShadingPoint & point) {
    if (!passesBy(surfaces, textures, MOYA_PATH(state, media), hit, point)) {
        return false;
    }
    MOYA_PATH(state, passes) += MOYA_PATH(state, within) > 0.0F ? 0U : 1U;
    figure::goOn(surfaces, hit, MOYA_PATH(state, ray), MOYA_PATH(state, within));
    return true;
}

/**
 * Enters or leaves the medium a surface encloses, when the ray a path leaves a shading point by
 * crosses the surface. A path that enters by a closure that walks walks the subsurface's medium.
 * A surface whose material shades its medium encloses the one the BSDF at the point gives.
 **/
template <typename S>
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the point, then its BSDF
MOYA_KERNEL void crossing(const surface::Surfaces & surfaces, S & state, const geometry::Hit & hit, const surface::ShadingPoint & point, const bsdf::Bsdf & scattering,
    bool walks) {
    if (point.material == surface::kNoMaterial || !surfaces.materials[point.material].encloses()) {
        return;
    }
    const bool above = glm::dot(MOYA_PATH(state, ray).direction, point.geometric) > 0.0F;
    if (above != point.front) {
        MOYA_PATH(state, media).cross(media::enclosureOf(surfaces, hit, point.material, walks, &scattering.enclosed), point.front);
    }
}

/**
 * Covers a camera ray's sample by what its media held back when it leaves the scene meeting
 * nothing: one less the mean of its throughput over its wavelengths. Tracking weighs the
 * throughput by what each wavelength passed, so its expected alpha is one less the mean
 * transmittance along the ray. A later ray leaves it.
 **/
template <typename S>
MOYA_KERNEL void leavesCovering(S & state) {
    if (MOYA_PATH(state, bounces) == 0U) {
        MOYA_PATH(state, coverage) = 1.0F - MOYA_PATH(state, throughput).average();
    }
}

/** Marks a camera ray's sample as covered once it meets anything. Later rays leave it. **/
template <typename S>
MOYA_KERNEL void covers(S & state) {
    if (MOYA_PATH(state, bounces) == 0U) {
        MOYA_PATH(state, coverage) = 1.0F;
    }
}

/**
 * What a path gathers from the light whose shape its ray met, which ends it: its share of the
 * radiance the light sends back along the ray, times its throughput. The ray's first hit and what
 * it covers are those of a light, which no surface's channels read.
 **/
template <geometry::Traversal T, texture::Texels X, typename S>
MOYA_KERNEL void meetLight(const Paths<T, X> & paths, S & state, const geometry::Hit & hit, std::uint32_t met) {
    const geometry::Ray & ray = MOYA_PATH(state, ray);
    firstHit(paths, state, hit, ray, surface::ShadingPoint {});
    cover(paths, state, geometry::Hit {}, surface::kNoMaterial, hit.distance);
    const float time = paths.surfaces.held(hit.time);
    const glm::vec3 at = ray.at(hit.distance);
    const float share = manifold::walkedShare(paths, state, met, geometry::kNoPrimitive, time, at, glm::normalize(ray.direction),
        metShare(paths.lights, paths.surfaces, paths.settings, met, geometry::kNoPrimitive, time, at, state));
    if (share > 0.0F) {
        const spectrum::SampledSpectrum lit =
            MOYA_PATH(state, throughput) * paths.lights.emitted(met, time, ray, hit, paths.table, MOYA_PATH(state, wavelengths)) * share;
        MOYA_PATH(state, radiance) += lit;
        gathered(paths, state, litBy(paths.lights.lights[met]), lit);
    }
}

/**
 * What a path gathers at a shading point from each mesh light that makes its geometry emit: its
 * share of what the light emits there, times its throughput. That is a mesh light's and its own
 * material's both. A light seen from behind its triangles emits only when it is two-sided. A shaded
 * light emits the BSDF's emission at the point. A path takes all of a lightless light while it sees
 * such surfaces, as sees() says, since no light sample finds it, and none of it after that.
 **/
template <geometry::Traversal T, texture::Texels X, typename S>
MOYA_KERNEL void glowAt(const Paths<T, X> & paths, S & state, const geometry::Hit & hit, const surface::ShadingPoint & point, const bsdf::Bsdf & scattering) {
    for (std::uint32_t glowing = paths.lights.emitting(hit); glowing != geometry::kNoPrimitive; glowing = paths.lights.emitting(hit, glowing)) {
        const light::Light & shining = paths.lights.lights[glowing];
        // a material's light emits only where the point takes the material
        if (shining.material != surface::kNoMaterial && shining.material != point.material) {
            continue;
        }
        const bool faces = point.front || shining.twoSided;
        float share = 0.0F;
        if (faces && shining.lightless) {
            share = sees(state) ? 1.0F : 0.0F;
        } else if (faces) {
            const float time = paths.surfaces.held(hit.time);
            share = manifold::walkedShare(paths, state, glowing, hit.primitive, time, point.position, glm::normalize(MOYA_PATH(state, ray).direction),
                metShare(paths.lights, paths.surfaces, paths.settings, glowing, hit.primitive, time, point.position, state));
        }
        if (share > 0.0F) {
            const spectrum::SampledSpectrum emitted = shining.shaded ? scattering.emission : light::glow(shining, paths.table, MOYA_PATH(state, wavelengths));
            const spectrum::SampledSpectrum lit = MOYA_PATH(state, throughput) * emitted * share;
            MOYA_PATH(state, radiance) += lit;
            gathered(paths, state, litBy(shining), lit);
        }
    }
}

/**
 * Cuts a holdout's share of a point from the pixel: the mean of the BSDF's holdout, held to
 * [0, 1]. A camera ray's sample loses it from its coverage, weighed by the mean of the throughput
 * that reached the point, and its record of what it covers holds the share. The holdout's weight is
 * the share of the point's closures it takes, so the colour has lost it already, and the path goes
 * on by the rest. False when the share is the whole point, where the path ends and gathers nothing
 * more.
 **/
template <geometry::Traversal T, texture::Texels X, typename S>
MOYA_KERNEL bool holdOut(const Paths<T, X> & paths, S & state, const bsdf::Bsdf & scattering) {
    const float share = std::fmin(std::fmax(scattering.holdout.average(), 0.0F), 1.0F);
    if (!(share > 0.0F)) {
        return true;
    }
    if (MOYA_PATH(state, bounces) == 0U) {
        MOYA_PATH(state, coverage) -= share * MOYA_PATH(state, throughput).average();
        if (paths.covered.size != 0U && MOYA_PATH(state, seen) != Seen::Recorded) {
            // a sample that went on past a blended surface is recorded by a chance, not a weight
            paths.covered[coveredAt(paths, state)].held = MOYA_PATH(state, seen) == Seen::Past ? share : 1.0F - MOYA_PATH(state, coverage);
        }
    }
    return share < 1.0F;
}

/**
 * The BSDF at the shading point a path's ray met, for light leaving along outgoing. The point takes
 * the footprint the path's cone makes there. A path that walks the subsurface of the surface it met
 * meets it from inside, as a Lambertian lobe that leaves through the surface. The BSDF weighs the
 * wavelengths of a dispersive closure by the path's chances. In a guided render, it holds the
 * field where the point's leaf has learned light.
 **/
template <geometry::Traversal T, texture::Texels X, typename S>
MOYA_KERNEL bsdf::Bsdf scatteringAt(const Paths<T, X> & paths, const S & state, const geometry::Hit & hit, surface::ShadingPoint & point, const glm::vec3 & outgoing) {
    const geometry::Ray & ray = MOYA_PATH(state, ray);
    // a hit's distance is in the ray's lengths, and the cone's in world units
    const float length = glm::length(ray.direction);
    point.footprint = surface::footprintOf(MOYA_PATH(state, cone).widthAt(hit.distance * length), ray.direction / length, point.shading);
    const std::uint32_t key = media::keyOf(hit);
    const float outside = MOYA_PATH(state, media).outside(key);
    const bool walking = MOYA_PATH(state, media).walks(key);
    bsdf::Bsdf scattering =
        bsdf::atSurface(paths.surfaces, paths.textures, point, paths.table, paths.albedos, MOYA_PATH(state, wavelengths), outgoing, outside, walking);
    scattering.chances = MOYA_PATH(state, chances);
    if (paths.guide.guiding()) {
        const std::uint32_t leaf = paths.guide.leafAt(point.position);
        if (paths.guide.guides(leaf)) {
            scattering.field = &paths.guide;
            scattering.leaf = leaf;
        }
    }
    return scattering;
}

/**
 * Scatters a path from a shading point, by the scatter stage. False when the path ends there. A
 * path that crosses the surface as it scatters enters or leaves the medium it encloses, and one
 * that leaves through a lobe that is not singular gives a denoiser nothing past it.
 **/
template <geometry::Traversal T, texture::Texels X, typename S>
MOYA_KERNEL bool leavesBy(const Paths<T, X> & paths, S & state, const geometry::Hit & hit, const surface::ShadingPoint & point, const bsdf::Bsdf & scattering,
    const glm::vec3 & outgoing) {
    // the medium beyond the surface, before the path crosses into it
    const float outside = MOYA_PATH(state, media).outside(media::keyOf(hit));
    bool walks = false;
    std::uint32_t closure = 0;
    if (!scatter(paths, point, scattering, outgoing, state, walks, closure)) {
        return false;
    }
    manifold::chainOn(paths.settings, paths.surfaces, state, hit, point, scattering, closure, outgoing, outside);
    crossing(paths.surfaces, state, hit, point, scattering, walks);
    if (MOYA_PATH(state, specular) == 0U) {
        MOYA_PATH(state, featured) = 1U;
    }
    return true;
}

/**
 * Decides whether a path goes straight on past a blended surface its ray met or scatters there.
 *
 * - **It goes on with a chance of the mean share that passes**, over that share and the albedo of
 *   what reflects. A surface that reflects nothing passes every path, and one past the depth limit
 *   does too. A share of nothing ends the path.
 * - **The surface is the camera sample's first hit with a chance of one less the mean share**, and
 *   whenever the path scatters or ends there. A sample that has its first hit goes on without
 *   taking another.
 **/
template <geometry::Traversal T, texture::Texels X, typename S>
MOYA_KERNEL Blending blending(const Paths<T, X> & paths, S & state, const geometry::Hit & hit, const surface::ShadingPoint & point, const bsdf::Bsdf & scattering) {
    const float passed = scattering.passes.average();
    const float albedo = scattering.albedo();
    Blending out;
    out.reflects = depthOf(state) < paths.settings.maxDepth && albedo > 0.0F;
    out.chance = passed > 0.0F ? passed / (passed + (out.reflects ? albedo : 0.0F)) : 0.0F;
    const bool triangle = opacity::onTriangle(paths.surfaces, hit);
    out.past = triangle ? figure::kJustPast : figure::kPast;
    const float drawn = opacity::hashed(
        paths.sampler.get1D(MOYA_PATH(state, pixel), MOYA_PATH(state, sample), bounceDimension(MOYA_PATH(state, bounces), kOpacity)), hit, !triangle, paths.surfaces,
        opacity::Choice::Passed);
    out.goesOn = drawn < out.chance;
    if (!out.goesOn || drawn >= passed) {
        firstHit(paths, state, hit, MOYA_PATH(state, ray), point);
        cover(paths, state, hit, point.material, hit.distance);
        if (MOYA_PATH(state, seen) != Seen::Diffused) {
            MOYA_PATH(state, seen) = Seen::Recorded;
        }
    } else if (MOYA_PATH(state, seen) == Seen::Nothing) {
        MOYA_PATH(state, seen) = Seen::Past;
    }
    return out;
}

/**
 * What a path does at the shading point its ray met. It takes the share a holdout cuts, the light
 * of the mesh lights it meets, a light sample and the scatter stage. False when the path ends
 * there. Where the BSDF is guided, its light sample and its scatter are guided too.
 *
 * At a blended surface the path may go straight on instead of scattering, as blending() decides. A
 * light sample is taken either way. Blends is false in a scene that holds no blended surface.
 *
 * - **A path that goes on makes no bounce.** Its throughput takes the share of each wavelength that
 *   passes, over the chance of going on. It keeps its depth, its cone, its events, its set of
 *   linked lights and the density its last sample was drawn by. A light it meets is weighed as if
 *   the surface were not there.
 * - **A path that scatters** covers its sample, its throughput over the chance of scattering.
 **/
template <bool Blends, geometry::Traversal T, texture::Texels X, typename S>
MOYA_KERNEL bool bounce(const Paths<T, X> & paths, S & state, const geometry::Hit & hit, surface::ShadingPoint & point, bool meetsBlended) {
    const bool blended = Blends && meetsBlended;
    const glm::vec3 outgoing = -glm::normalize(MOYA_PATH(state, ray).direction);
    const bsdf::Bsdf scattering = scatteringAt(paths, state, hit, point, outgoing);
    if (!blended && !holdOut(paths, state, scattering)) {
        return false;
    }
    const Blending blend = blended ? blending(paths, state, hit, point, scattering) : Blending {};
    glowAt(paths, state, hit, point, scattering);
    const std::uint32_t linked = MOYA_PATH(state, linked);
    if (blend.reflects) {
        MOYA_PATH(state, linked) = paths.lights.links.setOf(hit);
        direct(paths, hit, point, scattering, outgoing, state);
        manifold::caustic(paths, hit, point, scattering, outgoing, state);
    }
    if (blend.goesOn) {
        MOYA_PATH(state, linked) = linked;
        MOYA_PATH(state, throughput) *= scattering.passes / blend.chance;
        figure::goOn(paths.surfaces, hit, MOYA_PATH(state, ray), MOYA_PATH(state, within), blend.past);
        return true;
    }
    if (blended) {
        covers(state);
        MOYA_PATH(state, throughput) /= 1.0F - blend.chance;
    }
    if (!blend.reflects) {
        return false;
    }
    features(paths, state, scattering, point, hit.distance * glm::length(MOYA_PATH(state, ray).direction));
    return leavesBy(paths, state, hit, point, scattering, outgoing);
}

/** Whether a scene holds anything a path is tracked through: a medium or a volume. **/
template <geometry::Traversal T, texture::Texels X>
MOYA_KERNEL bool tracks(const Paths<T, X> & paths) {
    return paths.surfaces.media != 0U || paths.volumes.any();
}

/** The stage after a path's ray reaches its hit: the surface stage, or leave when it met none. **/
template <typename S>
MOYA_KERNEL Stage reached(const S & state) {
    return MOYA_PATH(state, hit).found() ? Stage::Surface : Stage::Leave;
}

/**
 * The intersect stage: the path's ray traced to its nearest hit. A ray passes through a surface
 * that is cut out with a chance of one minus its opacity, drawn from the bounce's own draw. In a
 * scene a path is tracked through, the path goes to the medium stage next. A path within a figure
 * meets the parts beneath the one it passed last, and leaves the figure when it meets none.
 **/
template <geometry::Traversal T, texture::Texels X, typename S>
MOYA_KERNEL Stage intersect(const Paths<T, X> & paths, S & state) {
    geometry::Ray & ray = MOYA_PATH(state, ray);
    const bool within = paths.surfaces.figures != 0U && MOYA_PATH(state, within) > 0.0F;
    const geometry::Hit passed = within ? MOYA_PATH(state, hit) : geometry::Hit {};
    const opacity::Keeping<X> filter { .surfaces = paths.surfaces,
        .textures = paths.textures,
        .ray = ray,
        .sampler = paths.sampler,
        .pixel = MOYA_PATH(state, pixel),
        .sample = MOYA_PATH(state, sample),
        .dimension = bounceDimension(MOYA_PATH(state, bounces), kOpacity),
        .passed = within ? &passed : nullptr };
    MOYA_PATH(state, hit) = paths.traversal.nearest(ray, filter);
    if (within) {
        figure::leave(paths.surfaces, passed, MOYA_PATH(state, hit), ray, MOYA_PATH(state, within));
    }
    return tracks(paths) ? Stage::Medium : reached(state);
}

/**
 * The medium stage: track() tracks the path through the medium it is in, along its ray up to the
 * hit, or to the ray's end when it met nothing. A path that scatters in the medium traces its new
 * ray next, and one the medium absorbs ends. A camera ray's collision in a medium is its first
 * hit, as tracking records it. Nothing lies between two parts of a figure, so a path that passes
 * from one to the next is not tracked.
 **/
template <geometry::Traversal T, texture::Texels X, typename S>
MOYA_KERNEL Stage shadeMedium(const Paths<T, X> & paths, S & state) {
    const geometry::Hit & hit = MOYA_PATH(state, hit);
    if (paths.surfaces.figures != 0U && MOYA_PATH(state, within) > 0.0F) {
        return reached(state);
    }
    const std::uint64_t mark = texture::started(paths.textures);
    const media::Tracked tracked = media::track(paths, state, hit.found() ? hit.distance : MOYA_PATH(state, ray).end, MOYA_PATH(state, collisions));
    texture::finished(paths.textures, texture::Work::Tracking, mark);
    switch (tracked) {
        case media::Tracked::Ended:
            return Stage::Ended;
        case media::Tracked::Scattered:
            return Stage::Intersect;
        case media::Tracked::Reached:
            break;
    }
    return reached(state);
}

/**
 * The leave stage: a ray that met nothing gathers the dome and distant lights it meets, times the
 * path's throughput, and the path ends. A camera ray covers its sample by what the media it
 * passed held back.
 **/
template <geometry::Traversal T, texture::Texels X, typename S>
MOYA_KERNEL Stage leaveScene(const Paths<T, X> & paths, S & state) {
    const geometry::Ray & ray = MOYA_PATH(state, ray);
    const geometry::Hit & hit = MOYA_PATH(state, hit);
    leavesCovering(state);
    firstHit(paths, state, hit, ray, surface::ShadingPoint {});
    cover(paths, state, hit, surface::kNoMaterial, std::numeric_limits<float>::infinity());
    MOYA_PATH(state, radiance) += MOYA_PATH(state, throughput) * leaving(paths, ray, state);
    return Stage::Ended;
}

/**
 * The surface stage, at the hit a ray met. A path that meets a light's shape gathers its share of
 * what the light emits towards it, and ends there. A path passes by the surfaces passedBy() names,
 * at most kMostPassed of them in all, and enters or leaves their media, tracing on from just past
 * the hit. Otherwise the path bounces at the shading point or goes straight on past it, as bounce()
 * says, and traces the ray it leaves by next. A camera ray that meets anything but a surface it
 * passes by, or goes on past, covers its sample.
 *
 * Blends says whether the scene holds a blended surface, as Surfaces::blends does. It is known as
 * the stage is compiled, because a GPU runs the stage slower for a branch to blend in it, even in a
 * scene where no path takes the branch.
 **/
template <bool Blends, geometry::Traversal T, texture::Texels X, typename S>
MOYA_KERNEL Stage shadeSurface(const Paths<T, X> & paths, S & state) {
    const geometry::Hit hit = MOYA_PATH(state, hit);
    const geometry::Ray & ray = MOYA_PATH(state, ray);
    const std::uint32_t met = paths.lights.at(hit);
    surface::ShadingPoint point;
    bool blended = false;
    if (met == geometry::kNoPrimitive) {
        point = paths.surfaces.at(hit, ray);
        if (passedBy(paths.surfaces, paths.textures, state, hit, point)) {
            return MOYA_PATH(state, passes) >= kMostPassed ? Stage::Ended : Stage::Intersect;
        }
        blended = Blends && point.found() && point.material != surface::kNoMaterial && paths.surfaces.materials[point.material].blended != 0U;
    }
    if (!blended) {
        covers(state);
        if (met != geometry::kNoPrimitive) {
            meetLight(paths, state, hit, met);
            return Stage::Ended;
        }
        firstHit(paths, state, hit, ray, point);
        cover(paths, state, hit, point.material, hit.distance);
    }
    if (!point.found() || !bounce<Blends>(paths, state, hit, point, blended)) {
        return Stage::Ended;
    }
    return Stage::Intersect;
}

/**
 * One path, from the camera until it leaves the scene or ends: each stage run back to back, from
 * intersect, in the order each gives the next. Each light the path gathers records its event,
 * after the event of the bounce it arrived by.
 *
 * A dielectric bends light by its own index over that of the medium beyond it, which is the
 * medium the path is in leaving the surface out. A path that crosses a surface as it scatters
 * enters or leaves the medium it encloses.
 **/
template <geometry::Traversal T, texture::Texels X, typename S>
MOYA_KERNEL void trace(const Paths<T, X> & paths, S & state) {
    Stage stage = Stage::Intersect;
    while (stage != Stage::Ended) {
        switch (stage) {
            case Stage::Intersect:
                stage = intersect(paths, state);
                break;
            case Stage::Medium:
                stage = shadeMedium(paths, state);
                break;
            case Stage::Surface:
                stage = paths.surfaces.blends != 0U ? shadeSurface<true>(paths, state) : shadeSurface<false>(paths, state);
                break;
            case Stage::Leave:
                stage = leaveScene(paths, state);
                break;
            case Stage::Ended:
                break;
        }
    }
}

/**
 * One pixel of a pass: each of its samples traced, and added to the pixel in index order. The
 * first half of each run of samples, which is stratified as a whole run is, goes to the half
 * beauty too. A pixel that has stopped takes none, and its records of what samples cover are
 * empty. Each sample's record starts as one that met nothing, of its weight, so a path that ends
 * before its camera ray meets anything still holds its weight there. While the guiding field
 * trains, each path trains it once it ends.
 **/
template <geometry::Traversal T, texture::Texels X>
MOYA_KERNEL void paths(const Paths<T, X> & params, Item item) {
    if (params.pixels.done(item)) {
        for (std::uint32_t i = 0; params.covered.size != 0U && i < params.count; ++i) {
            params.covered[coveredFrom(params, item.x, item.y) + i] = Covered {};
        }
        return;
    }
    const glm::uvec2 pixel { item.x, item.y };
    for (std::uint32_t sample = params.first; sample < params.first + params.count; ++sample) {
        PathState state;
        generate(params, pixel, sample, state);
        if (params.covered.size != 0U) {
            params.covered[coveredFrom(params, item.x, item.y) + (sample - params.first)] =
                Covered { .weight = MOYA_PATH(state, weight), .depth = std::numeric_limits<float>::infinity() };
        }
        trace(params, state);
        if (params.guide.trains()) {
            verticesOf(state).train(params.guide, MOYA_PATH(state, radiance), MOYA_PATH(state, wavelengths));
        }
        if (params.covered.size != 0U) {
            const glm::vec3 rgb = spectrum::toAcescg(MOYA_PATH(state, radiance), MOYA_PATH(state, wavelengths));
            Covered & covered = params.covered[coveredFrom(params, item.x, item.y) + (sample - params.first)];
            covered.red = rgb.x;
            covered.green = rgb.y;
            covered.blue = rgb.z;
        }
        const bool half = (sample % params.run) < (params.run / 2U);
        params.pixels.add(item, MOYA_PATH(state, weight), MOYA_PATH(state, radiance), MOYA_PATH(state, wavelengths), half, MOYA_PATH(state, coverage));
    }
}

};  // namespace v3d::moya::kernel::integrate
