/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/material/Compile.h>

#include <algorithm>
#include <cstdint>
#include <limits>
#include <vector>

namespace v3d::moya::geometry::internal {

/**
 * The displacement of each face of a subdivision surface: the displacements its faces take, each
 * once, and each face's place among them, or kNone for one that takes none. The faces are empty
 * where all of them take the same, which is the one held or none at all.
 **/
struct Displaced {
    /** The place of a face that takes no displacement. **/
    static constexpr std::uint32_t kNone = std::numeric_limits<std::uint32_t>::max();

    std::vector<const material::Compiled *> each;
    std::vector<std::uint32_t> faces;

    /** The place among the displacements of the one a face takes, or kNone. **/
    std::uint32_t of(std::uint32_t face) const {
        if (each.empty()) {
            return kNone;
        }
        return faces.empty() ? 0U : faces[face];
    }

    /** Whether every face takes a displacement. **/
    bool everywhere() const {
        return !each.empty() && std::ranges::find(faces, kNone) == faces.end();
    }
};

};  // namespace v3d::moya::geometry::internal
