/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/colour/Config.h>
#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/film/Snapshot.h>
#include <moya/libmoya/geometry/Prototypes.h>
#include <moya/libmoya/geometry/Surfaces.h>
#include <moya/libmoya/light/Lights.h>
#include <moya/libmoya/light/Shading.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/volume/Volumes.h>

#include <cstdint>
#include <string>
#include <vector>

#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

/**
 * What the cases that render lights share: an orthographic camera, a white plane, the lights and
 * emitting squares that light it, and the pictures they give. Every picture is kSide pixels square.
 **/
namespace v3d::moya::tracing::lighting {

constexpr float kPi = 3.14159265358979323846F;

/** The side of each picture, in pixels. **/
constexpr std::uint32_t kSide = 32;

/**
 * A scene's lights, built on a device of some threads, with the surfaces and volumes that place
 * them. No case's volume reads a texture, so the lights are shaded with no texture access.
 **/
struct Built {
    colour::Config config;
    device::CpuDevice device;
    geometry::Prototypes prototypes;
    geometry::Surfaces surfaces;
    volume::Volumes volumes;
    light::Lights lights;

    Built(const scene::Scene & scene, unsigned int threads)
        : device(threads),
          prototypes(geometry::gather(scene, {})),
          surfaces(device, prototypes, config),
          volumes(device, prototypes),
          lights(device, scene, prototypes, config, light::Shading { .surfaces = surfaces.view(), .textures = {}, .volumes = volumes.view() }, 10.0F, {}) {}
};

/** A half turn about x, which turns -z onto +z. **/
glm::mat4 flipped(const glm::mat4 & place);

/**
 * A scene of an orthographic camera at a distance back along -z, which looks along +z. It sees
 * the square of a half width about a centre in x and y, at kSide pixels square, with samples per
 * pixel and no dome. Gives the options.
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the samples, then the view
scene::Handle viewed(scene::Scene & scene, std::uint32_t samples, float distance, const glm::vec2 & centre, float half);

/** A white plane at z = 0 that faces the camera. **/
void plane(scene::Scene & scene);

/** A disk light of a radius at a height above the plane, facing it. **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the radius, then the height
scene::Handle diskAbove(scene::Scene & scene, float radius, float height);

/** Commits and applies a scene, and renders it on a CPU device. **/
film::Snapshot rendered(scene::Scene & scene);

/** A white plane, viewed from five units back across a half width, lit by a strategy. **/
scene::Handle litPlane(scene::Scene & scene, const char * strategy, std::uint32_t samples, float half);

/** A sphere light at a height above the plane, normalised to a radiant intensity of one. **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the radius, then the height
scene::Handle bulb(scene::Scene & scene, float radius, float height);

/** A geometry made black, so that it reflects nothing. **/
void black(scene::Scene & scene, const scene::Handle & geometry);

/**
 * A black square mesh of a half side about the origin in z = 0, which a mesh light makes emit. It
 * is three triangles wound to face +z, fanned from a point on its top edge. They hold a half, two
 * fifths and a tenth of its area, so a triangle drawn by anything but its area is drawn wrongly.
 **/
scene::Handle square(scene::Scene & scene, const std::string & name, float half);

/** A mesh light of a name that makes a geometry emit. **/
scene::Handle glowing(scene::Scene & scene, const scene::Handle & geometry, const std::string & name = "glow");

/**
 * An EXR image of texels, row after row from its top, written to a file of a name in the
 * temporary directory, which says it is a cube map when asked. Gives the file's path.
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the width, then the height
std::string imageFile(const std::string & name, std::uint32_t width, std::uint32_t height, const std::vector<glm::vec3> & texels, bool cube = false);

/** A dome light that reads an image file, or none when the path is empty. **/
scene::Handle sky(scene::Scene & scene, const std::string & path);

/**
 * The sum of the luminance of the pixels whose centres lie within a radius of a point, as a camera
 * views a square of a half width about the origin. The picture's first row is the square's +y.
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the half width, then the radius
float sumInside(const film::Snapshot & snapshot, float half, const glm::vec2 & centre, float radius);

};  // namespace v3d::moya::tracing::lighting
