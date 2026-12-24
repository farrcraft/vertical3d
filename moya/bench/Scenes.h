/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/bench/OslShaders.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/Value.h>

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include <boost/shared_ptr.hpp>

#include <glm/vec3.hpp>

/** The scenes moya_bench times, and the rays it traces through them. **/
namespace v3d::moya::bench {

/**
 * One of the benchmark's fixed scenes, and the box every ray is drawn from or across. Each lies
 * over x and y from -1 to 1, and between the box's low and high z.
 **/
struct Fixed {
    std::string name;
    boost::shared_ptr<scene::Scene> scene;
    glm::vec3 low { -1.0F };
    glm::vec3 high { 1.0F };
};

/**
 * The benchmark's scenes, each the same on every run:
 * - small triangles: a rippled grid of about a million triangles at a scale of 1.
 * - large triangles: 32 triangles, each reaching across most of the box, crossing one another.
 * - curves: 32768 round cubic b-spline curves of six vertices, standing like grass.
 * - instances: a rippled patch of 20000 triangles, four to a group and the group 256 times, so
 *   one patch is placed 1024 times through two levels.
 * - cards: 200 rectangles that overlap in one plane, about fifty under the middle of the box.
 * - figure: the same rectangles, each a part of one figure with a number of its own.
 * - motion: a grid of about 130000 triangles that rises over the shutter, and 64 patches whose
 *   instances move across it.
 *
 * A scale below 1 makes each scene that many times smaller, for a short pass.
 **/
std::vector<Fixed> scenes(float scale);

/**
 * A shader node of a language, materialx unless another is given, of a shader and its constant
 * inputs. A MaterialX node's shader is a node definition, and an OSL node's a source file.
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the node's name, then its shader
scene::Handle node(scene::Scene & scene, const std::string & name, const std::string & shader, const std::vector<std::pair<std::string, scene::Value>> & inputs,
    const std::string & language = "materialx");

/** A closed ball of a radius, placed at a centre, with a material. It gives its instance. **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the ball's name, then its material
scene::Handle ball(scene::Scene & scene, const std::string & name, float radius, const glm::vec3 & centre, const scene::Handle & material);

/**
 * The lit scene the integrator is timed over: a room whose floor is the small triangles' rippled
 * grid, about a million triangles at a scale of 1, with four walls and no ceiling. A white dome
 * lights it from above, and a rect, a disk and a sphere light hang inside it. Every surface is
 * diffuse. A camera above the room looks down into it, at side by side pixels and samples per
 * pixel. The scene is committed and applied, and is the same on every run.
 **/
boost::shared_ptr<scene::Scene> litRoom(float scale, std::uint32_t side, std::uint32_t samples);

/**
 * The lit room with an OpenPBR material on its walls, of a shader named paint whose base colour
 * is a constant, so an interactive render can change it. The scene is committed and applied.
 **/
boost::shared_ptr<scene::Scene> paintedRoom(float scale, std::uint32_t side, std::uint32_t samples);

/**
 * The painted room with 64 balls on its floor, eight to a side, each of a material of its own. The
 * materials are OpenPBR's of seven kinds: a plain base, a rough metal, glass, a coat, fuzz,
 * subsurface and a thin film. Each row starts three kinds on from the row above, so that
 * neighbouring balls differ in kind. Five kinds drive an input by a pattern of their own, of
 * fractal, Perlin, cell or Worley noise, so the kinds' programs differ too. The scene is committed
 * and applied.
 **/
boost::shared_ptr<scene::Scene> mixedRoom(float scale, std::uint32_t side, std::uint32_t samples);

/**
 * The lit room with a material of textures on every surface: OpenPBR's base under a coat, whose
 * base colour is an image and whose specular roughness is the image's red. The floor's st runs
 * over it four times along each axis, and the walls have none. The image is written to the path
 * given first, the same on every run. The scene is committed and applied.
 **/
boost::shared_ptr<scene::Scene> texturedRoom(float scale, std::uint32_t side, std::uint32_t samples, const std::string & image);

/**
 * The lit room with the outputs a compositor asks for. It has five light path expressions, and
 * the rect light in the group key and the disk light in the group fill, with a channel of each.
 * It has Cryptomatte layers of objects and of materials, and a deep file. The scene is committed
 * and applied.
 **/
boost::shared_ptr<scene::Scene> outputRoom(float scale, std::uint32_t side, std::uint32_t samples);

/**
 * The lit room filled with fog: a grid of a density that thins with height and varies across
 * the floor, written to the OpenVDB file at the path grid names, the same on every run. Its
 * medium scatters and absorbs the density times a coefficient, read through the volume's program.
 * The scene is committed and applied.
 **/
boost::shared_ptr<scene::Scene> fogRoom(float scale, std::uint32_t side, std::uint32_t samples, const std::string & grid);

/**
 * The lit room with a statue in its middle, three balls stacked on the floor, whose OpenPBR
 * surface scatters below it by a random walk. The scene is committed and applied.
 **/
boost::shared_ptr<scene::Scene> subsurfaceRoom(float scale, std::uint32_t side, std::uint32_t samples);

/**
 * Writes the sources of the OSL room's shaders to a directory, the same on every run, and gives
 * their paths. Each file is named for its shader.
 *
 * @throws std::runtime_error when a file cannot be written
 **/
OslShaders oslSources(const std::string & directory);

/**
 * The lit room in OSL, of the shaders' files given. Its floor is OpenPBR, whose base colour mixes
 * two colours by a noise of the position and whose specular roughness follows the same noise, both
 * from the OSL pattern. Its walls are the OSL surface of closures: a rough dielectric's reflection
 * layered over Oren-Nayar's diffuse. The scene is committed and applied.
 **/
boost::shared_ptr<scene::Scene> oslRoom(float scale, std::uint32_t side, std::uint32_t samples, const OslShaders & shaders);

/**
 * The OSL room with its floor and walls written in MaterialX's nodes, which compute what its OSL
 * computes. The noise, the mix and the roughness are standard nodes. The walls are MaterialX's
 * surface over a layer of the same two BSDFs. The scene is committed and applied.
 **/
boost::shared_ptr<scene::Scene> oslTwinRoom(float scale, std::uint32_t side, std::uint32_t samples);

/**
 * A lock of hair, 16384 round cubic b-spline strands at a scale of 1, hanging from a band above
 * the origin, in a hair's material. A distant key light shines down on it and a dim dome lights it
 * from every side. A camera looks at it from the side, at side by side pixels and samples per
 * pixel. The scene is committed and applied, and is the same on every run.
 **/
boost::shared_ptr<scene::Scene> hairLock(float scale, std::uint32_t side, std::uint32_t samples);

};  // namespace v3d::moya::bench
