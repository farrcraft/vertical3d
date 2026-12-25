/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/colour/Config.h>
#include <moya/libmoya/device/Buffer.h>
#include <moya/libmoya/device/Device.h>
#include <moya/libmoya/geometry/Prototypes.h>
#include <moya/libmoya/kernel/light/Lights.h>
#include <moya/libmoya/kernel/surface/Material.h>
#include <moya/libmoya/light/Shading.h>
#include <moya/libmoya/scene/Scene.h>

#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::log {
class Logger;
};  // namespace v3d::log

/** The scene's lights, made ready for the integrator. Host code. **/
namespace v3d::moya::light {

namespace internal {
struct Kept;
};  // namespace internal

/**
 * The scene's lights, in a device's memory as the integrator reads them: the lights with a shape
 * that the prototypes place, then the points and the distant lights in the order of their indices.
 * Each light's emission is UsdLux's: its intensity times two to its exposure, times its colour as
 * an illuminant, converted into ACEScg from the space it names. With a colour temperature, the
 * colour tints a Planckian radiator at that temperature of a luminance of one.
 *
 * - **A light with a shape** emits that as a radiance. With normalize, it is divided by the
 *   light's area in the world, as it stands when the shutter opens, so its power is the same at
 *   any size. A light of no area is not divided. A rect or disk light emits from the face its -z
 *   axis points to, and a sphere or cylinder light from its outer face.
 * - **A point** is a sphere light of no radius, or one treated as a point. It emits the radiant
 *   intensity of the sphere it stands for: its radiance times pi times its radius squared. With
 *   normalize, that is a quarter of its emission. One of no radius without normalize emits
 *   nothing.
 * - **A mesh light** emits a radiance from the triangles of the geometry it names, wherever a
 *   chain of instances from the world places that geometry, from the side each triangle's winding
 *   faces. Each chain is a light of its own. With normalize, its radiance is divided by the area in
 *   the world of the triangles that chain places, as they stand when the shutter opens. Its
 *   transform and its cone are not read. A geometry that more than one mesh light names emits by
 *   the first, in the order of their indices, and one of no triangles emits nothing.
 * - **A distant light** shines along its -z axis. Of no angle, its emission is the irradiance of
 *   a plane that faces it. With an angle, its emission is a radiance over the cone of that
 *   diameter, held to [0, 360] degrees. With normalize, the radiance is divided by pi sin^2 of the
 *   half angle, or pi (2 - sin^2) past a quarter turn, so the irradiance stays the same at any
 *   angle.
 *
 * - **A material that emits** makes a light of every chain of instances that places a mesh with
 *   it, as a mesh light does, from the triangles whose faces take it. A mesh whose faces take
 *   several makes one for each. Where an instance of the chain is lightless, the light is found by
 *   a hit alone: it has no power, and is not in the light tree.
 * - **A volume light** emits from a volume whose volume program emits, or from the medium inside a
 *   closed surface, wherever a chain of instances places either. A closed surface whose faces take
 *   several materials makes one for each that encloses a medium that emits. It emits what the
 *   medium emits at each point, a radiance over each unit of length, along every direction. A
 *   volume's light
 *   draws a brick, then a cell, then a point, each by what it emits, and a closed surface's draws
 *   a point uniformly in its box. Shading runs a volume's program over the cells as the shutter
 *   opens.
 *
 * Each light is drawn in proportion to its power, which leaves its cone out. A light with a shape
 * has its radiance's luminance times its area times pi, and a point its intensity's times four
 * pi. A distant light has its irradiance's luminance times the area of a disk of the reach. A
 * mesh light has its radiance's luminance times its area times pi, and its triangle is then drawn
 * in proportion to its area. A volume light has four pi times its emission's luminance over its
 * volume, and its brick is then drawn in proportion to its emission.
 *
 * The light tree is built over the lights with a place, with a subtree over the triangles of each
 * geometry a mesh light makes emit, and one over the bricks of each volume's light. Each light is
 * bounded over the shutter by its power, its box and the directions it emits along. It depends on
 * the scene alone, so every run builds the same tree.
 *
 * Light linking decides which lights light each shading point, as the scene's includeRoot and
 * instances say. Each set of lights that some shading point is lit by has a top tree of its own,
 * and the mesh lights' subtrees are shared among them. A light whose shadowIncludeRoot is 0 casts
 * shadows only from the instances its shadowInstances names.
 *
 * A cone angle is held to [0, 180] degrees and a softness to [0, 1].
 *
 * A light's lightGroup names its light group, which its events carry as their label. The labels
 * are the groups' names, sorted, each once, and a light whose lightGroup is empty is in none. The
 * lights an emitting material makes are objects, in no group.
 *
 * The lights are kept up to date as the scene changes. They keep the version of the scene they
 * last updated from, and ask the scene for what changed since. An update makes a light of the
 * scene again when its object changed: a rect, disk, sphere, cylinder, distant, dome or mesh
 * light, whose object is also the instance that places its shape. Every other light is kept as it
 * was made. The lights are placed again, and the light tree built again, when:
 *
 * - a light of the scene was made, created or removed.
 * - the reach, or the times the shutter opens and closes, changed.
 * - what a geometry's lights are made from changed. That is each chain of instances whose
 *   geometry a mesh light names, or some of whose faces take a material that emits or that
 *   encloses a medium. It holds the instances' transformations, which materials those are and what
 *   they emit or enclose, the faces that take each, and the geometry's points or dimensions. A
 *   material that does not emit, before or after, changes nothing. Neither does where a chain
 *   stands whose lights are all lightless.
 * - the scene has a volume, or a light linked to the instances it names, before or after, and an
 *   object that is not a camera, the options, an output or a channel changed.
 *
 * Every other edit leaves every light and the light tree as they were. The lights after an update
 * are the lights made from nothing for the same scene, byte for byte. An image or a profile a
 * light read is held until the lights are destroyed, and a light made again reads its path's
 * file as it was first read.
 *
 * It reads the device's memory, so the device outlives it.
 **/
class Lights final {
 public:
    /**
     * The lights of a scene, made by one update. reach is the radius of a sphere that bounds the
     * world, which a distant light's power is measured over. The logger, which may be null,
     * reports a mesh light that emits nothing.
     *
     * @throws std::runtime_error, from OpenColorIO, when a light's colour names a space the
     *         configuration cannot convert into ACEScg
     **/
    Lights(device::Device & device, const scene::Scene & scene, const geometry::Prototypes & prototypes, const v3d::colour::Config & config,
        const Shading & shading, float reach, const boost::shared_ptr<log::Logger> & logger);

    /**
     * Lights that hold nothing until the first update. The device and the configuration outlive
     * them. The logger may be null.
     **/
    Lights(device::Device & device, const v3d::colour::Config & config, const boost::shared_ptr<log::Logger> & logger);
    Lights(const Lights &) = delete;
    Lights & operator=(const Lights &) = delete;
    ~Lights();

    /**
     * Brings the lights up to the scene's version, from the prototypes gathered from that version
     * and the shading of them, with the reach of its world. The first update makes every light.
     *
     * @throws std::runtime_error, from OpenColorIO, when a light's colour names a space the
     *         configuration cannot convert into ACEScg
     **/
    void update(const scene::Scene & scene, const geometry::Prototypes & prototypes, const Shading & shading, float reach);

    /** The lights, as kernel code reads them, after an update. **/
    kernel::light::Lights view() const;

    /** The names of the light groups, by the label each light's events carry. **/
    const std::vector<std::string> & labels() const;

    /** The scene's version the last update brought the lights up to. **/
    std::uint64_t version() const {
        return version_;
    }

    /** The scene's index of each light the last update made, in the order of the lights. **/
    const std::vector<std::uint32_t> & madeLights() const {
        return madeLights_;
    }

    /** Whether the last update placed the lights and built the light tree. **/
    bool builtTree() const {
        return builtTree_;
    }

 private:
    /**
     * Keeps each light of the scene whose object did not change, and makes the others. Gives
     * whether a light was made or one was dropped.
     **/
    bool make(const scene::Scene & scene, const geometry::Prototypes & prototypes);

    /**
     * Places the lights of the scene's objects and of its geometries, and builds the tree. A
     * geometry's material is read from the shading's surfaces.
     **/
    void place(const scene::Scene & scene, const geometry::Prototypes & prototypes, const Shading & shading, float reach,
        const std::map<std::uint32_t, scene::Handle> & named);

    device::Device & device_;
    const v3d::colour::Config & config_;
    boost::shared_ptr<log::Logger> logger_;
    /** The textures and the profiles the lights read, and each light as it was made. **/
    std::unique_ptr<internal::Kept> kept_;

    /** What the last update read, which the next compares against. **/
    std::uint64_t version_ { 0 };
    bool built_ { false };
    float reach_ { 0.0F };
    float open_ { 0.0F };
    float close_ { 0.0F };
    bool linked_ { false };
    bool volumes_ { false };
    std::vector<std::uint8_t> emitting_;

    std::vector<std::uint32_t> madeLights_;
    bool builtTree_ { false };

    boost::shared_ptr<device::Buffer> lights_;
    boost::shared_ptr<device::Buffer> keys_;
    boost::shared_ptr<device::Buffer> distant_;
    boost::shared_ptr<device::Buffer> byId_;
    boost::shared_ptr<device::Buffer> cdf_;
    boost::shared_ptr<device::Buffer> triangles_;
    boost::shared_ptr<device::Buffer> meshes_;
    boost::shared_ptr<device::Buffer> images_;
    boost::shared_ptr<device::Buffer> texels_;
    boost::shared_ptr<device::Buffer> sums_;
    boost::shared_ptr<device::Buffer> domes_;
    boost::shared_ptr<device::Buffer> nodes_;
    boost::shared_ptr<device::Buffer> roots_;
    boost::shared_ptr<device::Buffer> leaves_;
    boost::shared_ptr<device::Buffer> triangleLeaves_;
    boost::shared_ptr<device::Buffer> infinite_;
    boost::shared_ptr<device::Buffer> infiniteFirst_;
    boost::shared_ptr<device::Buffer> bricks_;
    boost::shared_ptr<device::Buffer> cells_;
    boost::shared_ptr<device::Buffer> glowing_;
    boost::shared_ptr<device::Buffer> enclosing_;
    boost::shared_ptr<device::Buffer> linkFirst_;
    boost::shared_ptr<device::Buffer> linkSteps_;
    boost::shared_ptr<device::Buffer> lit_;
    boost::shared_ptr<device::Buffer> casters_;
    boost::shared_ptr<device::Buffer> profiles_;
    boost::shared_ptr<device::Buffer> photometry_;
    std::uint32_t count_ { 0 };
    std::vector<std::string> labels_;
};

};  // namespace v3d::moya::light
