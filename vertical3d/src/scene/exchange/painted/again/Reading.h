/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/scene/exchange/painted/Layer.h>
#include <vertical3d/src/scene/image/File.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/Scene.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "Match.h"

#include <boost/shared_ptr.hpp>
#include <glm/vec2.hpp>

namespace v3d::editor::scene::exchange::painted::again {

/**
 * What a scene holds of a painted file once the file is read again, worked out without changing
 * the scene.
 *
 * - A part whose layer is there takes the layer's picture, its name and its id, and keeps its own
 *   id and its own name. What shows it stays, and follows its frame as follow() has it. The
 *   layer's tags, opacity, blend mode and visibility are not read again.
 * - A part whose layer is gone is marked as missing, and keeps its picture and what shows it.
 * - A new layer gets a part. The figure that shows the most of the file's layers shows it as well,
 *   as Newcomers has it, and so does any other figure that shows as many.
 * - A part can be taken out, with the attachments that show it alone and the slots they leave
 *   empty.
 **/
struct Reading final {
    image::File file{};         /**< the file's record **/
    std::vector<std::pair<boost::shared_ptr<item::flat::Figure>, item::flat::Setup>> figures{};     /**< each figure that changes, as it is to be **/
    std::int64_t next = 0;      /**< the next document id to give **/
    std::vector<std::string> notes{};   /**< how each layer that was not found by its name was matched, what is new and what is missing, one line each **/

    std::size_t repainted = 0;  /**< how many parts take another picture **/
    std::size_t renamed = 0;
    std::size_t added = 0;
    std::size_t missing = 0;    /**< how many parts lost their layer in this read **/

    /**
     * @param held the file's record as it is
     * @param canvas the size of the painting now, in pixels
     * @param layers the layers of the painting now
     * @param matches one for each layer, with the PNG of each
     * @param gone the id of a part to take out, which no layer is matched to, or 0 for none. Each
     *        attachment that shows it shows nothing else
     **/
    static Reading of(const Scene& scene, const image::File& held, const glm::uvec2& canvas, const std::vector<Layer>& layers,
        const std::vector<Match>& matches, std::int64_t gone = 0);
};

};  // namespace v3d::editor::scene::exchange::painted::again
