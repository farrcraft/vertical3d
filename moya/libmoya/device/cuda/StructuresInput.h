/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace v3d::moya::device::cuda {

/** A geometry or a scene built anew, neither kept from the structures built before nor updated. **/
inline constexpr std::uint32_t kNew = 0xffffffffU;

/**
 * How a scene's structures are built: for fast tracing and compacted, or for fast building and
 * updated in place where a mesh's points alone moved.
 **/
enum class Building : std::uint8_t {
    Tracing,
    Updating
};

/**
 * What the CUDA library builds OptiX's acceleration structures of a scene from: every geometry,
 * then every scene, each scene after every scene its instances place. The last scene is the one a
 * ray starts from.
 *
 * Every key of a geometry or of a moving instance is spaced evenly over the shutter, from open to
 * close. A geometry or an instance with one key holds still.
 *
 * A geometry or a scene may be kept from the structures built before, by its index among theirs. A
 * kept one is not built again, and the rest of its input is not read. A geometry may instead be
 * updated: the earlier geometry at that index is refit in place to the new points. A scene is kept
 * only when every geometry and scene it places is kept too, at the index the earlier scene placed.
 **/
struct StructuresInput {
    /**
     * One key of an instance's motion, as OptiX's SRT motion transform holds it: an upper
     * triangular scale, a rotation as a unit quaternion, and a translation, applied in that order.
     **/
    struct Srt {
        /** The scale's diagonal. **/
        float scale[3] { 1.0F, 1.0F, 1.0F };

        /** The scale's elements above its diagonal, by row then column: 01, 02 and 12. **/
        float shear[3] { 0.0F, 0.0F, 0.0F };

        /** The rotation's quaternion: x, y, z, then w. **/
        float rotation[4] { 0.0F, 0.0F, 0.0F, 1.0F };
        float translation[3] { 0.0F, 0.0F, 0.0F };
    };

    /** A box in a geometry's own space, its corners as OptiX reads them. **/
    struct Box {
        float lower[3] {};
        float upper[3] {};
    };

    /**
     * A geometry to build: a mesh of triangles whose points are in the GPU's memory, or boxes,
     * each of which an intersection program tests.
     **/
    struct Geometry {
        /** Whether it is boxes rather than triangles. **/
        bool boxes { false };

        /** Whether its triangles run the any-hit program, once for each a ray crosses. **/
        bool anyHit { false };

        /** How many keys it has, one for a geometry that holds still. **/
        std::uint32_t keys { 1 };

        /** The GPU's address of each key's points, three per triangle, 12 bytes apart. **/
        std::vector<const void *> points;
        std::uint32_t triangles { 0 };

        /** How many boxes each key holds, and every key's boxes, one key after another. **/
        std::uint32_t primitives { 0 };
        std::vector<Box> boxed;

        /** The index of the earlier structures' geometry this is, or kNew. **/
        std::uint32_t kept { kNew };

        /** The index of the earlier structures' mesh refit to these points, or kNew. **/
        std::uint32_t updated { kNew };
    };

    /** An instance a scene places: a geometry, or a scene built before it. **/
    struct Instance {
        /** The geometry's or the scene's index among those built. **/
        std::uint32_t prototype { 0 };
        bool scene { false };

        /** The instance's index in moya's scene, which a hit's chain names it by. **/
        std::uint32_t id { 0 };

        /** The kinds of ray it is visible to, which a ray's kind is masked by. **/
        std::uint32_t mask { 0 };

        /** Whether the any-hit program is turned off for what it places, which is solid. **/
        bool solid { false };

        /** The floats of a transformation, by row, three rows of four. **/
        static constexpr std::size_t kMatrix = 12;

        /** Its transformation, by row, when it holds still. **/
        float matrix[kMatrix] { 1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F };

        /** Its keys among every key, when it moves, or none when it holds still. **/
        std::uint32_t srt { 0 };
        std::uint32_t srts { 0 };
    };

    /** A scene of instances. Its index among the scenes names it. **/
    struct Scene {
        std::vector<Instance> instances;

        /** The index of the earlier structures' scene this is, or kNew. **/
        std::uint32_t kept { kNew };
    };

    std::vector<Geometry> geometries;
    std::vector<Scene> scenes;
    std::vector<Srt> srts;

    /** The times the shutter opens and closes, which every key is spaced over. **/
    float open { 0.0F };
    float close { 0.0F };

    Building building { Building::Tracing };
};

};  // namespace v3d::moya::device::cuda
