/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/scene/Value.h>
#include <moya/libmoya/scene/build/Parameters.h>

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace v3d::moya::scene::build {

/**
 * A mesh of faces: its points, the count of each face's corners, and each corner's point. A mesh
 * that is subdivided is a `subdivision`, and holds its scheme and the tags that shape its limit
 * surface. Any other is a `mesh` of flat faces.
 **/
struct Mesh {
    /** How a subdivision surface is refined, and its creases, corners, holes and boundary. **/
    struct Subdivision {
        /** `catmull-clark`, `loop` or `bilinear`. **/
        std::string scheme { "catmull-clark" };
        /** The points of each crease, one crease after another, and the count of each crease's. **/
        std::vector<std::int32_t> creases{};
        std::vector<std::int32_t> creaseLengths{};
        /** One sharpness for each crease. **/
        std::vector<float> creaseSharpness{};
        std::vector<std::int32_t> corners{};
        /** One sharpness for each corner. **/
        std::vector<float> cornerSharpness{};
        /** The faces left out of the surface. **/
        std::vector<std::int32_t> holes{};
        /** How the boundary is interpolated: `none`, `edges` or `edges-and-corners`. **/
        std::string boundary { "none" };
    };

    Value points { Value::points({}) };
    std::vector<std::int32_t> vertices{};
    std::vector<std::int32_t> indices{};
    std::optional<Subdivision> subdivision{};

    /** The kind the mesh is made as: `subdivision` when it is subdivided, else `mesh`. **/
    const char * kind() const;

    Parameters parameters() const;
};

};  // namespace v3d::moya::scene::build
