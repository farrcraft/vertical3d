/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/Float.h>
#include <moya/libmoya/kernel/Qualifiers.h>
#include <moya/libmoya/kernel/surface/TextureFootprint.h>
#include <moya/libmoya/kernel/texture/Address.h>
#include <moya/libmoya/kernel/texture/Catalog.h>
#include <moya/libmoya/kernel/texture/Filtering.h>
#include <moya/libmoya/kernel/texture/Image.h>
#include <moya/libmoya/kernel/texture/Lookup.h>
#include <moya/libmoya/kernel/texture/Sampling.h>
#include <moya/libmoya/kernel/texture/Texels.h>
#include <moya/libmoya/kernel/texture/Texture.h>

#include <cmath>
#include <cstdint>

#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

namespace v3d::moya::kernel::osl {

/** How a texture lookup reads beyond the texture's edge along one axis. **/
enum class Wrap : std::uint8_t {
    /** A coordinate outside zero to one reads zero, and a filter past the edge reads the edge. **/
    Black,

    /** A texel beyond the edge is the nearest edge texel. **/
    Clamp,

    /** The texture repeats. **/
    Periodic,

    /** The texture repeats, every other copy reflected. **/
    Mirror
};

/**
 * A lookup a shader's texture() asks for, in OSL's texture coordinates: s runs across the texture
 * from its left edge, and t down it from its top edge, each from zero to one. The footprint's two
 * axes are the changes in s and t along x and along y.
 **/
struct Lookup {
    float s { 0.0F };
    float t { 0.0F };
    float dsdx { 0.0F };
    float dtdx { 0.0F };
    float dsdy { 0.0F };
    float dtdy { 0.0F };
    Wrap swrap { Wrap::Periodic };
    Wrap twrap { Wrap::Periodic };

    /** 1 to read the first level's texel the coordinate lies in, and 0 to filter. **/
    std::uint32_t closest { 0 };
};

/** The image node's address mode of a lookup's wrap. **/
MOYA_KERNEL inline texture::Address addressOf(Wrap wrap) {
    switch (wrap) {
        case Wrap::Clamp:
            return texture::Address::Clamp;
        case Wrap::Periodic:
            return texture::Address::Periodic;
        case Wrap::Mirror:
            return texture::Address::Mirror;
        case Wrap::Black:
            break;
    }
    return texture::Address::Constant;
}

/**
 * Finds the texture of the tile a coordinate names in an image's grid, and moves the coordinate
 * to the tile. A UDIM image's tile is the one s and t's whole parts name, with t running down
 * within it. An image of one file is its texture wherever the coordinate lies.
 *
 * @return false for an image the catalog does not hold, a coordinate that is not a number or lies
 *         outside a UDIM image's grid, and a tile not found
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the coordinate, s then t
MOYA_KERNEL inline bool tileOf(const texture::Catalog & catalog, std::uint32_t image, float & s, float & t, std::uint32_t & out) {
    if (image >= catalog.images.size || !isFinite(s) || !isFinite(t)) {
        return false;
    }
    const texture::Image & grid = catalog.images[image];
    std::uint32_t tile = 0;
    if (grid.columns > 1U || grid.rows > 1U) {
        const float column = std::floor(s);
        const float row = std::floor(t);
        if (column < 0.0F || row < 0.0F || column >= static_cast<float>(grid.columns) || row >= static_cast<float>(grid.rows)) {
            return false;
        }
        // checked: both lie within the grid
        tile = (static_cast<std::uint32_t>(row) * grid.columns) + static_cast<std::uint32_t>(column);
        s -= column;
        t -= row;
    }
    out = catalog.tiles[grid.first + tile];
    return out != texture::kNoTexture;
}

/**
 * Finds the texture gettextureinfo() reads of an image: the tile a coordinate names when placed,
 * and the image's one texture otherwise. A UDIM image asked of with no coordinate has no one
 * texture, and gives kNoTexture.
 *
 * @return whether the image is held: its texture is found, or a UDIM image asked of with no
 *         coordinate has any tile found
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the coordinate, s then t
MOYA_KERNEL inline bool infoTexture(const texture::Catalog & catalog, std::uint32_t image, bool placed, float s, float t, std::uint32_t & out) {
    if (image >= catalog.images.size) {
        return false;
    }
    const texture::Image & grid = catalog.images[image];
    if (!placed && (grid.columns > 1U || grid.rows > 1U)) {
        out = texture::kNoTexture;
        const std::uint32_t tiles = grid.columns * grid.rows;
        for (std::uint32_t i = 0; i < tiles; ++i) {
            if (catalog.tiles[grid.first + i] != texture::kNoTexture) {
                return true;
            }
        }
        return false;
    }
    return tileOf(catalog, image, s, t, out);
}

/**
 * The texel a lookup reads of an image, as an image node reads it, with its v running down the
 * texture. The lookup is filtered over its footprint, or reads the first level's texel its
 * coordinate lies in where it asks for the closest. A wrap of Black reads zero outside zero to
 * one along its axis, and the edge texel where the filter reaches past it.
 *
 * @param found given the texture read, of the catalog's textures
 * @return false, and no texel, where tileOf() finds no texture
 **/
template <texture::Texels X>
MOYA_KERNEL bool textureAt(const X & texels, std::uint32_t image, const Lookup & lookup, glm::vec4 & out, std::uint32_t & found) {
    float s = lookup.s;
    float t = lookup.t;
    if (!tileOf(texels.catalog, image, s, t, found)) {
        return false;
    }
    const texture::Sampling sampling { .s = addressOf(lookup.swrap),
        .t = addressOf(lookup.twrap),
        .filtering = lookup.closest != 0U ? texture::Filtering::Closest : texture::Filtering::Linear };
    const bool outsideS = s < 0.0F || s > 1.0F;
    const bool outsideT = t < 0.0F || t > 1.0F;
    const texture::Texture & held = texels.catalog.textures[found];
    if ((sampling.s == texture::Address::Constant && outsideS) || (sampling.t == texture::Address::Constant && outsideT)) {
        out = glm::vec4 { 0.0F };
    } else if (sampling.filtering == texture::Filtering::Closest) {
        const std::int64_t column = texture::indexOf(std::floor(s * static_cast<float>(held.width)));
        const std::int64_t row = texture::indexOf(std::floor(t * static_cast<float>(held.height)));
        out = texels.texel(found, 0U, texture::addressed(column, held.width, sampling.s), texture::addressed(row, held.height, sampling.t));
    } else {
        // a footprint's change in v runs up the texture, and t runs down it
        const surface::TextureFootprint footprint { .major = glm::vec2 { lookup.dsdx, -lookup.dtdx }, .minor = glm::vec2 { lookup.dsdy, -lookup.dtdy } };
        out = texture::filtered(texels, found, glm::vec2 { s, t }, footprint, sampling);
    }
    return true;
}

};  // namespace v3d::moya::kernel::osl
