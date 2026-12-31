/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/image/Image.h>
#include <vertical3d/src/scene/image/Frame.h>
#include <vertical3d/src/scene/item/flat/Blend.h>

#include <cstdint>
#include <optional>
#include <string>

#include <boost/shared_ptr.hpp>

/**
 * The layers of a painted file as a cut-out figure shows them.
 **/
namespace v3d::editor::scene::exchange::painted {

/**
 * A layer with paint, and all that a figure takes of it and of the groups it is in.
 **/
struct Layer final {
    std::optional<std::uint32_t> id{};      /**< what the painted file numbers it, or none **/
    std::string name;                       /**< what the painted file calls it with its tags, which can be empty or another's **/
    std::string called;                     /**< its name without the tags, or what stands for one. It is never empty **/
    std::optional<std::string> slot{};      /**< the slot that the nearest tag of its own or of its groups names, or none **/
    std::optional<std::string> skin{};      /**< the skin that the nearest tag names, or none **/
    bool mesh = false;                      /**< whether it is to be a mesh **/
    image::Frame frame{};                   /**< the rectangle of the painting its pixels cover **/
    /**
     * RGBA with a straight alpha, in sRGB, of 8 or 16 bits a channel. The masks of the layer and of
     * its groups are in the alpha, and the opacity is not.
     **/
    boost::shared_ptr<v3d::image::Image> pixels;
    bool visible = true;                    /**< whether it and every group it is in are visible **/
    /**
     * Whether it would be visible if its skin were. What carries its skin's tag can be hidden, and
     * so can the groups around that. It is the same as visible for a layer in no skin.
     **/
    bool visibleInSkin = true;
    float opacity = 1.0F;                   /**< its opacity times that of each group it is in **/
    item::flat::Blend blend = item::flat::Blend::Normal;
};

};  // namespace v3d::editor::scene::exchange::painted
