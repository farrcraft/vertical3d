/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/interchange/mesh/Influence.h>
#include <vertical3d/src/scene/deform/Stack.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "Bending.h"

#include <glm/mat4x4.hpp>

namespace v3d::editor::scene::exchange {

/**
 * The last skin of a mesh item's deformers, which an interchange scene can hold as a skin.
 **/
struct Skinned final {
    /**
     * A joint, by its document id, and the matrix from the mesh's space to the joint's at the bind.
     **/
    struct Joint final {
        std::int64_t item = 0;
        glm::mat4 matrix{ 1.0F };

        bool operator==(const Joint&) const = default;
    };

    /**
     * How far the joints stretch the mesh over some frames.
     **/
    struct Stretch final {
        float most = 1.0F;      /**< the most that a joint makes a distance longer, and 1 at least **/
        bool scaled = false;    /**< whether a joint is scaled or sheared from where it was bound **/
    };

    std::size_t place = 0;          /**< the skin's place in the stack **/
    std::vector<std::size_t> after{};   /**< the places of the blend shapes that run after it, in order **/
    std::vector<Joint> joints{};    /**< each different one once, in the order of the binds **/
    std::vector<v3d::interchange::mesh::Influences> influences{};   /**< for each point, by the places of the joints **/
};

/**
 * The deformers of a mesh item, with each that moves nothing switched off. That is a skin that
 * follows no joint of the scene, and a blend shape whose target the geometry does not have. It is
 * also one that bends by an item the scene does not have, and a wrap that is not bound or does not
 * fit.
 **/
deform::Stack working(const Scene& scene, const item::Mesh& mesh);

/**
 * Find the skin that runs after every other deformer but for blend shapes. Every format plays one
 * skin, last, and blend shapes can be put beneath it.
 *
 * @param stack what working() gave for the item
 * @return nothing when the last deformer that is on and is not a blend shape is not a skin
 **/
std::optional<Skinned> skinnedBy(const Scene& scene, const item::Mesh& mesh, const deform::Stack& stack);

/**
 * Find how far a skin stretches its mesh over the frames of a Bending.
 *
 * @param place the skin's place in the stack
 **/
Skinned::Stretch stretchOf(const Bending& bending, std::size_t place);

/**
 * The furthest a point is, at any frame, from where the other way of blending the joints would put
 * it. It is in the scene's unit.
 *
 * @param place the skin's place in the stack
 **/
float betweenMethods(Bending* bending, std::size_t place);

};  // namespace v3d::editor::scene::exchange
