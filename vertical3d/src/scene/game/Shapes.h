/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/BRep.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/deform/Stack.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/evaluation/Shape.h>
#include <vertical3d/src/scene/exchange/Skinned.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <map>
#include <optional>
#include <vector>

#include "Difference.h"
#include "Source.h"
#include "Translation.h"

#include <boost/shared_ptr.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::scene::game {

/**
 * Finds the shape of each skinned mesh as a game shows it: with four joints to a point at most,
 * blended linearly by the engine's own palette.
 *
 * A game plays one skin, after everything else that bends the mesh, as an export writes it. A mesh
 * whose last deformer that is on is a skin is therefore shown as that skin's game form, over what
 * the deformers before it make. An export bakes any other mesh, which a game then shows as the
 * editor does. A mesh whose Translation cannot be made, or that is scaled to nothing, is left as
 * the editor shows it too.
 *
 * It keeps each skeleton, and makes one again only when its Source has changed. It changes nothing
 * in the scene.
 **/
class Shapes final {
 public:
    /**
     * The scene's evaluation of the frame it is at, with these shapes in place of the editor's for
     * the meshes the views show. It is found again only when the scene's revision has changed.
     *
     * @return the evaluation, which the next call can change
     **/
    const evaluation::Evaluation& of(const Scene& scene);

    /**
     * @return how far the last evaluation's shapes are from the editor's. A distance that rounding
     *         makes counts as none
     **/
    const Difference& difference() const noexcept;

    /**
     * @return how many times a skeleton was made
     **/
    std::size_t made() const noexcept;

 private:
    /**
     * What was last made for one mesh item.
     **/
    struct Kept final {
        Source source;
        std::expected<Translation, v3d::type::Failure> translation;
        boost::shared_ptr<const v3d::brep::BRep> geometry{};    /**< the geometry the item held **/
        std::uint64_t changes = 0;              /**< what that had counted **/
        std::vector<glm::vec3> points{};        /**< the shape's, in the item's own space **/
        evaluation::Shape shape{};
    };

    /**
     * Put the game form of one mesh in the evaluation.
     *
     * @param shown the scene's own evaluation
     * @param stack the item's deformers, with those that move nothing off
     * @param skinned the skin they end with
     **/
    void take(const Scene& scene, const evaluation::Evaluation& shown, const item::Mesh& mesh, const deform::Stack& stack,
        const exchange::Skinned& skinned);

    /**
     * Compare the points of a game form with the shape the editor shows.
     **/
    void compare(const item::Mesh& mesh, const v3d::brep::BRep& editor, const std::vector<glm::vec3>& points, const glm::mat4& world);

    std::optional<Scene::Revision> revision_;   /**< the scene's when the evaluation was made **/
    evaluation::Evaluation evaluation_;
    Difference difference_;
    std::map<std::int64_t, glm::mat4> bound_;   /**< the first bind met of each joint, by its document id **/
    std::map<unsigned int, Kept> kept_;         /**< by the mesh item's id() **/
    std::size_t made_ = 0;
    // how many shapes were made. It never goes down, so no two shapes of a mesh share a revision
    std::uint64_t shapes_ = 0;
};

};  // namespace v3d::editor::scene::game
