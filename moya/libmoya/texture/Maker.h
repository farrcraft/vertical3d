/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/rib/Sampling.h>
#include <api/type/Failure.h>
#include <moya/libmoya/texture/Level.h>
#include <moya/libmoya/texture/Shape.h>

#include <cstdint>
#include <expected>
#include <functional>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>

#include <glm/vec2.hpp>

namespace v3d::log {
class Logger;
};  // namespace v3d::log

namespace v3d::colour {
class Config;
};  // namespace v3d::colour

/**
 * The textures moya reads: tiled, mipmapped OpenEXR files, and the maker that writes them
 * from images.
 **/
namespace v3d::moya::texture {

/** How a texture is read beyond its edge along one axis, as RI's MakeTexture names it. **/
enum class Wrap : std::uint8_t {
    Black,     /**< every texel beyond the edge is zero **/
    Clamp,     /**< a texel beyond the edge is the edge's nearest texel **/
    Periodic   /**< the texture repeats **/
};

/**
 * The wrap mode RI names "black", "clamp" or "periodic".
 *
 * @return false, leaving wrap untouched, for any other name
 **/
bool wrapNamed(const std::string & name, Wrap * wrap);

/** The name RI gives a wrap mode, which wrapNamed() reads back. **/
std::string wrapName(Wrap wrap);

/**
 * How a texture is made from an image: MakeTexture's wrap modes, its filter and the filter's
 * widths, and the colour space the image is read in.
 *
 * - width is the filter's whole extent along s and t, in texels of the level being made, at most
 *   kWidest. A box of width one averages the two by two texels of the level above that one texel
 *   covers.
 * - colourSpace is a colour space's name or role in the configuration. Empty reads the image in
 *   the space the file states. A file that states none is read as linear Rec. 709 when it holds
 *   halves or floats, and as sRGB when it holds integers. A space that holds data, as Raw does,
 *   keeps the image's values, and so does a file that states data.
 * - data keeps the image's values whatever colourSpace names.
 **/
struct Making {
    Wrap swrap { Wrap::Black };
    Wrap twrap { Wrap::Black };
    rib::Filter filter { rib::Filter::Box };
    glm::vec2 width { 1.0F };
    std::string colourSpace;
    bool data { false };
};

/** The widest a filter may be along each axis, in texels of the level being made. **/
inline constexpr float kWidest = 64.0F;

/** Whether a filter's widths are each above zero, finite and at most kWidest. **/
bool widthAllowed(const glm::vec2 & width);

/**
 * Every level of a texture, the image first and a texel of one by one last. Each level is half the
 * one above along each side, rounded down and never below one texel, as OpenEXR's mipmaps are.
 *
 * Each texel of a level is the filtered sum of the level above, over the filter's widths about the
 * texel's centre, divided by the filter's weights. A texel the filter reaches beyond the edge is
 * found by the axis's wrap mode, and a black one adds its weight and nothing else. A sum whose
 * weights total zero takes the nearest texel of the level above.
 *
 * @param image the first level
 * @param channels how many values each texel holds, from 1 to 4
 * @throws std::invalid_argument for an image with no texels, values that do not fill it, a count
 *         of channels outside 1 to 4, or a width widthAllowed() refuses
 **/
std::vector<Level> mipmap(const Level & image, std::uint32_t channels, const Making & making);

/**
 * The shape of the texture make() makes of an image: the image's size, and the channels make()
 * writes. A colour image's texture holds R, G and B, and A where the image has an alpha. A data
 * image's keeps the image's channels. The file's header alone is read.
 *
 * @param picture the image, as UTF-8
 * @param data whether the image is read as data
 * @return the shape, or why the image cannot be read or holds no texels
 **/
[[nodiscard]] std::expected<Shape, v3d::type::Failure> shapeOf(const std::string & picture, bool data);

/**
 * Makes a texture file from an image, as RI's MakeTexture does.
 *
 * The image is of any format image::production::read() reads, at the depth the file stores. Its R,
 * G, B and A channels are read, or its grey and A. A grey PNG or JPEG file is read as R, G and B.
 *
 * A colour image is converted into ACEScg before its levels are filtered, so they average light.
 * Its texture holds R, G, B and A if the image has an alpha, which is not converted. A grey colour
 * image becomes R, G and B. A data image keeps its values and its channels, Y for one, Y and A for
 * two. An EXR file whose chromaticities name none of colour::LINEAR_IDS' spaces is read as linear
 * Rec. 709, and the log says so.
 *
 * The texture is a tiled OpenEXR file of 64 by 64 texel tiles, every level held, compressed by
 * ZIP. Its values are 32-bit floats when the image's are, and halves otherwise. Its wrapmodes
 * attribute names the s and t modes, as "periodic,clamp", and a colour texture's chromaticities
 * are ACEScg's. The file is written beside the texture first, under a name no other maker uses, and
 * moved into place, so a reader never sees half of one. A file at the texture's path that holds the
 * same bytes already is kept, also while a render holds it open, and only its time is set.
 *
 * @param picture the image, as UTF-8
 * @param texture the texture file written, as UTF-8
 * @param logger the log the image's readers and the maker's warnings write to, never null
 * @param current asked once the image is read, whether its file is still the one the caller means.
 *        No texture is made when it says no. Empty takes the image as it was read
 * @throws std::invalid_argument for a width widthAllowed() refuses, which a caller checks first
 * @return why no texture was made: the image cannot be read, current said no, its colour space is
 *         not in the configuration, or the texture cannot be written. No partial file is left, and
 *         a file already at the texture's path stays as it was
 **/
[[nodiscard]] std::expected<void, v3d::type::Failure> make(const std::string & picture, const std::string & texture, const Making & making, const v3d::colour::Config & config,
    const boost::shared_ptr<log::Logger> & logger, const std::function<bool()> & current = {});

};  // namespace v3d::moya::texture
