/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/bsdf/AtSurface.h>
#include <moya/libmoya/kernel/bsdf/Bsdf.h>
#include <moya/libmoya/kernel/geometry/Hit.h>
#include <moya/libmoya/kernel/geometry/Offset.h>
#include <moya/libmoya/kernel/geometry/Ray.h>
#include <moya/libmoya/kernel/geometry/Traversal.h>
#include <moya/libmoya/kernel/guide/Guidance.h>
#include <moya/libmoya/kernel/integrate/Dimensions.h>
#include <moya/libmoya/kernel/integrate/Event.h>
#include <moya/libmoya/kernel/integrate/figure/Onward.h>
#include <moya/libmoya/kernel/integrate/Inputs.h>
#include <moya/libmoya/kernel/integrate/manifold/Walk.h>
#include <moya/libmoya/kernel/integrate/media/Collisions.h>
#include <moya/libmoya/kernel/integrate/media/Crossings.h>
#include <moya/libmoya/kernel/integrate/media/Flight.h>
#include <moya/libmoya/kernel/integrate/media/Enclosure.h>
#include <moya/libmoya/kernel/integrate/media/Glowing.h>
#include <moya/libmoya/kernel/integrate/media/Media.h>
#include <moya/libmoya/kernel/integrate/opacity/Clear.h>
#include <moya/libmoya/kernel/integrate/opacity/Opacity.h>
#include <moya/libmoya/kernel/integrate/opacity/Passing.h>
#include <moya/libmoya/kernel/integrate/PathState.h>
#include <moya/libmoya/kernel/integrate/Settings.h>
#include <moya/libmoya/kernel/integrate/shadow/Sent.h>
#include <moya/libmoya/kernel/integrate/shadow/State.h>
#include <moya/libmoya/kernel/light/Dome.h>
#include <moya/libmoya/kernel/light/Emission.h>
#include <moya/libmoya/kernel/light/Light.h>
#include <moya/libmoya/kernel/light/Lights.h>
#include <moya/libmoya/kernel/light/LightSample.h>
#include <moya/libmoya/kernel/light/Picked.h>
#include <moya/libmoya/kernel/light/Pose.h>
#include <moya/libmoya/kernel/light/Sampling.h>
#include <moya/libmoya/kernel/light/spherical/SphericalTriangle.h>
#include <moya/libmoya/kernel/Qualifiers.h>
#include <moya/libmoya/kernel/sample/ZSobol.h>
#include <moya/libmoya/kernel/spectrum/RgbTable.h>
#include <moya/libmoya/kernel/spectrum/Spectrum.h>
#include <moya/libmoya/kernel/spectrum/Wavelengths.h>
#include <moya/libmoya/kernel/surface/Material.h>
#include <moya/libmoya/kernel/surface/ShadingPoint.h>
#include <moya/libmoya/kernel/surface/Surfaces.h>
#include <moya/libmoya/kernel/texture/Texels.h>
#include <moya/libmoya/kernel/volume/Coefficients.h>
#include <moya/libmoya/kernel/volume/Homogeneous.h>
#include <moya/libmoya/kernel/volume/Enclosed.h>
#include <moya/libmoya/kernel/volume/Medium.h>
#include <moya/libmoya/kernel/volume/Volumes.h>

#include <cmath>
#include <cstdint>
#include <limits>

#include <glm/geometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::moya::kernel::integrate {

/**
 * What passes along a shadow ray. share is what the surfaces it meets let through, and through
 * what the media and the blended surfaces it crosses let through at each wavelength. chance is
 * the density with which a path tracked through those media would have passed them all, over the
 * density with which the shadow ray tracked the volumes among them. A ray that crosses neither a
 * medium nor a blended surface lets through one at each wavelength, with a chance of one.
 *
 * colliding is the density, by length, with which such a path would then have collided at the
 * ray's end, over the same: its chance times the majorant there. ended is the key of the closed
 * surface whose medium the ray ends in, or media::kNotInside where it ends in none, and medium
 * the material that medium is of.
 **/
struct Passed {
    float share { 0.0F };
    spectrum::SampledSpectrum through { 1.0F };
    float chance { 1.0F };
    float colliding { 0.0F };
    std::uint32_t ended { media::kNotInside };
    std::uint32_t medium { surface::kNoMaterial };
};

/** The power heuristic's weight for a strategy of one density against another. **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the strategy's own, then the other's
MOYA_KERNEL inline float powerHeuristic(float own, float other) {
    const float ownSquared = own * own;
    const float sum = ownSquared + (other * other);
    return sum > 0.0F ? ownSquared / sum : 0.0F;
}

/**
 * The ray that leaves a shading point along a direction. One that leaves on the side the
 * geometric normal faces starts from where a smooth surface lies, and each starts off the surface.
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the direction, then the time
MOYA_KERNEL inline geometry::Ray leavingRay(const surface::ShadingPoint & point, const glm::vec3 & direction, float time, std::uint32_t kind) {
    const bool outward = glm::dot(direction, point.geometric) > 0.0F;
    geometry::Ray out;
    out.origin = geometry::offsetStart(outward ? point.leave : point.position, outward ? point.geometric : -point.geometric);
    out.direction = direction;
    out.start = 0.0F;
    out.end = std::numeric_limits<float>::infinity();
    out.time = time;
    out.kind = kind;
    return out;
}

/**
 * Whether a part of a light is drawn once the light is drawn: a mesh light's triangle, or a volume
 * light's brick.
 **/
MOYA_KERNEL inline bool inParts(const light::Light & light) {
    return light.shape == light::Shape::Mesh || light.shape == light::Shape::Volume;
}

/**
 * The light a light sample draws at a shading point of the path's set of linked lights, at a time
 * within the shutter. The set's light tree draws it, or the power of every light does, with a mesh
 * light's triangle then drawn in proportion to its area, and a volume light's brick in proportion
 * to its emission. Its chance holds the triangle's or the brick's. A light drawn by power that
 * does not light the set draws nothing.
 **/
template <typename S>
MOYA_KERNEL light::Picked pickLight(const light::Lights & lights, const surface::Surfaces & surfaces, const Settings & settings, const sample::ZSobol & sampler,
    const surface::ShadingPoint & point, float time, const S & state) {
    const glm::uvec2 pixel = MOYA_PATH(state, pixel);
    const std::uint32_t sample = MOYA_PATH(state, sample);
    const std::uint32_t bounce = MOYA_PATH(state, bounces);
    const float u = sampler.get1D(pixel, sample, bounceDimension(bounce, kLightPick));
    const std::uint32_t set = MOYA_PATH(state, linked);
    if (settings.picking == Picking::Tree) {
        return lights.pickByTree(surfaces, set, point.position, point.shading, time, u);
    }
    light::Picked out { .place = lights.pick(u) };
    if (out.place == geometry::kNoPrimitive || !lights.links.lights(set, out.place)) {
        return light::Picked {};
    }
    out.chance = lights.chance(out.place);
    if (out.chance > 0.0F && inParts(lights.lights[out.place])) {
        out.primitive = lights.pickTriangle(out.place, sampler.get1D(pixel, sample, bounceDimension(bounce, kLightTriangle)));
        out.chance *= lights.triangleChance(out.place, out.primitive);
    }
    return out;
}

/**
 * The chance that pickLight() draws the light at a place, and the triangle given of a mesh light
 * or the brick given of a volume light. It is drawn at a shading point of a set of linked lights
 * with a normal, at a time within the shutter.
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the set, the place, then the time
MOYA_KERNEL inline float pickChance(const light::Lights & lights, const surface::Surfaces & surfaces, const Settings & settings, std::uint32_t set, std::uint32_t place,
    std::uint32_t primitive, const glm::vec3 & from, const glm::vec3 & normal, float time) {  // NOLINT(bugprone-easily-swappable-parameters)
    if (settings.picking == Picking::Tree) {
        return lights.chanceByTree(surfaces, set, place, primitive, from, normal, time);
    }
    const float chance = lights.chance(place);
    return inParts(lights.lights[place]) ? chance * lights.triangleChance(place, primitive) : chance;
}

/**
 * A point drawn on the light at a place from a point, at a time within the shutter, by u. A mesh
 * light's point is drawn on the triangle given, and a volume light's in the brick given, by more
 * as well. A dome light is drawn by its image's compensated way under multiple importance
 * sampling, and by its other way under light samples alone, where nothing else finds what
 * compensation leaves out.
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the place, the triangle, then the time
MOYA_KERNEL inline light::LightSample drawLight(const light::Lights & lights, const surface::Surfaces & surfaces, const Settings & settings, std::uint32_t place,
    std::uint32_t primitive, const glm::vec3 & from, float time, const glm::vec2 & u, const glm::vec2 & more) {  // NOLINT(bugprone-easily-swappable-parameters)
    const light::Light & chosen = lights.lights[place];
    switch (chosen.shape) {
        case light::Shape::Volume:
            return media::glowingSample(lights, surfaces, place, primitive, from, time, u, more);
        case light::Shape::Dome:
            return light::domeSample(lights, place, lights.placement(place, time), from, u, settings.strategy == Strategy::Mis);
        case light::Shape::Rect:
        case light::Shape::Disk:
        case light::Shape::Sphere:
        case light::Shape::Cylinder:
        case light::Shape::Point:
        case light::Shape::Distant:
            return light::sample(chosen, lights.placement(place, time), from, u);
        case light::Shape::Mesh:
            break;
    }
    glm::vec3 corners[3];
    glm::vec3 normal { 0.0F };
    if (primitive == geometry::kNoPrimitive || !lights.triangleAt(surfaces, place, primitive, time, corners, normal)) {
        return light::LightSample {};
    }
    light::spherical::faceTowards(chosen.twoSided, corners, from, normal);
    return light::spherical::triangleSample(corners, normal, from, u);
}

/**
 * The density with which drawLight() draws a point of the light at a place from a point, at a
 * time within the shutter, under multiple importance sampling. A mesh light's point lies on one of
 * its triangles, which a hit names, and its density is on that triangle. A volume light's lies in
 * the brick given.
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the place, then the triangle
MOYA_KERNEL inline float lightDensity(const light::Lights & lights, const surface::Surfaces & surfaces, std::uint32_t place, std::uint32_t primitive,
    const glm::vec3 & from, const glm::vec3 & met, float time) {  // NOLINT(bugprone-easily-swappable-parameters)
    const light::Light & light = lights.lights[place];
    switch (light.shape) {
        case light::Shape::Volume:
            return media::glowingDensity(lights, surfaces, place, primitive, from, met, time);
        case light::Shape::Dome:
            return light::domeDensity(lights, place, lights.placement(place, time), glm::normalize(met - from), true);
        case light::Shape::Rect:
        case light::Shape::Disk:
        case light::Shape::Sphere:
        case light::Shape::Cylinder:
        case light::Shape::Point:
        case light::Shape::Distant:
            return light::density(light, lights.placement(place, time), from, met);
        case light::Shape::Mesh:
            break;
    }
    glm::vec3 corners[3];
    glm::vec3 normal { 0.0F };
    if (!lights.triangleAt(surfaces, place, primitive, time, corners, normal)) {
        return 0.0F;
    }
    light::spherical::faceTowards(light.twoSided, corners, from, normal);
    return light::spherical::triangleDensity(corners, normal, from, met);
}

/** What the light at a place sends to a point from a point drawn on it, at a time. **/
template <texture::Texels X>
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the place, then the time
MOYA_KERNEL spectrum::SampledSpectrum arrivingFrom(const light::Lights & lights, const surface::Surfaces & surfaces, const X & textures, const volume::Volumes & volumes,
    const spectrum::RgbTable & table, std::uint32_t place, float time, const glm::vec3 & from, const light::LightSample & drawn,  // NOLINT(bugprone-easily-swappable-parameters)
    const spectrum::SampledWavelengths & wavelengths) {
    const light::Light & chosen = lights.lights[place];
    switch (chosen.shape) {
        case light::Shape::Mesh:
            return light::glow(chosen, table, wavelengths);
        case light::Shape::Volume:
            return media::glowingEmission(lights, surfaces, textures, volumes, table, place, drawn.point, time, wavelengths);
        case light::Shape::Dome:
            return light::domeRadiance(lights, place, lights.placement(place, time), drawn.incoming, table, wavelengths);
        case light::Shape::Rect:
        case light::Shape::Disk:
        case light::Shape::Sphere:
        case light::Shape::Cylinder:
        case light::Shape::Point:
        case light::Shape::Distant:
            break;
    }
    const light::Pose pose = lights.placement(place, time);
    return light::arriving(chosen, pose, from, drawn.point, drawn.incoming, lights.tint(place, pose, drawn.point), table, wavelengths) *
        lights.shaping(place, pose, -drawn.incoming);
}

/**
 * The weights of a triangle's second and third corners at a point in its plane.
 **/
MOYA_KERNEL inline glm::vec2 cornerWeights(const glm::vec3 (&corners)[3], const glm::vec3 & point) {
    const glm::vec3 second = corners[1] - corners[0];
    const glm::vec3 third = corners[2] - corners[0];
    const glm::vec3 along = point - corners[0];
    const float ss = glm::dot(second, second);
    const float st = glm::dot(second, third);
    const float tt = glm::dot(third, third);
    const float below = (ss * tt) - (st * st);
    if (!(std::fabs(below) > 0.0F)) {
        return glm::vec2 { 0.0F };
    }
    const float as = glm::dot(along, second);
    const float at = glm::dot(along, third);
    return glm::vec2 { ((tt * as) - (st * at)) / below, ((ss * at) - (st * as)) / below };
}

/**
 * What a shaded mesh light sends to a point from a point drawn on one of its triangles, at a
 * ray's time. It is the emission of the material there, shaded as a hit from the point would be.
 * It sends nothing from behind a light that emits from one face.
 **/
template <geometry::Traversal T, texture::Texels X>
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the place, the triangle, then the time
MOYA_KERNEL spectrum::SampledSpectrum shadedFrom(const Paths<T, X> & paths, std::uint32_t place, std::uint32_t primitive, float time, const glm::vec3 & from,
    const light::LightSample & drawn, const spectrum::SampledWavelengths & wavelengths) {
    const light::Light & chosen = paths.lights.lights[place];
    glm::vec3 corners[3];
    glm::vec3 normal { 0.0F };
    if (!paths.lights.triangleAt(paths.surfaces, place, primitive, paths.surfaces.held(time), corners, normal)) {
        return spectrum::SampledSpectrum(0.0F);
    }
    geometry::Hit hit;
    hit.distance = 1.0F;
    hit.primitive = primitive;
    hit.uv = cornerWeights(corners, drawn.point);
    hit.time = time;
    hit.depth = chosen.depth;
    for (std::uint32_t level = 0; level < chosen.depth && level < geometry::kInstanceDepth; ++level) {
        hit.instances[level] = chosen.chain[level];
    }
    geometry::Ray ray;
    ray.origin = from;
    ray.direction = drawn.point - from;
    ray.start = 0.0F;
    ray.end = 1.0F;
    ray.time = time;
    const surface::ShadingPoint point = paths.surfaces.at(hit, ray);
    if (!point.found() || !(point.front || chosen.twoSided)) {
        return spectrum::SampledSpectrum(0.0F);
    }
    return bsdf::emittedAt(paths.surfaces, paths.textures, point, paths.table, paths.albedos, wavelengths, -drawn.incoming);
}

/**
 * Whether a ray inside media passes by the surface a hit met. It passes a boundary, and a surface
 * that encloses a medium of lower priority than the medium it is in. A surface it passes it
 * enters or leaves, as it crosses it. One it enters whose material shades its medium is shaded
 * for that medium where the ray crosses it, as bsdf::enclosedAt() gives it.
 **/
template <texture::Texels X>
MOYA_KERNEL bool passesBy(const surface::Surfaces & surfaces, const X & textures, media::Media & media, const geometry::Hit & hit, const surface::ShadingPoint & point) {
    if (!point.found() || point.material == surface::kNoMaterial) {
        return false;
    }
    const surface::Material & material = surfaces.materials[point.material];
    if (!material.encloses()) {
        return false;
    }
    media::Enclosure crossed = media::enclosureOf(surfaces, hit, point.material);
    if (material.boundary == 0U && !media.outranked(crossed.priority)) {
        return false;
    }
    if (material.shadedMedium != 0U && point.front) {
        const volume::Enclosed shaded = bsdf::enclosedAt(surfaces, textures, point);
        crossed = media::enclosureOf(surfaces, hit, point.material, crossed.walk != 0U, &shaded);
    }
    media.cross(crossed, point.front);
    return true;
}

/**
 * Takes the transmittance of the medium a path is in over a distance into what passes along a
 * shadow ray. tracked are the path's chances, times the transmittance of each medium so far.
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the media, then the distance
MOYA_KERNEL inline void attenuate(const surface::Surfaces & surfaces, const spectrum::RgbTable & table, const media::Media & media, float distance,
    const spectrum::SampledWavelengths & wavelengths, Passed & out, spectrum::SampledSpectrum & tracked) {
    const volume::Medium * medium = media::mediumOf(surfaces, media);
    if (medium == nullptr || volume::empty(*medium)) {
        return;
    }
    const volume::Coefficients coefficients = volume::coefficientsOf(table, *medium, wavelengths);
    const spectrum::SampledSpectrum passes = volume::transmittance(coefficients.extinction(), distance);
    out.through *= passes;
    tracked *= passes;
}

/**
 * Takes what the volumes along a stretch of a shadow ray let through, from its start up to a
 * parameter, into what passes it, by ratio tracking. False when nothing passes.
 *
 * Distances are drawn against the sum of each volume's bound over the cell of it the ray is in,
 * at the wavelength the path is tracked by, and drawn again wherever that majorant changes. Each
 * number comes from collisionDraw(), counted on from collisions, which starts at
 * kShadowCollisions for each light sample. At each collision every wavelength lets through what
 * is left of the majorant there, and over the last stretch the majorant's transmittance.
 *
 * tracked are the chances the path would have passed so far, and shadowed the chances the shadow
 * ray tracked it by, which start from the path's chances. A collision's factor weighs the light by
 * its value over the shadow ray's density, which lighten() takes into shadowed. tracked take the
 * same factor over the same density, so the chance of passing is their average once shadowed have
 * an average of one again. ending takes the volumes' majorant over the last stretch, or none where
 * the ray crosses no volume.
 **/
template <texture::Texels X>
MOYA_KERNEL bool passVolumes(const surface::Surfaces & surfaces, const X & textures, const volume::Volumes & volumes, const spectrum::RgbTable & table,
    const sample::ZSobol & sampler, const shadow::State & state, const geometry::Ray & shadow, float to, Passed & out,
    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the path's chances, then the shadow's
    spectrum::SampledSpectrum & tracked, spectrum::SampledSpectrum & shadowed, std::uint32_t & collisions, spectrum::SampledSpectrum & ending) {
    ending = spectrum::SampledSpectrum(0.0F);
    media::Crossings crossings = media::crossed(surfaces, volumes, shadow, shadow.start, to);
    if (crossings.count == 0U) {
        return true;
    }
    const spectrum::SampledWavelengths & wavelengths = MOYA_PATH(state, wavelengths);
    const glm::uvec2 pixel = MOYA_PATH(state, pixel) + sampler.origin;
    const std::uint32_t sample = MOYA_PATH(state, sample);
    const std::uint32_t bounce = MOYA_PATH(state, bounces);
    const int chosen = media::trackedOf(pixel, sample);
    const auto weigh = [&](const spectrum::SampledSpectrum & value, const spectrum::SampledSpectrum & density) {
        const float average = media::lighten(shadowed, density);
        if (!(average > 0.0F)) {
            return false;
        }
        out.through *= value / average;
        tracked *= value / average;
        return !out.through.black();
    };
    const auto draw = [&pixel, sample, bounce, &collisions]() { return media::collisionDraw(pixel, sample, bounce, collisions++); };
    media::Flight flight { .t = shadow.start, .end = to, .length = glm::length(shadow.direction), .tracked = chosen };
    while (flight.fly(surfaces, textures, volumes, table, crossings, wavelengths, shadow.time, draw)) {
        volume::Coefficients here;
        media::joinCrossed(surfaces, textures, volumes, table, crossings, flight.t, wavelengths, shadow.time, here);
        if (!weigh(flight.passed * media::leftOf(flight.majorant, here.extinction()), flight.passed * flight.majorant)) {
            return false;
        }
    }
    if (!flight.reached) {
        return false;
    }
    ending = flight.majorant;
    return weigh(flight.passed, flight.passed);
}

/**
 * Ends what passes along a shadow ray that reached its end in media. Its chance is the average of
 * the chances a tracked path would have passed it by. Its chance of colliding there is the average
 * of those times the majorant there: the extinction of the medium the ray ends in, and the
 * volumes' majorant over its last stretch. It ends in the closed surface whose medium it is in.
 **/
MOYA_KERNEL inline void endIn(const surface::Surfaces & surfaces, const spectrum::RgbTable & table, const media::Media & media, const spectrum::SampledWavelengths & wavelengths,
    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the chances, then the majorant
    const spectrum::SampledSpectrum & tracked, spectrum::SampledSpectrum ending, Passed & out) {
    const volume::Medium * medium = media::mediumOf(surfaces, media);
    if (medium != nullptr && !volume::empty(*medium)) {
        ending += volume::coefficientsOf(table, *medium, wavelengths).extinction();
    }
    out.chance = tracked.average();
    out.colliding = (tracked * ending).average();
    out.ended = media.mediumKey();
    out.medium = media.medium();
}

/** Sets the media a shadow ray ends in, where a place for them is given. **/
MOYA_KERNEL inline void keep(media::Media * left, const media::Media & ended) {
    if (left != nullptr) {
        *left = ended;
    }
}

/**
 * Takes a shadow ray past a surface it met, whose share goes into through, or into out when the
 * surface is blended. A surface passedBy() names casts no shadow, and the ray enters or leaves its
 * medium. One the light's shadow link leaves out casts none either. False when nothing passes.
 **/
template <geometry::Traversal T, texture::Texels X>
MOYA_KERNEL bool passSurface(const Paths<T, X> & paths, const light::Light & light, const geometry::Hit & hit, const geometry::Ray & shadow, const shadow::State & state,
    media::Media & media, float & through, Passed & out) {
    if (paths.surfaces.media != 0U && passesBy(paths.surfaces, paths.textures, media, hit, paths.surfaces.at(hit, shadow))) {
        return true;
    }
    if (!paths.lights.links.casts(light, hit)) {
        return true;
    }
    if (opacity::blendedAt(paths.surfaces, hit)) {
        out.through *= opacity::clearAt(paths.surfaces, paths.textures, paths.table, MOYA_PATH(state, wavelengths), hit, shadow);
        return !out.through.black();
    }
    through *= 1.0F - opacity::opacityAt(paths.surfaces, paths.textures, hit, shadow);
    return through > 0.0F;
}

/**
 * The light that passes along a shadow ray, past everything that casts its shadows. Each surface
 * it meets lets one minus its opacity through, so a solid one lets none through. A blended one
 * lets a share of each wavelength through, as opacity::clearAt() gives it.
 *
 * A ray from a light whose shadow link leaves instances out passes through each of those, from
 * just past where it met it. One that meets more than kMostPassed surfaces, left out or cut out,
 * is taken as blocked. It passes the parts of a figure in their order, as figure::Onward does, and
 * no medium lies between them.
 *
 * Where any material encloses a medium, the ray carries a copy of media, those of the path it
 * leaves, and passes by the surfaces passedBy() names, entering and leaving their media as a path
 * does. Each medium between lets through its transmittance at each wavelength, by Beer and
 * Lambert's law, and each volume what passVolumes() gives. At the ray's end, the majorant is the
 * extinction of the medium it ends in and the volumes' majorant over its last stretch. When left
 * is given, it takes the media the ray ends in.
 **/
template <geometry::Traversal T, texture::Texels X>
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the state, then the media it starts in
MOYA_KERNEL Passed passing(const Paths<T, X> & paths, const light::Light & light, const geometry::Ray & shadow, const shadow::State & state, const media::Media & from,
    media::Media * left = nullptr) {
    Passed out;
    if (paths.surfaces.media == 0U && !paths.volumes.any() && !light.shadowLinked) {
        opacity::Passing<X> filter { .surfaces = paths.surfaces, .textures = paths.textures, .table = paths.table, .wavelengths = MOYA_PATH(state, wavelengths), .ray = shadow };
        out.share = paths.traversal.any(shadow, filter) ? 0.0F : filter.passing;
        out.through = filter.tint;
        keep(left, from);
        return out;
    }
    media::Media media = from;
    spectrum::SampledSpectrum tracked = MOYA_PATH(state, chances);
    spectrum::SampledSpectrum shadowed = MOYA_PATH(state, chances);
    std::uint32_t collisions = media::kShadowCollisions;
    const float length = glm::length(shadow.direction);
    figure::Onward onward { .ray = shadow };
    float through = 1.0F;
    spectrum::SampledSpectrum ending(0.0F);
    while (onward.met < kMostPassed) {
        const geometry::Hit hit = onward.next(paths.traversal, paths.surfaces);
        const float reached = hit.found() ? hit.distance : shadow.end;
        if (paths.surfaces.media != 0U && !onward.within()) {
            attenuate(paths.surfaces, paths.table, media, (reached - onward.ray.start) * length, MOYA_PATH(state, wavelengths), out, tracked);
            if (out.through.black()) {
                return Passed {};
            }
        }
        if (paths.volumes.any() && !onward.within() &&
            !passVolumes(paths.surfaces, paths.textures, paths.volumes, paths.table, paths.sampler, state, onward.ray, reached, out, tracked, shadowed, collisions, ending)) {
            return Passed {};
        }
        if (!hit.found()) {
            out.share = through;
            endIn(paths.surfaces, paths.table, media, MOYA_PATH(state, wavelengths), tracked, ending, out);
            keep(left, media);
            return out;
        }
        if (!passSurface(paths, light, hit, shadow, state, media, through, out)) {
            return Passed {};
        }
        onward.pass(paths.surfaces);
    }
    return Passed {};
}

/**
 * The two numbers a light sample draws a point in a volume light by, beside its point's, from the
 * hash collisionDraw() gives at kGlowDraws.
 **/
template <typename S>
MOYA_KERNEL glm::vec2 glowDraw(const sample::ZSobol & sampler, const S & state) {
    return media::collisionDraw(MOYA_PATH(state, pixel) + sampler.origin, MOYA_PATH(state, sample), MOYA_PATH(state, bounces), media::kGlowDraws);
}

/**
 * Whether the point a shadow ray reached in a light emits: anywhere in any light but a closed
 * surface's, whose point emits where the ray ends in the surface's own medium of the light's
 * material.
 **/
MOYA_KERNEL inline bool inGlow(const light::Light & light, const Passed & passed) {
    if (light.shape != light::Shape::Volume || light.geometry != geometry::kNoPrimitive) {
        return true;
    }
    return passed.ended != media::kNotInside && passed.medium == light.material && passed.ended == media::keyOf(light.chain, light.depth);
}

/**
 * The media a shadow ray from a shading point starts in: a path's, having entered or left the
 * medium the surface encloses where the ray crosses the surface. A surface whose material shades
 * its medium encloses the one the BSDF at the point gives.
 **/
MOYA_KERNEL inline media::Media shadowMedia(const surface::Surfaces & surfaces, const geometry::Hit & hit, const surface::ShadingPoint & point,
    const bsdf::Bsdf & scattering, const geometry::Ray & shadow, media::Media out) {
    if (surfaces.media == 0U || point.material == surface::kNoMaterial || !surfaces.materials[point.material].encloses()) {
        return out;
    }
    const bool above = glm::dot(shadow.direction, point.geometric) > 0.0F;
    if (above != point.front) {
        const surface::Material & material = surfaces.materials[point.material];
        out.cross(media::enclosureOf(surfaces, hit, point.material, media::walksInto(material), &scattering.enclosed), point.front);
    }
    return out;
}

/**
 * Makes the state of a light sample's shadow ray: next event estimation at a point, up to the
 * shadow ray. A light is drawn by pickLight(), then a point on it. toward(place, incoming, parts)
 * fills parts with what each of the point's scatterers sends towards the point drawn on the light
 * at place: its projected value and its density. It gives how many it filled, at most N. A part
 * whose value is black sends nothing, and is left out of the state. aim(chosen, drawn, ray,
 * media) sets the shadow ray between the point and the point drawn, and the media it starts in.
 * eventOf(part) is the event a part's light is gathered after.
 *
 * False when the sample gathers nothing whatever passes along the ray: no light is picked, no
 * point is drawn, no scatterer sends anything, or the light sends nothing towards the point. A
 * light that only a light sample finds is sampled whatever the strategy. It lies at one point or
 * along one direction, or its shadow link leaves an instance out. While the BSDF alone finds the
 * lights, a light sample of any other light gathers nothing.
 **/
template <std::uint32_t N, geometry::Traversal T, texture::Texels X, typename V, typename A, typename E, typename S>
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the scatterers, the ray, then the events
MOYA_KERNEL bool lightSample(const Paths<T, X> & paths, const surface::ShadingPoint & point, const S & state, const V & toward, const A & aim,
    const E & eventOf, shadow::State & out) {
    const glm::uvec2 pixel = MOYA_PATH(state, pixel);
    const std::uint32_t sample = MOYA_PATH(state, sample);
    const std::uint32_t bounce = MOYA_PATH(state, bounces);
    const float held = paths.surfaces.held(MOYA_PATH(state, ray).time);
    const light::Picked picked = pickLight(paths.lights, paths.surfaces, paths.settings, paths.sampler, point, held, state);
    const float chance = picked.chance;
    if (!(chance > 0.0F)) {
        return false;
    }
    const std::uint32_t place = picked.place;
    const light::Light & chosen = paths.lights.lights[place];
    const bool alone = light::sampledAlone(chosen);
    if (paths.settings.strategy == Strategy::Bsdf && !alone) {
        return false;
    }
    const light::LightSample drawn = drawLight(paths.lights, paths.surfaces, paths.settings, place, picked.primitive, point.position, held,
        paths.sampler.get2D(pixel, sample, bounceDimension(bounce, kLightPoint)), glowDraw(paths.sampler, state));
    if (!drawn.found()) {
        return false;
    }
    bsdf::Bsdf::Part parts[N];
    const std::uint32_t count = toward(place, drawn.incoming, parts);
    shadow::Sent & sent = MOYA_PATH(out, sent);
    sent.count = 0;
    for (std::uint32_t i = 0; i < count; ++i) {
        if (!parts[i].projected.black()) {
            sent.parts[sent.count] = shadow::Sent::Part { .projected = parts[i].projected, .density = parts[i].density, .event = eventOf(parts[i]) };
            ++sent.count;
        }
    }
    if (sent.count == 0U) {
        return false;
    }
    const spectrum::SampledSpectrum emitted = chosen.shaded
        ? shadedFrom(paths, place, picked.primitive, MOYA_PATH(state, ray).time, point.position, drawn, MOYA_PATH(state, wavelengths))
        : arrivingFrom(paths.lights, paths.surfaces, paths.textures, paths.volumes, paths.table, place, held, point.position, drawn, MOYA_PATH(state, wavelengths));
    if (emitted.black()) {
        return false;
    }
    MOYA_PATH(out, pixel) = pixel;
    MOYA_PATH(out, sample) = sample;
    MOYA_PATH(out, bounces) = bounce;
    MOYA_PATH(out, wavelengths) = MOYA_PATH(state, wavelengths);
    MOYA_PATH(out, weight) = MOYA_PATH(state, weight);
    MOYA_PATH(out, expression) = MOYA_PATH(state, expression);
    MOYA_PATH(out, slot) = MOYA_PATH(state, slot);
    MOYA_PATH(out, throughput) = MOYA_PATH(state, throughput);
    MOYA_PATH(out, chances) = MOYA_PATH(state, chances);
    aim(chosen, drawn, MOYA_PATH(out, ray), MOYA_PATH(out, media));
    MOYA_PATH(out, light) = place;
    MOYA_PATH(out, emitted) = emitted;
    MOYA_PATH(out, density) = chance * drawn.density;
    MOYA_PATH(out, weighed) = paths.settings.strategy == Strategy::Mis && !alone ? 1U : 0U;
    return true;
}

/** What passes along a shadow ray, as passing() gives it. **/
template <geometry::Traversal T, texture::Texels X>
MOYA_KERNEL Passed passingOf(const Paths<T, X> & paths, const shadow::State & shadow) {
    return passing(paths, paths.lights.lights[MOYA_PATH(shadow, light)], MOYA_PATH(shadow, ray), shadow, MOYA_PATH(shadow, media));
}

/**
 * The light a light sample brings in, given what passed along its shadow ray, weighed against
 * each scatterer's own sample by the power heuristic. Nothing comes in when nothing passed, or
 * when the ray did not end where the light's point emits.
 *
 * The light is gathered part by part: each part's value towards the light, weighed against that
 * part's own density. Each part's light is gathered after its event, so expressions split it by
 * lobe. Light that crosses media is multiplied by their transmittance, and the part's density is
 * multiplied by the chance a tracked path would have passed them. A tracked path finds a volume
 * light's point by colliding there, so the part's density is multiplied by passing()'s chance of
 * that instead.
 **/
template <geometry::Traversal T, texture::Texels X>
MOYA_KERNEL spectrum::SampledSpectrum lit(const Paths<T, X> & paths, const shadow::State & shadow, const Passed & passed) {
    spectrum::SampledSpectrum out(0.0F);
    const light::Light & chosen = paths.lights.lights[MOYA_PATH(shadow, light)];
    if (!(passed.share > 0.0F) || !inGlow(chosen, passed)) {
        return out;
    }
    const float density = MOYA_PATH(shadow, density);
    const bool weighed = MOYA_PATH(shadow, weighed) != 0U;
    const float found = chosen.shape == light::Shape::Volume ? passed.colliding : passed.chance;
    const shadow::Sent & sent = MOYA_PATH(shadow, sent);
    for (std::uint32_t i = 0; i < sent.count; ++i) {
        const shadow::Sent::Part & part = sent.parts[i];
        const float weight = weighed ? powerHeuristic(density, part.density * found) : 1.0F;
        const spectrum::SampledSpectrum piece = part.projected * MOYA_PATH(shadow, emitted) * (passed.share * weight / density) * passed.through;
        out += piece;
        gathered(paths, shadow, part.event, litBy(chosen), MOYA_PATH(shadow, throughput) * piece);
    }
    return out;
}

/**
 * What the CPU does with a light sample's shadow ray: traces it at once, and adds what lit()
 * gives of what passes to the path's light, times the path's throughput. timed says the ray is
 * timed as tracking. A device that queues shadow rays brings a cast() of its own for its own state.
 **/
template <geometry::Traversal T, texture::Texels X>
MOYA_KERNEL void cast(const Paths<T, X> & paths, PathState & state, const shadow::State & shadow, bool timed) {
    const std::uint64_t mark = texture::started(paths.textures);
    const Passed passed = passingOf(paths, shadow);
    if (timed) {
        texture::finished(paths.textures, texture::Work::Tracking, mark);
    }
    MOYA_PATH(state, radiance) += MOYA_PATH(shadow, throughput) * lit(paths, shadow, passed);
}

/**
 * Next event estimation at a shading point, closure by closure: the shadow ray's state
 * lightSample() makes, handed to cast(), which adds the light that passes to the path. A closure
 * whose bounce towards the light its kind's depth limit refuses sends nothing, since a BSDF sample
 * of that bounce ends the path. Past the depth limit of every bounce, no light is sampled at all.
 * On a marked caster, the transmission of its refracting closure towards a light that walks
 * already reach sends nothing, as walkedTo() says.
 *
 * The shadow ray leaves the shading point as a path's ray leaves it. One towards a distant or a
 * dome light runs on past everything in the scene. A shadow ray that crosses the surface it leaves
 * enters or leaves the medium the surface encloses, as a path that scatters across it does. The
 * point of a closed surface's light emits only where the shadow ray ends in its medium. A shadow
 * ray through media is tracking, and is timed as tracking.
 **/
template <geometry::Traversal T, texture::Texels X, typename S>
MOYA_KERNEL void direct(const Paths<T, X> & paths, const geometry::Hit & hit, const surface::ShadingPoint & point, const bsdf::Bsdf & scattering,
    const glm::vec3 & outgoing, S & state) {
    if (depthOf(state) >= paths.settings.maxDepth) {
        return;
    }
    const auto toward = [&](std::uint32_t place, const glm::vec3 & incoming, bsdf::Bsdf::Part * parts) {
        const std::uint64_t evaluating = texture::started(paths.textures);
        const std::uint32_t walked =
            manifold::walkedTo(paths.settings, paths.surfaces, paths.lights, state, hit, place) ? manifold::refractingOf(scattering) : manifold::kNoClosure;
        std::uint32_t count = 0;
        for (; count < scattering.count && count < bsdf::kMostClosures; ++count) {
            const bsdf::Bsdf::Part part = scattering.part(count, outgoing, incoming);
            if (within(paths.settings, part.lobe, state) && (count != walked || part.lobe != bsdf::Lobe::Transmission)) {
                parts[count] = part;
            }
        }
        if (scattering.haired()) {
            texture::finished(paths.textures, texture::Work::Hair, evaluating);
        }
        return count;
    };
    const auto aim = [&](const light::Light & chosen, const light::LightSample & drawn, geometry::Ray & ray, media::Media & media) {
        ray = leavingRay(point, drawn.incoming, MOYA_PATH(state, ray).time, geometry::kShadowRay);
        if (chosen.shape != light::Shape::Distant && chosen.shape != light::Shape::Dome) {
            ray.direction = drawn.point - ray.origin;
            ray.end = 1.0F - kShadowShort;
        }
        media = paths.surfaces.media != 0U ? shadowMedia(paths.surfaces, hit, point, scattering, ray, MOYA_PATH(state, media)) : MOYA_PATH(state, media);
    };
    const auto eventOf = [](const bsdf::Bsdf::Part & part) {
        return scatteredBy(part.lobe, false, part.diffuse, part.label);
    };
    shadow::State shadow;
    if (lightSample<bsdf::kMostClosures>(paths, point, state, toward, aim, eventOf, shadow)) {
        cast(paths, state, shadow, paths.surfaces.media != 0U || paths.volumes.any());
    }
}

/**
 * Next event estimation at a point in a medium, as direct() takes it, of the medium's phase
 * function towards where the path came from. Where the field guides the point, a light sample is
 * weighed by the density of the mixture the path draws its direction from. A point in a medium has
 * no normal, so a light is picked as for a point that faces every way. The shadow ray starts at
 * the point itself, in the path's media. The light is gathered after the event in the medium. The
 * shadow ray is timed with the tracking that reached the point.
 **/
template <geometry::Traversal T, texture::Texels X, typename S>
MOYA_KERNEL void directInMedium(const Paths<T, X> & paths, const volume::Coefficients & coefficients, const guide::Guidance & guided,
    const glm::vec3 & at, const glm::vec3 & forward, S & state) {  // NOLINT(bugprone-easily-swappable-parameters) - the point, then the direction
    surface::ShadingPoint point;
    point.position = at;
    point.shading = glm::vec3 { 0.0F };
    const auto toward = [&](std::uint32_t /*place*/, const glm::vec3 & incoming, bsdf::Bsdf::Part * parts) {
        const float cosine = glm::dot(forward, incoming);
        parts[0].projected = volume::phaseValue(coefficients, cosine);
        parts[0].density = volume::guidedPhaseDensity(coefficients, guided, forward, incoming);
        return 1U;
    };
    const auto aim = [&](const light::Light & chosen, const light::LightSample & drawn, geometry::Ray & ray, media::Media & media) {
        ray.origin = at;
        ray.direction = drawn.incoming;
        ray.start = 0.0F;
        ray.end = std::numeric_limits<float>::infinity();
        ray.time = MOYA_PATH(state, ray).time;
        ray.kind = geometry::kShadowRay;
        if (chosen.shape != light::Shape::Distant && chosen.shape != light::Shape::Dome) {
            ray.direction = drawn.point - at;
            ray.end = 1.0F - kShadowShort;
        }
        media = MOYA_PATH(state, media);
    };
    const auto eventOf = [](const bsdf::Bsdf::Part & /*part*/) {
        return scatteredInMedium();
    };
    shadow::State shadow;
    if (lightSample<1>(paths, point, state, toward, aim, eventOf, shadow)) {
        cast(paths, state, shadow, false);
    }
}

};  // namespace v3d::moya::kernel::integrate
