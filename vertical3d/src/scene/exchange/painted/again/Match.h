/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/image/Image.h>
#include <vertical3d/src/scene/exchange/painted/Layer.h>
#include <vertical3d/src/scene/image/Frame.h>
#include <vertical3d/src/scene/image/Part.h>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>

/**
 * A painted file read again, for the figures that show it.
 **/
namespace v3d::editor::scene::exchange::painted::again {

/**
 * The part that a layer of the file read again is, and the picture the part takes.
 **/
struct Match final {
    /**
     * What told that the layer is the part.
     **/
    enum class By : std::uint8_t { IdAndName, Name, Pixels, Id, Hand };

    std::optional<std::size_t> part{};  /**< the part's index in the file's record, or none for a new layer **/
    By by = By::IdAndName;
    image::Frame frame{};               /**< the part's frame grown to hold the layer, or a new layer's own **/
    std::string image{};                /**< the PNG of the layer in that frame, which whoever writes it fills in **/

    /**
     * Gives the picture of the part at an index, or null when it has none.
     **/
    using Pixels = std::function<boost::shared_ptr<v3d::image::Image>(std::size_t part)>;

    /**
     * Find the part each layer is. No two layers are one part, and a part that is not a layer is
     * never one.
     *
     * - First a layer takes the part with its id and its name.
     * - Of what is left, it takes the part with its name, where only one of each has it.
     * - Then it takes the part whose paint is the same, where only one of each has it.
     * - Last it takes the part with its id. One layer and one part have to be left, and no layer
     *   that took a part by name alone may have another id than the part had.
     *
     * A part that an earlier read found missing can be taken as any other.
     *
     * @param parts those of the file's record
     * @param layers the layers of the file as it is now
     * @param pixels is asked only for the parts left once the names are matched
     * @return one for each layer, in their order
     **/
    static std::vector<Match> of(const std::vector<image::Part>& parts, const std::vector<Layer>& layers, const Pixels& pixels);
};

};  // namespace v3d::editor::scene::exchange::painted::again
