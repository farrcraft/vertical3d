/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/bsdf/AtSurface.h>
#include <moya/libmoya/kernel/bsdf/Bsdf.h>
#include <moya/libmoya/kernel/bsdf/Closure.h>
#include <moya/libmoya/kernel/bsdf/Lobe.h>
#include <moya/libmoya/kernel/bsdf/Singular.h>
#include <moya/libmoya/kernel/geometry/Hit.h>
#include <moya/libmoya/kernel/geometry/Ray.h>
#include <moya/libmoya/kernel/geometry/Traversal.h>
#include <moya/libmoya/kernel/integrate/Dimensions.h>
#include <moya/libmoya/kernel/integrate/Event.h>
#include <moya/libmoya/kernel/integrate/Inputs.h>
#include <moya/libmoya/kernel/integrate/LightSamples.h>
#include <moya/libmoya/kernel/integrate/manifold/Chained.h>
#include <moya/libmoya/kernel/integrate/manifold/Walk.h>
#include <moya/libmoya/kernel/integrate/media/Enclosure.h>
#include <moya/libmoya/kernel/integrate/media/Media.h>
#include <moya/libmoya/kernel/integrate/opacity/Opacity.h>
#include <moya/libmoya/kernel/integrate/PathState.h>
#include <moya/libmoya/kernel/integrate/Settings.h>
#include <moya/libmoya/kernel/integrate/shadow/State.h>
#include <moya/libmoya/kernel/light/Emission.h>
#include <moya/libmoya/kernel/light/Light.h>
#include <moya/libmoya/kernel/light/LightSample.h>
#include <moya/libmoya/kernel/light/Lights.h>
#include <moya/libmoya/kernel/light/Picked.h>
#include <moya/libmoya/kernel/light/Pose.h>
#include <moya/libmoya/kernel/light/Sampling.h>
#include <moya/libmoya/kernel/Qualifiers.h>
#include <moya/libmoya/kernel/spectrum/Spectrum.h>
#include <moya/libmoya/kernel/spectrum/Wavelengths.h>
#include <moya/libmoya/kernel/surface/Frame.h>
#include <moya/libmoya/kernel/surface/Material.h>
#include <moya/libmoya/kernel/surface/ShadingPoint.h>
#include <moya/libmoya/kernel/surface/Surfaces.h>
#include <moya/libmoya/kernel/texture/Texels.h>

#include <cmath>
#include <cstdint>

#include <glm/geometric.hpp>
#include <glm/mat3x3.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::moya::kernel::integrate::manifold {

/** Whether a light lies afar, so a walk ends at a direction towards it rather than at a point. **/
MOYA_KERNEL inline bool afar(const light::Light & light) {
    return light.shape == light::Shape::Distant || light.shape == light::Shape::Dome;
}

/**
 * The unit normal of the face of a light's shape, or of a mesh light's triangle, at a point on
 * it, at a time held to the shutter. False for a light with no surface.
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the place, the triangle, then the time
MOYA_KERNEL inline bool normalAt(const light::Lights & lights, const surface::Surfaces & surfaces, std::uint32_t place, std::uint32_t primitive,
    const glm::vec3 & point, float time, glm::vec3 & out) {  // NOLINT(bugprone-easily-swappable-parameters)
    const light::Light & light = lights.lights[place];
    if (light.shape == light::Shape::Mesh) {
        glm::vec3 corners[3];
        if (!lights.triangleAt(surfaces, place, primitive, time, corners, out)) {
            return false;
        }
    } else if (light::shaped(light)) {
        const light::Pose pose = lights.placement(place, time);
        const glm::vec3 local { pose.toLocal * glm::vec4(point, 1.0F) };
        out = light::cofactor(glm::mat3(pose.toWorld)) * light::emittingNormal(light, local);
    } else {
        return false;
    }
    const float length = glm::length(out);
    if (!(length > 0.0F)) {
        return false;
    }
    out /= length;
    return true;
}

/**
 * The two directions at right angles an end moves along, and what turns a light sample's density
 * by solid angle at the origin into a density by the end's measure. A light with a surface moves
 * across it, and its density is turned by the cosine there over the distance squared. A point
 * moves across the last direction to it, and a direction afar across itself, and neither turns its
 * density. False for a light with no surface where one is needed.
 **/
template <geometry::Traversal T, texture::Texels X>
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the place, the triangle, then the time
MOYA_KERNEL bool measureOf(const Paths<T, X> & paths, std::uint32_t place, std::uint32_t primitive, float held, const Origin & origin, const Chain & chain,
    const End & end, glm::vec3 (&basis)[2], float & turning) {
    if (chain.count == 0U || chain.count > kMostInterfaces) {
        return false;
    }
    const light::Light & light = paths.lights.lights[place];
    glm::vec3 across = end.point;
    turning = 1.0F;
    if (!end.afar && light.shape == light::Shape::Point) {
        across = end.point - chain.vertices[chain.count - 1U].position;
    } else if (!end.afar) {
        if (!normalAt(paths.lights, paths.surfaces, place, primitive, end.point, held, across)) {
            return false;
        }
        const glm::vec3 toPoint = end.point - origin.position;
        const float squared = glm::dot(toPoint, toPoint);
        if (!(squared > 0.0F)) {
            return false;
        }
        turning = std::fabs(glm::dot(across, toPoint)) / (squared * std::sqrt(squared));
    }
    const float length = glm::length(across);
    if (!(length > 0.0F)) {
        return false;
    }
    const surface::Frame frame = surface::Frame::around(across / length);
    basis[0] = frame.tangent;
    basis[1] = frame.bitangent;
    return true;
}

/**
 * Keeps a path's chain once it scatters at a shading point. On a surface that is not a marked
 * caster, a sample that is not singular makes the point the chain's origin, of no casters, and a
 * singular one breaks the chain. On a caster, a sample that refracts through the closure a walk
 * refracts by adds the caster, up to the walk's count of interfaces. The chain keeps its density,
 * whether it is singular and the index the BSDF took beyond it. Any other sample on a caster breaks
 * the chain. Nothing is kept while no walk runs.
 **/
template <typename S>
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the closure drawn, then the outside index
MOYA_KERNEL void chainOn(const Settings & settings, const surface::Surfaces & surfaces, S & state, const geometry::Hit & hit, const surface::ShadingPoint & point,
    const bsdf::Bsdf & scattering, std::uint32_t closure, const glm::vec3 & outgoing, float outside) {
    if (settings.mnee == 0U || surfaces.casters == 0U) {
        return;
    }
    Chained & chained = MOYA_PATH(state, chained);
    if (!surfaces.casts(hit)) {
        if (MOYA_PATH(state, specular) == 0U) {
            chained.origin = originOf(point);
            chained.set = MOYA_PATH(state, linked);
            chained.density = MOYA_PATH(state, density);
            chained.count = 0U;
            chained.rough = 0U;
        } else {
            chained.count = kBroken;
        }
        return;
    }
    if (chained.count == kBroken) {
        return;
    }
    const bool crossed = glm::dot(MOYA_PATH(state, ray).direction, point.geometric) * glm::dot(outgoing, point.geometric) < 0.0F;
    if (!crossed || chained.count >= mostInterfaces(settings) || refractingOf(scattering) != closure) {
        chained.count = kBroken;
        return;
    }
    chained.rough += scattering.closures[closure].singular() ? 0U : 1U;
    if (chained.count == 0U) {
        chained.first = point.position;
    }
    chained.outsides[chained.count] = outside;
    chained.density *= MOYA_PATH(state, density);
    ++chained.count;
}

/** A shadow ray's state that tracks a walk's segments through media as the path would. **/
template <typename S>
MOYA_KERNEL shadow::State trackingOf(const S & state) {
    shadow::State out;
    MOYA_PATH(out, pixel) = MOYA_PATH(state, pixel);
    MOYA_PATH(out, sample) = MOYA_PATH(state, sample);
    MOYA_PATH(out, bounces) = MOYA_PATH(state, bounces);
    MOYA_PATH(out, wavelengths) = MOYA_PATH(state, wavelengths);
    MOYA_PATH(out, chances) = MOYA_PATH(state, chances);
    return out;
}

/**
 * What a walked chain carries from the light to its origin, and the chance that a path drawn by
 * the BSDF at the origin would refract through each of its casters. Each segment lets through
 * what passing() gives, its media and volumes included, and each caster crossed takes or leaves
 * the medium it encloses. A smooth caster lets through what its closure transmits along the
 * walk's direction, and a rough one its closure's value over its own density there, as a sample
 * drawn from it would be weighed. A caster cut out lets through its opacity's share, as a path
 * scatters there. Each caster's event goes in events, in the chain's order: a transmission,
 * singular for a smooth caster and glossy for a rough one, of its closure's label. False where
 * nothing passes.
 **/
template <geometry::Traversal T, texture::Texels X, typename S>
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the light, then the media it starts in
MOYA_KERNEL bool carriedBy(const Paths<T, X> & paths, const light::Light & light, const S & state, const Origin & origin, const Chain & chain, const End & end,
    media::Media entered, spectrum::SampledSpectrum & carried, float & chances, Event * events) {
    if (chain.count == 0U || chain.count > kMostInterfaces) {
        return false;
    }
    const shadow::State tracking = trackingOf(state);
    const float time = MOYA_PATH(state, ray).time;
    const spectrum::SampledWavelengths & wavelengths = MOYA_PATH(state, wavelengths);
    carried = spectrum::SampledSpectrum(1.0F);
    chances = 1.0F;
    for (std::uint32_t i = 0; i < chain.count; ++i) {
        const Vertex & here = chain.vertices[i];
        const glm::vec3 previous = i == 0U ? origin.position : chain.vertices[i - 1U].position;
        const geometry::Ray segment = i == 0U ? leavingOrigin(origin, here.position, false, time) : leavingVertex(chain.vertices[i - 1U], here.position, false, time);
        media::Media reached;
        const Passed passed = passing(paths, light, segment, tracking, entered, &reached);
        if (!(passed.share > 0.0F)) {
            return false;
        }
        carried *= passed.through * passed.share;
        entered = reached;
        glm::vec3 onward = end.point;
        if (i + 1U < chain.count) {
            onward = glm::normalize(chain.vertices[i + 1U].position - here.position);
        } else if (!end.afar) {
            onward = glm::normalize(end.point - here.position);
        }
        const glm::vec3 arriving = glm::normalize(previous - here.position);
        const surface::ShadingPoint at = paths.surfaces.at(here.hit, here.ray);
        const bsdf::Bsdf glass =
            bsdf::atSurface(paths.surfaces, paths.textures, at, paths.table, paths.albedos, wavelengths, arriving, entered.outside(here.key));
        const std::uint32_t refracting = refractingOf(glass);
        if (refracting == kNoClosure) {
            return false;
        }
        const bsdf::Closure & closure = glass.closures[refracting];
        events[i] = scatteredBy(bsdf::Lobe::Transmission, closure.singular(), closure.diffuse(), closure.label);
        if (closure.singular()) {
            const bsdf::Singular through = glass.transmits(refracting, arriving);
            if (!(through.chance > 0.0F)) {
                return false;
            }
            carried *= through.value;
            chances *= (closure.albedo / glass.albedo()) * through.chance;
        } else {
            carried *= glass.carriedBy(refracting, arriving, onward);
        }
        carried *= opacity::opacityAt(paths.surfaces, paths.textures, here.hit, here.ray);
        if (at.material != surface::kNoMaterial && paths.surfaces.materials[at.material].encloses()) {
            entered.cross(media::enclosureOf(paths.surfaces, here.hit, at.material, false, &glass.enclosed), at.front);
        }
        if (carried.black()) {
            return false;
        }
    }
    const Passed passed = passing(paths, light, leavingVertex(chain.vertices[chain.count - 1U], end.point, end.afar, time), tracking, entered);
    carried *= passed.through * passed.share;
    return !carried.black();
}

/**
 * Manifold next event estimation at a shading point: the light a walk finds through the marked
 * casters that stop the shadow ray of the point's light sample, added to the path.
 *
 * The light and its point are drawn by the light sample's own draws, so the walk starts on the
 * line its shadow ray followed. seeded() gives the casters on that line, and walked() moves them
 * until each refracts the walk's direction. A light that lies afar ends the walk at its direction.
 * A marked caster is not a receiver, and a volume light is not walked to.
 *
 * The light found is each part's projected value towards the walk's first direction, times what the
 * chain carries, times what the light sends back along the last direction. It is taken times how
 * the first direction's solid angle changes with the end, over the light's chance and its density
 * by the end's measure. A point's intensity and a distant light's irradiance are found by the walk
 * alone, of a density of one.
 *
 * A light that a path can meet is walked to only through smooth casters. Its light is weighed
 * against each part's own sample through the same casters by the power heuristic. The part's
 * density times the chance of each refraction is weighed against the light's chance and density
 * over the change of solid angle. A light that only a light sample finds is walked to through
 * rough casters too, as smooth ones, and is not weighed. A part is left out where a path drawn by
 * it would end before it reached the light, past the depth limits. Each part's light is gathered
 * after its event and the transmission at each caster of the chain, so a light path expression
 * reads it as the path through the casters that the BSDF would draw.
 **/
template <geometry::Traversal T, texture::Texels X, typename S>
// NOLINTNEXTLINE(readability-function-cognitive-complexity) - a walk, then each part's light
MOYA_KERNEL void caustic(const Paths<T, X> & paths, const geometry::Hit & hit, const surface::ShadingPoint & point, const bsdf::Bsdf & scattering,
    const glm::vec3 & outgoing, S & state) {
    if (paths.settings.mnee == 0U || paths.surfaces.casters == 0U || paths.surfaces.casts(hit) || depthOf(state) >= paths.settings.maxDepth) {
        return;
    }
    const glm::uvec2 pixel = MOYA_PATH(state, pixel);
    const std::uint32_t sample = MOYA_PATH(state, sample);
    const std::uint32_t bounce = MOYA_PATH(state, bounces);
    const float time = MOYA_PATH(state, ray).time;
    const float held = paths.surfaces.held(time);
    const light::Picked picked = pickLight(paths.lights, paths.surfaces, paths.settings, paths.sampler, point, held, state);
    if (!(picked.chance > 0.0F)) {
        return;
    }
    const std::uint32_t place = picked.place;
    const light::Light & chosen = paths.lights.lights[place];
    const bool alone = light::sampledAlone(chosen);
    if (chosen.shape == light::Shape::Volume || (paths.settings.strategy == Strategy::Bsdf && !alone)) {
        return;
    }
    const light::LightSample drawn = drawLight(paths.lights, paths.surfaces, paths.settings, place, picked.primitive, point.position, held,
        paths.sampler.get2D(pixel, sample, bounceDimension(bounce, kLightPoint)), glowDraw(paths.sampler, state));
    if (!drawn.found()) {
        return;
    }
    const End end { .point = afar(chosen) ? drawn.incoming : drawn.point, .afar = afar(chosen) };
    const Origin origin = originOf(point);
    const media::Media & media = MOYA_PATH(state, media);
    media::Media seeding = paths.surfaces.media != 0U ? shadowMedia(paths.surfaces, hit, point, scattering, leavingOrigin(origin, end.point, end.afar, time), media) : media;
    const auto outside = [&paths, &seeding](const geometry::Hit & met, const surface::ShadingPoint & at, bool caster) {
        if (!caster) {
            passesBy(paths.surfaces, paths.textures, seeding, met, at);
            return 0.0F;
        }
        const float beyond = seeding.outside(media::keyOf(met));
        if (at.material != surface::kNoMaterial && paths.surfaces.materials[at.material].encloses()) {
            seeding.cross(media::enclosureOf(paths.surfaces, met, at.material), at.front);
        }
        return beyond;
    };
    Chain chain;
    if (!seeded(paths, chosen, origin, end, time, MOYA_PATH(state, wavelengths), mostInterfaces(paths.settings), outside, chain) ||
        !walked(paths, origin, end, time, chain) || chain.count == 0U || chain.count > kMostInterfaces || !refracts(chain, origin.position, end) ||
        depthOf(state) + chain.count >= paths.settings.maxDepth) {
        return;
    }
    bool rough = false;
    for (std::uint32_t i = 0; i < chain.count; ++i) {
        rough = rough || !chain.vertices[i].smooth;
    }
    if (rough && !alone) {
        return;
    }
    glm::vec3 basis[2];
    float turning = 1.0F;
    if (!measureOf(paths, place, picked.primitive, held, origin, chain, end, basis, turning)) {
        return;
    }
    const float sweep = spread(chain, origin.position, end, basis);
    const float measured = picked.chance * (light::delta(chosen) ? 1.0F : drawn.density * turning);
    if (!(sweep > 0.0F) || !(measured > 0.0F)) {
        return;
    }
    const glm::vec3 first = glm::normalize(chain.vertices[0].position - origin.position);
    const media::Media starting =
        paths.surfaces.media != 0U ? shadowMedia(paths.surfaces, hit, point, scattering, leavingOrigin(origin, chain.vertices[0].position, false, time), media) : media;
    spectrum::SampledSpectrum carried(1.0F);
    float chances = 1.0F;
    Event crossed[kMostInterfaces];
    if (!carriedBy(paths, chosen, state, origin, chain, end, starting, carried, chances, crossed)) {
        return;
    }
    const Vertex & last = chain.vertices[chain.count - 1U];
    light::LightSample toward = drawn;
    toward.incoming = end.afar ? end.point : glm::normalize(end.point - last.position);
    const spectrum::SampledSpectrum emitted = chosen.shaded
        ? shadedFrom(paths, place, picked.primitive, time, last.position, toward, MOYA_PATH(state, wavelengths))
        : arrivingFrom(paths.lights, paths.surfaces, paths.textures, paths.volumes, paths.table, place, held, last.position, toward, MOYA_PATH(state, wavelengths));
    // a point sends its intensity over the distance squared, which the walk's spread replaces
    const glm::vec3 lastStretch = end.point - last.position;
    const float unspread = chosen.shape == light::Shape::Point ? glm::dot(lastStretch, lastStretch) : 1.0F;
    const spectrum::SampledSpectrum found = carried * emitted * (unspread * sweep / measured);
    if (found.black()) {
        return;
    }
    const bool weighed = paths.settings.strategy == Strategy::Mis && !alone;
    const float density = measured / sweep;
    const std::uint32_t transmissions = MOYA_PATH(state, transmissionBounces);
    const spectrum::SampledSpectrum & throughput = MOYA_PATH(state, throughput);
    for (std::uint32_t i = 0; i < scattering.count && i < bsdf::kMostClosures; ++i) {
        const bsdf::Bsdf::Part part = scattering.part(i, outgoing, first);
        const std::uint32_t through = transmissions + (part.lobe == bsdf::Lobe::Transmission ? 1U : 0U) + chain.count;
        if (part.projected.black() || !within(paths.settings, part.lobe, state) || through > paths.settings.transmissionDepth) {
            continue;
        }
        const float weight = weighed ? powerHeuristic(density, part.density * chances) : 1.0F;
        const spectrum::SampledSpectrum lit = throughput * part.projected * found * weight;
        MOYA_PATH(state, radiance) += lit;
        gathered(paths, state, scatteredBy(part.lobe, false, part.diffuse, part.label), crossed, chain.count, litBy(chosen), lit);
    }
}

/**
 * The share of a light a path met after refracting through marked casters that it keeps against
 * manifold next event estimation, given the share it would carry without it. A path keeps all of it
 * unless it met the light by a singular sample, through a chain of smooth casters. The light must
 * be one a walk weighs against the BSDF, and the origin's set of linked lights must hold it. The
 * walk the origin's light sample would make to the point met, or along the direction to a light
 * afar, is then made from the same origin, by the outside indices the path kept. It must find the
 * path's chain, through smooth casters alone. Its first caster must lie within kSameFirst of the
 * path's, as a share of the path's distance from the origin to it. The share is then weighed by the
 * power heuristic, as caustic() weighs it. The chain's density is weighed against the walk's
 * light's chance and density over the change of solid angle. towards is the direction the path met
 * the light along, and time the time it met it at, held to the shutter. While light samples alone
 * find lights, the walk's light is the whole of it, and a path that the walk finds keeps none.
 **/
template <geometry::Traversal T, texture::Texels X, typename S>
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the light, the triangle, then the time
MOYA_KERNEL float walkedShare(const Paths<T, X> & paths, const S & state, std::uint32_t place, std::uint32_t primitive, float time, const glm::vec3 & met,
    const glm::vec3 & towards, float share) {  // NOLINT(bugprone-easily-swappable-parameters)
    const Chained & chained = MOYA_PATH(state, chained);
    if (!(share > 0.0F) || paths.settings.mnee == 0U || paths.settings.strategy == Strategy::Bsdf || MOYA_PATH(state, specular) == 0U || chained.count == 0U ||
        chained.count == kBroken || chained.rough != 0U) {
        return share;
    }
    const light::Light & light = paths.lights.lights[place];
    if (light.shape == light::Shape::Volume || light::sampledAlone(light) || !paths.lights.links.lights(chained.set, place)) {
        return share;
    }
    const End end { .point = afar(light) ? glm::normalize(towards) : met, .afar = afar(light) };
    std::uint32_t seen = 0;
    const auto outside = [&chained, &seen](const geometry::Hit & /*met*/, const surface::ShadingPoint & /*at*/, bool caster) {
        if (!caster || seen >= chained.count) {
            return 0.0F;
        }
        return chained.outsides[seen++];
    };
    // the walk runs at the time of the path's rays, as the origin's walk did
    const float traced = MOYA_PATH(state, ray).time;
    Chain chain;
    if (!seeded(paths, light, chained.origin, end, traced, MOYA_PATH(state, wavelengths), mostInterfaces(paths.settings), outside, chain) ||
        chain.count != chained.count || chain.count > kMostInterfaces || !walked(paths, chained.origin, end, traced, chain) || !refracts(chain, chained.origin.position, end)) {
        return share;
    }
    for (std::uint32_t i = 0; i < chain.count; ++i) {
        if (!chain.vertices[i].smooth) {
            return share;
        }
    }
    const float reach = glm::length(chained.first - chained.origin.position);
    if (!(glm::length(chain.vertices[0].position - chained.first) <= kSameFirst * reach)) {
        return share;
    }
    glm::vec3 basis[2];
    float turning = 1.0F;
    if (!measureOf(paths, place, primitive, time, chained.origin, chain, end, basis, turning)) {
        return share;
    }
    const float sweep = spread(chain, chained.origin.position, end, basis);
    if (!(sweep > 0.0F)) {
        return share;
    }
    const glm::vec3 & from = chained.origin.position;
    const float measured = pickChance(paths.lights, paths.surfaces, paths.settings, chained.set, place, primitive, from, chained.origin.normal, time) *
        lightDensity(paths.lights, paths.surfaces, place, primitive, from, end.afar ? from + end.point : end.point, time) * turning;
    if (paths.settings.strategy == Strategy::Light) {
        return measured > 0.0F ? 0.0F : share;
    }
    return share * powerHeuristic(chained.density, measured / sweep);
}

};  // namespace v3d::moya::kernel::integrate::manifold
