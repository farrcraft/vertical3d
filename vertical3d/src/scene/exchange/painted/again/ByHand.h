/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>
#include <vertical3d/src/scene/exchange/painted/Layer.h>
#include <vertical3d/src/scene/image/Part.h>
#include <vertical3d/src/scene/Scene.h>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <string>
#include <vector>

#include "Match.h"

namespace v3d::editor::scene::exchange::painted::again {

/**
 * What the artist says of one layer, where a read would match it another way. The layer is named by
 * the part that has it, since two layers can share a name and no two parts do.
 **/
struct ByHand final {
    std::string part;
    std::optional<std::string> from{};  /**< the part whose layer the first one takes, or none when the first one's layer is new **/

    /**
     * What was matched.
     **/
    struct Done final {
        std::size_t layer = 0;          /**< the index of the layer in the file **/
        std::int64_t released = 0;      /**< the id of the part left without a layer, or 0 when two parts traded theirs **/
    };

    /**
     * Correct the matches of a file's layers.
     *
     * - The part takes the layer of the other. When it has a layer in the file too, the other part
     *   takes that one.
     * - Otherwise the other part is left without a layer. It then keeps no id, and no name that a
     *   layer of the file has, so that no later read gives it the layer back.
     * - With no other part, the layer of the part is new, and the part is left without one.
     *
     * @param layers the layers of the file as it is now
     * @param parts those of the file's record, of which one can lose its layer's id and name
     * @param matches one for each layer, as Match::of() made them of the same parts
     * @return what was done, or why nothing was changed
     **/
    [[nodiscard]] std::expected<Done, v3d::type::Failure> correct(const std::vector<Layer>& layers, std::vector<image::Part>* parts,
        std::vector<Match>* matches) const;
};

/**
 * Whether a part arrived after the figures already showed another, and is shown as an earlier read
 * put it there: beside the other in each figure, and alone on its shape. It has no more use once
 * the other takes its layer.
 *
 * @param part the id of the part that takes the layer
 * @param later the id of the part that loses it
 **/
bool supersedes(const Scene& scene, std::int64_t part, std::int64_t later);

};  // namespace v3d::editor::scene::exchange::painted::again
