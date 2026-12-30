/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/bsdf/Lobe.h>
#include <moya/libmoya/kernel/geometry/Cone.h>
#include <moya/libmoya/kernel/geometry/Hit.h>
#include <moya/libmoya/kernel/geometry/Ray.h>
#include <moya/libmoya/kernel/guide/Vertices.h>
#include <moya/libmoya/kernel/integrate/manifold/Chained.h>
#include <moya/libmoya/kernel/integrate/media/Media.h>
#include <moya/libmoya/kernel/integrate/Settings.h>
#include <moya/libmoya/kernel/Qualifiers.h>
#include <moya/libmoya/kernel/spectrum/Spectrum.h>
#include <moya/libmoya/kernel/spectrum/Wavelengths.h>

#include <cstdint>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::moya::kernel::integrate {

/**
 * What a path has seen. A camera ray goes on past blended surfaces, and each is the sample's first
 * hit with a chance of what it hides, so a surface that hides nothing is the first hit of none.
 **/
enum class Seen : std::uint8_t {
    /** It has gone on past none. **/
    Nothing,

    /** It has gone on past one or more, and none is the sample's first hit. **/
    Past,

    /** One it went on past is the sample's first hit, so what it meets later is not. **/
    Recorded,

    /**
     * The path has scattered from a diffuse closure or entered a subsurface, so it sees no surface
     * that lights nothing. This one is kept to the path's end.
     **/
    Diffused
};

};  // namespace v3d::moya::kernel::integrate

/**
 * The fields of a path's state, declared once as a type and a name each. Every device lays the
 * state out from this list: the CPU as one structure per path, and a GPU as one array per field.
 * Stage code reaches a field through MOYA_PATH, which each layout defines, so it reads either.
 *
 * - pixel and sample name the camera sample the path is for.
 * - ray is the ray the path traces next, and cone how wide the area its camera sample covers is
 *   along that ray. hit is where that ray met the scene, which the stage after intersect reads.
 * - throughput is what the path carries back to the camera from where it is.
 * - radiance is the light it has gathered so far.
 * - wavelengths are the four it carries, and weight is its pixel filter's weight.
 * - bounces counts its bounces, and each kind's count is kept apart for its depth limit. A
 *   scattering event in a medium is a volume bounce. subsurfaceBounces counts the events of walks
 *   below surfaces, which bounces counts too, so each event draws numbers of its own. A depth
 *   limit other than the walk's reads bounces less subsurfaceBounces.
 * - chances are the densities with which the path so far would have been tracked through media at
 *   each of its wavelengths, over a common scale, with an average of one. A dispersive surface
 *   rescales them as a medium does, by its wavelengths' densities for the direction it drew, and
 *   a wavelength whose chance is zero has ended. A path that crosses no medium and no dispersive
 *   surface keeps them at one. lightChances are the densities with which a light sample's shadow
 *   ray would have tracked the path through volumes since its last scattering, at each
 *   wavelength, starting from the chances there, with an average of one.
 * - density is the last BSDF or phase function sample's, which multiple importance sampling
 *   weighs a light by, times the chance the path then passed the media along its way. That chance
 *   is over the chance a shadow ray would have passed the volumes among them the same way. from and
 *   normal are the point that sample was drawn at and its shading normal, which is zero in a
 *   medium.
 *   linked is that shading point's set of linked lights. specular is one when that sample was
 *   specular, so no light sample could have drawn its direction.
 * - coverage is one once its camera ray meets anything, and one less the mean of its throughput
 *   when it leaves the scene meeting nothing, which the beauty's alpha adds. A holdout the camera
 *   ray meets cuts its share from it.
 * - featured is one once the path has given a denoiser its albedo and normal, or can no longer.
 * - expression is the state of the render's light path expressions' automaton after the path's
 *   events so far.
 * - media are the closed surfaces the path is inside.
 * - passes counts the surfaces the path has passed by, and collisions the draws tracking through
 *   media has made. The parts of one figure count as one.
 * - within is zero but while the path passes the parts of a figure, when it is the farthest place
 *   along ray at which it has passed one. hit is the part it passed last until ray is traced again.
 * - seen says whether a blended surface the camera ray goes on past is the sample's first hit, and
 *   whether the path sees surfaces that light nothing, as Seen says.
 * - chained is what the path keeps of the casters it has refracted through since it last
 *   scattered from a surface, which multiple importance sampling weighs a manifold walk's light by.
 * - slot is the path's place among the paths a device holds at once, where a device that adds a
 *   pass's samples once their paths end keeps what the path records until then. The CPU adds each
 *   sample as its path ends, and leaves it zero.
 **/
#define MOYA_PATH_FIELDS(FIELD)                                \
    FIELD(glm::uvec2, pixel)                                   \
    FIELD(std::uint32_t, sample)                               \
    FIELD(::v3d::moya::kernel::geometry::Ray, ray)             \
    FIELD(::v3d::moya::kernel::geometry::Cone, cone)           \
    FIELD(::v3d::moya::kernel::geometry::Hit, hit)             \
    FIELD(::v3d::moya::kernel::spectrum::SampledSpectrum, throughput) \
    FIELD(::v3d::moya::kernel::spectrum::SampledSpectrum, radiance)   \
    FIELD(::v3d::moya::kernel::spectrum::SampledWavelengths, wavelengths) \
    FIELD(float, weight)                                       \
    FIELD(std::uint32_t, bounces)                              \
    FIELD(std::uint32_t, diffuseBounces)                       \
    FIELD(std::uint32_t, glossyBounces)                        \
    FIELD(std::uint32_t, specularBounces)                      \
    FIELD(std::uint32_t, transmissionBounces)                  \
    FIELD(std::uint32_t, volumeBounces)                        \
    FIELD(std::uint32_t, subsurfaceBounces)                    \
    FIELD(::v3d::moya::kernel::spectrum::SampledSpectrum, chances)    \
    FIELD(::v3d::moya::kernel::spectrum::SampledSpectrum, lightChances) \
    FIELD(float, density)                                      \
    FIELD(glm::vec3, from)                                     \
    FIELD(glm::vec3, normal)                                   \
    FIELD(std::uint32_t, linked)                               \
    FIELD(std::uint32_t, specular)                             \
    FIELD(float, coverage)                                     \
    FIELD(std::uint32_t, featured)                             \
    FIELD(std::uint32_t, expression)                           \
    FIELD(::v3d::moya::kernel::integrate::media::Media, media) \
    FIELD(std::uint32_t, passes)                               \
    FIELD(float, within)                                       \
    FIELD(::v3d::moya::kernel::integrate::Seen, seen)          \
    FIELD(std::uint32_t, collisions)                           \
    FIELD(::v3d::moya::kernel::integrate::manifold::Chained, chained) \
    FIELD(std::uint32_t, slot)

namespace v3d::moya::kernel::integrate {

/**
 * A path's state as the CPU lays it out: one structure, on the thread that runs the path. Beside
 * the fields, it holds the points the path scattered from that the guiding field trains on, which
 * verticesOf() reaches.
 **/
struct PathState {
#define MOYA_PATH_MEMBER(type, name) type name {};
    MOYA_PATH_FIELDS(MOYA_PATH_MEMBER)
#undef MOYA_PATH_MEMBER
    guide::Vertices vertices;
};

/**
 * The points a path scattered from that the guiding field trains on. Each device's layout gives
 * its own, and stage code reaches them through this function, which reads either.
 **/
MOYA_KERNEL inline guide::Vertices & verticesOf(PathState & state) {
    return state.vertices;
}

};  // namespace v3d::moya::kernel::integrate

/** A field of a path's state, in the CPU's layout. **/
#define MOYA_PATH(state, field) ((state).field)

namespace v3d::moya::kernel::integrate {

/** The bounces a path's depth limits count: all of them but its walks' events. **/
template <typename S>
MOYA_KERNEL std::uint32_t depthOf(const S & state) {
    return MOYA_PATH(state, bounces) - MOYA_PATH(state, subsurfaceBounces);
}

/**
 * Whether a path sees what a surface that lights nothing emits: until it scatters from a diffuse
 * closure, below a surface or in a medium. A path that only reflects or transmits, however rough
 * the closures, still carries a picture of what it meets.
 **/
template <typename S>
MOYA_KERNEL bool sees(const S & state) {
    return MOYA_PATH(state, seen) != Seen::Diffused && MOYA_PATH(state, volumeBounces) == 0U;
}

/** The depth limit of a kind of bounce. **/
MOYA_KERNEL inline std::uint32_t limitOf(const Settings & settings, bsdf::Lobe lobe) {
    switch (lobe) {
        case bsdf::Lobe::Diffuse:
            return settings.diffuseDepth;
        case bsdf::Lobe::Glossy:
            return settings.glossyDepth;
        case bsdf::Lobe::Specular:
            return settings.specularDepth;
        case bsdf::Lobe::Transmission:
            return settings.transmissionDepth;
    }
    return settings.diffuseDepth;
}

/** A path's count of the bounces of a kind, which the path may change when it is not const. **/
template <typename S>
MOYA_KERNEL auto & bouncesOf(S & state, bsdf::Lobe lobe) {
    switch (lobe) {
        case bsdf::Lobe::Diffuse:
            return MOYA_PATH(state, diffuseBounces);
        case bsdf::Lobe::Glossy:
            return MOYA_PATH(state, glossyBounces);
        case bsdf::Lobe::Specular:
            return MOYA_PATH(state, specularBounces);
        case bsdf::Lobe::Transmission:
            return MOYA_PATH(state, transmissionBounces);
    }
    return MOYA_PATH(state, diffuseBounces);
}

/** Whether a bounce of a kind stays within that kind's depth limit. **/
template <typename S>
MOYA_KERNEL bool within(const Settings & settings, bsdf::Lobe lobe, const S & state) {
    return bouncesOf(state, lobe) < limitOf(settings, lobe);
}

/** Whether a bounce of a kind stays within that kind's depth limit, and counts it. **/
template <typename S>
MOYA_KERNEL bool counted(const Settings & settings, bsdf::Lobe lobe, S & state) {
    if (!within(settings, lobe, state)) {
        return false;
    }
    ++bouncesOf(state, lobe);
    return true;
}

};  // namespace v3d::moya::kernel::integrate
