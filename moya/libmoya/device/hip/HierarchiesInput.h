/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>
#include <vector>

namespace v3d::moya::device::hip {

/** A geometry no custom function sees: a mesh of triangles no filter is asked about. **/
inline constexpr std::uint32_t kSolid = 0xffffffffU;

/** A geometry of boxes, each a primitive moya's own test intersects. **/
inline constexpr std::uint32_t kCustom = 0;

/** A mesh of triangles whose hits the filter is asked about. **/
inline constexpr std::uint32_t kFiltered = 1;

/** How many of the types above a custom function tells apart. **/
inline constexpr std::uint32_t kTypes = 2;

/** A geometry or a scene built anew, not kept from the hierarchies built before. **/
inline constexpr std::uint32_t kNew = 0xffffffffU;

/**
 * What the HIP library builds HIP RT's hierarchies from: every geometry, then every scene, each
 * scene after every scene its instances place. The last scene is the one a ray starts from.
 *
 * A geometry or a scene may be kept from the hierarchies built before, by its index among theirs.
 * A kept one is not built again, and the rest of its input is not read. A scene is kept only when
 * every geometry and scene it places is kept too, at the index the earlier scene placed.
 **/
struct HierarchiesInput {
    /**
     * One sample of an instance's transformation, as HIP RT's frames hold it. It is a translation,
     * a rotation by an angle about an axis, and an upper triangular matrix. That matrix holds the
     * scale on its diagonal and the shear above it. HIP RT interpolates between frames as moya
     * interpolates its keys.
     **/
    struct Frame {
        float axis[3] { 0.0F, 0.0F, 1.0F };
        float angle { 0.0F };
        float scale[3] { 1.0F, 1.0F, 1.0F };

        /** The scale's elements above its diagonal, by row then column: 01, 02 and 12. **/
        float shear[3] { 0.0F, 0.0F, 0.0F };
        float translation[3] { 0.0F, 0.0F, 0.0F };
        float time { 0.0F };
    };

    /** A box in a geometry's own space, its corners as HIP RT reads them, four floats apiece. **/
    struct Box {
        float lower[4] {};
        float upper[4] {};
    };

    /**
     * A geometry to build: a mesh of triangles already in the GPU's memory, or boxes, each of which
     * a custom function intersects.
     **/
    struct Geometry {
        /** kSolid, kCustom or kFiltered. **/
        std::uint32_t type { kSolid };

        /** The GPU's address of three points per triangle, 12 bytes apart, or null for boxes. **/
        const void * points { nullptr };
        std::uint32_t triangles { 0 };

        std::vector<Box> boxes;

        /** The index of the earlier hierarchies' geometry this is, or kNew. **/
        std::uint32_t kept { kNew };
    };

    /** An instance a scene places: a geometry, or a scene built before it. **/
    struct Instance {
        /** The geometry's or the scene's index among those built. **/
        std::uint32_t prototype { 0 };
        bool scene { false };

        /** The kinds of ray it is visible to, which a ray's kind is masked by. **/
        std::uint32_t mask { 0 };

        /** Its frames among every frame, in rising time. **/
        std::uint32_t frame { 0 };
        std::uint32_t frames { 1 };
    };

    /** A scene of instances. Its index among the scenes names it. **/
    struct Scene {
        std::vector<Instance> instances;

        /** The index of the earlier hierarchies' scene this is, or kNew. **/
        std::uint32_t kept { kNew };
    };

    std::vector<Geometry> geometries;
    std::vector<Scene> scenes;
    std::vector<Frame> frames;
};

};  // namespace v3d::moya::device::hip
