/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/bsdf/AtSurface.h>
#include <moya/libmoya/kernel/bsdf/Bsdf.h>
#include <moya/libmoya/kernel/bsdf/Closure.h>
#include <moya/libmoya/kernel/bsdf/Model.h>
#include <moya/libmoya/kernel/geometry/Hit.h>
#include <moya/libmoya/kernel/geometry/Offset.h>
#include <moya/libmoya/kernel/geometry/Ray.h>
#include <moya/libmoya/kernel/geometry/Traversal.h>
#include <moya/libmoya/kernel/integrate/Inputs.h>
#include <moya/libmoya/kernel/integrate/manifold/Chain.h>
#include <moya/libmoya/kernel/integrate/manifold/Chained.h>
#include <moya/libmoya/kernel/integrate/manifold/End.h>
#include <moya/libmoya/kernel/integrate/manifold/Origin.h>
#include <moya/libmoya/kernel/integrate/manifold/Row.h>
#include <moya/libmoya/kernel/integrate/manifold/Vertex.h>
#include <moya/libmoya/kernel/integrate/media/Media.h>
#include <moya/libmoya/kernel/integrate/PathState.h>
#include <moya/libmoya/kernel/integrate/Settings.h>
#include <moya/libmoya/kernel/light/Light.h>
#include <moya/libmoya/kernel/light/Lights.h>
#include <moya/libmoya/kernel/Qualifiers.h>
#include <moya/libmoya/kernel/spectrum/Wavelengths.h>
#include <moya/libmoya/kernel/surface/Derivatives.h>
#include <moya/libmoya/kernel/surface/ShadingPoint.h>
#include <moya/libmoya/kernel/surface/Surfaces.h>
#include <moya/libmoya/kernel/texture/Texels.h>

#include <cmath>
#include <cstdint>
#include <limits>

#include <glm/geometric.hpp>
#include <glm/mat2x2.hpp>
#include <glm/matrix.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::moya::kernel::integrate::manifold {

/** The place of a BSDF's closure where it has none that a walk refracts through. **/
inline constexpr std::uint32_t kNoClosure = std::numeric_limits<std::uint32_t>::max();

/**
 * The size of each interface's constraint below which a walk has found its chain: the sine of the
 * angle between the half vector and the shading normal.
 **/
inline constexpr float kSolved = 1.0e-4F;

/** The least share of a Newton step a walk tries before it gives up. **/
inline constexpr float kLeastStep = 1.0F / 1024.0F;

/**
 * The farthest a Newton step moves an interface, as a share of its distance from the point before
 * it on the chain.
 **/
inline constexpr float kFarthestStep = 0.25F;

/**
 * The least determinant of a 2 by 2 block a walk inverts, over the square of the sum of the
 * block's entries' sizes.
 **/
inline constexpr float kLeastDeterminant = 1.0e-7F;

/**
 * How near a walk's first interface lies to a path's, as a share of the path's distance from its
 * origin to it, for the walk to have found the path's chain.
 **/
inline constexpr float kSameFirst = 1.0e-3F;

/** The point a shading point gives a walk to start from. **/
MOYA_KERNEL inline Origin originOf(const surface::ShadingPoint & point) {
    return Origin { .position = point.position, .leave = point.leave, .geometric = point.geometric, .normal = point.shading };
}

/**
 * The place of the closure a walk refracts through: a BSDF's first dielectric that bends light
 * into a medium. It is not thin, does not walk a subsurface, does not disperse and is not a coat.
 **/
MOYA_KERNEL inline std::uint32_t refractingOf(const bsdf::Bsdf & scattering) {
    for (std::uint32_t i = 0; i < scattering.count && i < bsdf::kMostClosures; ++i) {
        const bsdf::Closure & closure = scattering.closures[i];
        if (closure.model == bsdf::Model::Dielectric && !closure.thin && !closure.walks && !closure.coated && !closure.dispersive() &&
            closure.ior > 1.0F + bsdf::kLeastBend && !closure.weight.black()) {
            return i;
        }
    }
    return kNoClosure;
}

/** The interfaces a walk may cross: the options' count, held to the most a chain holds. **/
MOYA_KERNEL inline std::uint32_t mostInterfaces(const Settings & settings) {
    return settings.mneeInterfaces < kMostInterfaces ? settings.mneeInterfaces : kMostInterfaces;
}

/**
 * Whether a light sample taken on a marked caster leaves to the walks what the caster's refracting
 * closure sends through the surface towards the light at a place. It does for a light that only a
 * light sample finds, linked to the chain's origin. The path's chain must be unbroken, and the
 * walk must be able to cross one more interface. The origin's walk to that light holds every chain
 * of refractions through casters. A light sample through the last of them would count it twice.
 **/
template <typename S>
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - settings, surfaces, then lights
MOYA_KERNEL bool walkedTo(const Settings & settings, const surface::Surfaces & surfaces, const light::Lights & lights, const S & state,
    const geometry::Hit & hit, std::uint32_t place) {
    if (settings.mnee == 0U || surfaces.casters == 0U || !surfaces.casts(hit)) {
        return false;
    }
    const Chained & chained = MOYA_PATH(state, chained);
    const light::Light & light = lights.lights[place];
    return chained.count != kBroken && chained.count < mostInterfaces(settings) && light::sampledAlone(light) && light.shape != light::Shape::Volume &&
        lights.links.lights(chained.set, place);
}

/**
 * The ray a walk leaves its origin by towards a point, or along a direction afar. It starts as a
 * path's ray leaving the point does, and reaches up to the point, short by kShadowShort, or on
 * past it when past is true.
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the direction, then how far it reaches
MOYA_KERNEL inline geometry::Ray leavingOrigin(const Origin & origin, const glm::vec3 & towards, bool afar, float time, bool past = false) {
    const glm::vec3 direction = afar ? towards : towards - origin.position;
    const bool outward = glm::dot(direction, origin.geometric) > 0.0F;
    geometry::Ray out;
    out.origin = geometry::offsetStart(outward ? origin.leave : origin.position, outward ? origin.geometric : -origin.geometric);
    out.direction = afar ? towards : towards - out.origin;
    out.start = 0.0F;
    out.end = afar || past ? std::numeric_limits<float>::infinity() : 1.0F - kShadowShort;
    out.time = time;
    out.kind = geometry::kShadowRay;
    return out;
}

/**
 * The ray that leaves an interface towards a point, or along a direction afar, off the side of
 * its surface it leaves by. It reaches up to the point, short by kShadowShort, or on past it when
 * past is true.
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the direction, then how far it reaches
MOYA_KERNEL inline geometry::Ray leavingVertex(const Vertex & from, const glm::vec3 & towards, bool afar, float time, bool past = false) {
    const glm::vec3 direction = afar ? towards : towards - from.position;
    const glm::vec3 side = glm::dot(direction, from.geometric) > 0.0F ? from.geometric : -from.geometric;
    geometry::Ray out;
    out.origin = geometry::offsetStart(from.position, side);
    out.direction = afar ? towards : towards - out.origin;
    out.start = 0.0F;
    out.end = afar || past ? std::numeric_limits<float>::infinity() : 1.0F - kShadowShort;
    out.time = time;
    out.kind = geometry::kShadowRay;
    return out;
}

/**
 * An interface where a ray met a surface: where it lies, its normals and their derivatives. False
 * where the surface has no derivatives, as on a curve.
 **/
MOYA_KERNEL inline bool placed(const surface::Surfaces & surfaces, const geometry::Hit & hit, const geometry::Ray & ray, Vertex & out) {
    const surface::ShadingPoint point = surfaces.at(hit, ray);
    if (!point.found() || !surfaces.derivatives(point, out.derivatives)) {
        return false;
    }
    out.ray = ray;
    out.hit = hit;
    out.position = point.position;
    out.geometric = point.geometric;
    out.shading = point.shading;
    out.key = media::keyOf(hit);
    return true;
}

/**
 * The chain a walk starts from: each marked caster that the line from the origin to the end meets,
 * whose shadow it casts for the light. Every other surface on the line is passed. Each caster's
 * ratio is that of the closure refractingOf() finds at the point, as the BSDF there gives it for
 * light leaving back along the line. outside(hit, point, caster) is told of every surface the line
 * meets, in order. For a caster it gives the index of refraction the BSDF takes beyond it, or a
 * value that is not more than zero to give up. False when the line meets no
 * caster, more than most, or one it cannot refract through.
 **/
template <geometry::Traversal T, texture::Texels X, typename O>
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the origin, then the end
MOYA_KERNEL bool seeded(const Paths<T, X> & paths, const light::Light & light, const Origin & origin, const End & end, float time,
    const spectrum::SampledWavelengths & wavelengths, std::uint32_t most, const O & outside, Chain & out) {
    out.count = 0;
    geometry::Ray ray = leavingOrigin(origin, end.point, end.afar, time);
    const geometry::EveryHit every;
    for (std::uint32_t passed = 0; passed < kMostPassed; ++passed) {
        const geometry::Hit hit = paths.traversal.nearest(ray, every);
        if (!hit.found()) {
            break;
        }
        const surface::ShadingPoint point = paths.surfaces.at(hit, ray);
        const bool caster = point.found() && paths.surfaces.casts(hit) && paths.lights.links.casts(light, hit);
        const float beyond = outside(hit, point, caster);
        if (caster) {
            if (out.count >= most || !(beyond > 0.0F)) {
                return false;
            }
            Vertex & vertex = out.vertices[out.count];
            if (!placed(paths.surfaces, hit, ray, vertex)) {
                return false;
            }
            const glm::vec3 outgoing = -glm::normalize(ray.direction);
            const bsdf::Bsdf scattering = bsdf::atSurface(paths.surfaces, paths.textures, point, paths.table, paths.albedos, wavelengths, outgoing, beyond);
            const std::uint32_t place = refractingOf(scattering);
            if (place == kNoClosure) {
                return false;
            }
            const bsdf::Closure & closure = scattering.closures[place];
            // a flipped closure's ratio is of its frame turned over
            vertex.ratio = closure.flipped ? 1.0F / closure.ior : closure.ior;
            vertex.smooth = closure.singular();
            ++out.count;
        }
        ray.start = std::fmax(hit.distance * (1.0F + kShadowShort), hit.distance + std::numeric_limits<float>::min());
    }
    return out.count != 0U;
}

/**
 * The constraint of the interface at a place of a chain, between the origin and the end, with its
 * derivatives. basis are the two directions the end moves along for ending. False where two of
 * the points coincide, or the half vector vanishes.
 **/
// NOLINTNEXTLINE(readability-function-cognitive-complexity) - one formula, written out term by term
MOYA_KERNEL inline bool rowAt(const Chain & chain, std::uint32_t place, const glm::vec3 & from, const End & end, const glm::vec3 (&basis)[2], Row & out) {
    const Vertex & here = chain.vertices[place];
    const bool last = place + 1U == chain.count;
    const bool afar = last && end.afar;
    const glm::vec3 previous = place == 0U ? from : chain.vertices[place - 1U].position;
    const glm::vec3 back = previous - here.position;
    const float backLength = glm::length(back);
    if (!(backLength > 0.0F)) {
        return false;
    }
    const glm::vec3 in = back / backLength;
    glm::vec3 onward = end.point;
    float onwardLength = 1.0F;
    if (!afar) {
        const glm::vec3 forward = (last ? end.point : chain.vertices[place + 1U].position) - here.position;
        onwardLength = glm::length(forward);
        if (!(onwardLength > 0.0F)) {
            return false;
        }
        onward = forward / onwardLength;
    }
    // the index on the onward side over the index on the side the walk arrives from
    const float eta = glm::dot(in, here.geometric) > 0.0F ? here.ratio : 1.0F / here.ratio;
    const glm::vec3 sum = in + (eta * onward);
    const float size = glm::length(sum);
    if (!(size > 0.0F)) {
        return false;
    }
    const glm::vec3 half = sum / size;
    const glm::vec3 & normal = here.shading;
    const glm::vec3 & alongU = here.derivatives.alongU;
    const glm::vec3 & alongV = here.derivatives.alongV;
    const auto project = [&alongU, &alongV](const glm::vec3 & vector) { return glm::vec2 { glm::dot(alongU, vector), glm::dot(alongV, vector) }; };
    const auto across = [&normal](const glm::vec3 & vector) { return vector - (normal * glm::dot(normal, vector)); };
    // how the constraint moves as the unnormalised half vector does
    const auto through = [&](const glm::vec3 & moved) {
        const glm::vec3 turned = (moved - (half * glm::dot(half, moved))) / size;
        return project(across(turned));
    };
    // how the arriving and the onward directions move as a point moves
    const auto arriving = [&in, backLength](const glm::vec3 & move) { return (move - (in * glm::dot(in, move))) / backLength; };
    const auto leaving = [&onward, onwardLength, eta, afar](const glm::vec3 & move) {
        return afar ? glm::vec3 { 0.0F } : (move - (onward * glm::dot(onward, move))) * (eta / onwardLength);
    };
    // how the constraint moves as the shading normal does
    const auto bending = [&](const glm::vec3 & change) { return project(-(normal * glm::dot(half, change)) - (change * glm::dot(half, normal))); };
    out.value = project(across(half));
    out.own = glm::mat2(through(-arriving(alongU) - leaving(alongU)) + bending(here.derivatives.normalU),
        through(-arriving(alongV) - leaving(alongV)) + bending(here.derivatives.normalV));
    out.before = glm::mat2(0.0F);
    if (place > 0U) {
        const surface::Derivatives & prior = chain.vertices[place - 1U].derivatives;
        out.before = glm::mat2(through(arriving(prior.alongU)), through(arriving(prior.alongV)));
    }
    out.after = glm::mat2(0.0F);
    out.ending = glm::mat2(0.0F);
    if (!last) {
        const surface::Derivatives & next = chain.vertices[place + 1U].derivatives;
        out.after = glm::mat2(through(leaving(next.alongU)), through(leaving(next.alongV)));
    } else if (afar) {
        // the basis lies across the direction, so moving it turns the direction by itself
        out.ending = glm::mat2(through(basis[0] * eta), through(basis[1] * eta));
    } else {
        out.ending = glm::mat2(through(leaving(basis[0])), through(leaving(basis[1])));
    }
    return true;
}

/** Whether a 2 by 2 block is far enough from singular to invert. **/
MOYA_KERNEL inline bool invertible(const glm::mat2 & block) {
    const float scale = std::fabs(block[0][0]) + std::fabs(block[0][1]) + std::fabs(block[1][0]) + std::fabs(block[1][1]);
    return std::fabs(glm::determinant(block)) > kLeastDeterminant * scale * scale;
}

/**
 * Solves the block tridiagonal system the rows make, in place: each right-hand side becomes the
 * move of its interface. R is a glm::vec2 for one right-hand side, or a glm::mat2 for two. False
 * where a block cannot be inverted.
 **/
template <typename R>
MOYA_KERNEL bool solved(const Row * rows, std::uint32_t count, R * sides) {
    glm::mat2 diagonal[kMostInterfaces];
    diagonal[0] = rows[0].own;
    for (std::uint32_t i = 1; i < count; ++i) {
        if (!invertible(diagonal[i - 1U])) {
            return false;
        }
        const glm::mat2 factor = rows[i].before * glm::inverse(diagonal[i - 1U]);
        diagonal[i] = rows[i].own - (factor * rows[i - 1U].after);
        sides[i] = sides[i] - (factor * sides[i - 1U]);
    }
    if (!invertible(diagonal[count - 1U])) {
        return false;
    }
    sides[count - 1U] = glm::inverse(diagonal[count - 1U]) * sides[count - 1U];
    for (std::uint32_t i = count - 1U; i > 0U; --i) {
        sides[i - 1U] = glm::inverse(diagonal[i - 1U]) * (sides[i - 1U] - (rows[i - 1U].after * sides[i]));
    }
    return true;
}

/**
 * Moves each interface of a chain by a share of its step across its surface. The surface is found
 * again where a ray from the interface before, or the origin, towards the moved point first meets
 * anything. False when that ray meets nothing or another surface.
 **/
template <geometry::Traversal T, texture::Texels X>
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the steps, then their share
MOYA_KERNEL bool projected(const Paths<T, X> & paths, const Origin & origin, float time, const Chain & chain, const glm::vec2 * steps, float share, Chain & out) {
    const geometry::EveryHit every;
    for (std::uint32_t i = 0; i < chain.count; ++i) {
        const Vertex & was = chain.vertices[i];
        const glm::vec3 target = was.position + (share * ((was.derivatives.alongU * steps[i].x) + (was.derivatives.alongV * steps[i].y)));
        const geometry::Ray ray = i == 0U ? leavingOrigin(origin, target, false, time, true) : leavingVertex(out.vertices[i - 1U], target, false, time, true);
        const geometry::Hit hit = paths.traversal.nearest(ray, every);
        if (!hit.found() || media::keyOf(hit) != was.key) {
            return false;
        }
        Vertex & moved = out.vertices[i];
        if (!placed(paths.surfaces, hit, ray, moved)) {
            return false;
        }
        moved.ratio = was.ratio;
        moved.smooth = was.smooth;
    }
    out.count = chain.count;
    return true;
}

/**
 * The size of a chain's constraints: the sum of the squares of every interface's, or a negative
 * number where a row cannot be made. The largest of any one interface's two values is kept too.
 **/
MOYA_KERNEL inline float residualOf(const Chain & chain, const glm::vec3 & from, const End & end, Row * rows, float & largest) {
    const glm::vec3 unused[2] { glm::vec3 { 0.0F }, glm::vec3 { 0.0F } };
    float sum = 0.0F;
    largest = 0.0F;
    for (std::uint32_t i = 0; i < chain.count; ++i) {
        if (!rowAt(chain, i, from, end, unused, rows[i])) {
            return -1.0F;
        }
        sum += glm::dot(rows[i].value, rows[i].value);
        largest = std::fmax(largest, std::fmax(std::fabs(rows[i].value.x), std::fabs(rows[i].value.y)));
    }
    return sum;
}

/**
 * The Newton step of a chain from its rows: the solution of the constraints' linear system,
 * shortened so that no interface moves farther than kFarthestStep of its distance from the point
 * before it. False where the system cannot be solved.
 **/
MOYA_KERNEL inline bool stepOf(const Chain & chain, const glm::vec3 & from, const Row * rows, glm::vec2 * steps) {
    for (std::uint32_t i = 0; i < chain.count; ++i) {
        steps[i] = -rows[i].value;
    }
    if (!solved(rows, chain.count, steps)) {
        return false;
    }
    // a step from far away is held to a region the linear system describes
    float held = 1.0F;
    for (std::uint32_t i = 0; i < chain.count; ++i) {
        const Vertex & vertex = chain.vertices[i];
        const glm::vec3 previous = i == 0U ? from : chain.vertices[i - 1U].position;
        const float length = glm::length((vertex.derivatives.alongU * steps[i].x) + (vertex.derivatives.alongV * steps[i].y));
        const float farthest = kFarthestStep * glm::length(vertex.position - previous);
        held = length > farthest ? std::fmin(held, farthest / length) : held;
    }
    for (std::uint32_t i = 0; i < chain.count; ++i) {
        steps[i] *= held;
    }
    return true;
}

/**
 * Walks a chain across its surfaces by Newton's method until each interface refracts the
 * direction from the one before into the direction to the one after, as the constraint says.
 * Each step moves every interface by stepOf(). A step is kept where its moved points are found on
 * their own surfaces and its constraints are smaller than the chain's, and is otherwise halved
 * and tried again. A step that is kept lets the next be twice as long, up to a whole one. The
 * walk takes at most the settings' steps, each try counted. False when it does not reach the
 * constraint's tolerance.
 **/
template <geometry::Traversal T, texture::Texels X>
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the origin, then the end
MOYA_KERNEL bool walked(const Paths<T, X> & paths, const Origin & origin, const End & end, float time, Chain & chain) {
    Row rows[kMostInterfaces];
    Row tried[kMostInterfaces];
    glm::vec2 steps[kMostInterfaces];
    float largest = 0.0F;
    float residual = residualOf(chain, origin.position, end, rows, largest);
    float share = 1.0F;
    bool solving = true;
    Chain moved;
    for (std::uint32_t iteration = 0; iteration <= paths.settings.mneeIterations; ++iteration) {
        if (residual < 0.0F) {
            return false;
        }
        if (largest < kSolved) {
            return true;
        }
        if (solving && (iteration == paths.settings.mneeIterations || !stepOf(chain, origin.position, rows, steps))) {
            return false;
        }
        solving = false;
        float movedLargest = 0.0F;
        const float movedResidual = projected(paths, origin, time, chain, steps, share, moved) ? residualOf(moved, origin.position, end, tried, movedLargest) : -1.0F;
        if (movedResidual >= 0.0F && movedResidual < residual) {
            for (std::uint32_t i = 0; i < chain.count; ++i) {
                chain.vertices[i] = moved.vertices[i];
                rows[i] = tried[i];
            }
            residual = movedResidual;
            largest = movedLargest;
            share = std::fmin(1.0F, 2.0F * share);
            solving = true;
        } else {
            share *= 0.5F;
            if (share < kLeastStep) {
                return false;
            }
        }
    }
    return false;
}

/** Whether every interface of a walked chain has its two directions on either side of it. **/
MOYA_KERNEL inline bool refracts(const Chain & chain, const glm::vec3 & from, const End & end) {
    for (std::uint32_t i = 0; i < chain.count; ++i) {
        const Vertex & here = chain.vertices[i];
        const glm::vec3 previous = i == 0U ? from : chain.vertices[i - 1U].position;
        glm::vec3 onward = end.point;
        if (i + 1U < chain.count) {
            onward = chain.vertices[i + 1U].position - here.position;
        } else if (!end.afar) {
            onward = end.point - here.position;
        }
        if (!(glm::dot(previous - here.position, here.geometric) * glm::dot(onward, here.geometric) < 0.0F)) {
            return false;
        }
    }
    return true;
}

/**
 * How the solid angle of the walk's first direction at its origin changes as the end moves. The
 * constraints carry the end's move back along the chain, and the first interface sweeps an area for
 * each unit of the end's measure. That area is taken times the first interface's cosine towards the
 * origin, over its distance squared. basis are the two directions at right angles the end moves
 * along, across a light's surface, across the last direction to a point, or across the direction
 * afar. Zero where the system cannot be solved.
 **/
MOYA_KERNEL inline float spread(const Chain & chain, const glm::vec3 & from, const End & end, const glm::vec3 (&basis)[2]) {
    if (chain.count == 0U || chain.count > kMostInterfaces) {
        return 0.0F;
    }
    Row rows[kMostInterfaces];
    glm::mat2 moves[kMostInterfaces];
    for (std::uint32_t i = 0; i < chain.count; ++i) {
        if (!rowAt(chain, i, from, end, basis, rows[i])) {
            return 0.0F;
        }
        moves[i] = glm::mat2(0.0F);
    }
    moves[chain.count - 1U] = -rows[chain.count - 1U].ending;
    if (!solved(rows, chain.count, moves)) {
        return 0.0F;
    }
    const Vertex & first = chain.vertices[0];
    const glm::vec3 back = from - first.position;
    const float squared = glm::dot(back, back);
    if (!(squared > 0.0F)) {
        return 0.0F;
    }
    const float cosine = std::fabs(glm::dot(back, first.geometric)) / std::sqrt(squared);
    return std::fabs(glm::determinant(moves[0])) * cosine / squared;
}

};  // namespace v3d::moya::kernel::integrate::manifold
