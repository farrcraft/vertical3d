/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/guide/Field.h>
#include <moya/libmoya/kernel/Qualifiers.h>

#include <cstdint>

#include <glm/vec3.hpp>

namespace v3d::moya::kernel::guide {

/**
 * The guiding field at a point, and the leaf of space the point is in. The field is null where
 * the point is not guided, and the point then samples as it would unguided.
 **/
struct Guidance {
    const Field * field { nullptr };
    std::uint32_t leaf { 0 };

    /**
     * The guidance at a point: the field, where the point's leaf has learned light. Elsewhere, and
     * in a render that is not guided, none.
     **/
    MOYA_KERNEL static Guidance at(const Field & field, const glm::vec3 & point) {
        if (!field.guiding()) {
            return Guidance {};
        }
        const std::uint32_t leaf = field.leafAt(point);
        if (!field.guides(leaf)) {
            return Guidance {};
        }
        return Guidance { .field = &field, .leaf = leaf };
    }
};

};  // namespace v3d::moya::kernel::guide
