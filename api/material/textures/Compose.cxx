/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/material/textures/Compose.h>

#include <api/colour/Config.h>
#include <api/image/Channels.h>
#include <api/image/Image.h>
#include <api/image/production/Encode.h>
#include <api/image/production/Picture.h>
#include <api/image/production/Read.h>
#include <api/material/Composition.h>
#include <api/material/Constant.h>
#include <api/material/textures/internal/Colours.h>
#include <api/material/textures/internal/Pixels.h>
#include <api/material/Texture.h>
#include <api/type/Failure.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <expected>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <variant>
#include <vector>

#include <glm/common.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::material::textures {

namespace {

using v3d::image::Image;
using v3d::image::production::Picture;
using Failed = v3d::type::Failure;

/** The floats of a colour or a normal. **/
constexpr std::size_t THREE = 3;

/** The space a colour image is in when neither its texture nor its file says. **/
constexpr std::string_view UNSTATED = "srgb_rec709_scene";

/** The space of the values of an image that holds no colour. **/
constexpr std::string_view DATA = "data";

/** The space a file's linear colours are in. **/
constexpr std::string_view LINEAR = "lin_rec709_scene";

/** The pictures of a composition's textures, by their files. **/
using Pictures = std::map<std::string, Picture>;

/**
 * The two pixels of an axis that a pixel of a longer or shorter one lies between, and how far it is
 * from the first.
 **/
std::tuple<std::size_t, std::size_t, float> between(std::size_t pixel, std::size_t wanted, std::size_t held) {
    const float at = std::max(((static_cast<float>(pixel) + 0.5F) * static_cast<float>(held) / static_cast<float>(wanted)) - 0.5F, 0.0F);
    const float first = std::floor(at);
    const auto place = std::min(static_cast<std::size_t>(first), held - 1);
    return { place, std::min(place + 1, held - 1), at - first };
}

/** Values stretched from one size to another, each pixel between the four nearest it. **/
std::vector<float> stretched(const std::vector<float>& values, const glm::uvec2& from, const glm::uvec2& to, std::size_t width) {
    if (from == to) {
        return values;
    }
    std::vector<float> made;
    made.reserve(static_cast<std::size_t>(to.x) * to.y * width);
    for (std::size_t row = 0; row < to.y; row++) {
        const auto [top, bottom, down] = between(row, to.y, from.y);
        for (std::size_t column = 0; column < to.x; column++) {
            const auto [left, right, across] = between(column, to.x, from.x);
            for (std::size_t component = 0; component < width; component++) {
                const auto at = [&](std::size_t y, std::size_t x) { return values[(((y * from.x) + x) * width) + component]; };
                const float above = glm::mix(at(top, left), at(top, right), across);
                const float below = glm::mix(at(bottom, left), at(bottom, right), across);
                made.push_back(glm::mix(above, below, down));
            }
        }
    }
    return made;
}

/** The space colours are converted from. Numbers in data are the working space's. **/
std::expected<std::string, Failed> spaceFrom(const std::string& space, const v3d::colour::Config& colours) {
    if (space.empty()) {
        return colours.workingSpace();
    }
    const std::expected<bool, Failed> data = colours.data(space);
    if (!data) {
        return std::unexpected(data.error());
    }
    return *data ? colours.workingSpace() : space;
}

std::vector<const Texture*> texturesOf(const Composition& composition) {
    std::vector<const Texture*> found;
    if (composition.colour) {
        found.push_back(&*composition.colour);
    }
    for (const auto& [channel, input] : composition.channels) {
        if (const Texture* const texture = std::get_if<Texture>(&input)) {
            found.push_back(texture);
        }
    }
    return found;
}

std::expected<Pictures, Failed> picturesOf(const Composition& composition) {
    Pictures pictures;
    for (const Texture* const texture : texturesOf(composition)) {
        if (pictures.contains(texture->file)) {
            continue;
        }
        std::expected<Picture, Failed> picture = v3d::image::production::read(texture->file);
        if (!picture) {
            return std::unexpected(picture.error());
        }
        v3d::image::unpremultiply(picture->image.get());
        pictures.emplace(texture->file, *picture);
    }
    return pictures;
}

/**
 * Convert the values a colour texture reads into a composition's space. Its scale and bias are of
 * the linear light the material is evaluated in.
 **/
std::expected<void, Failed> convert(const Texture& texture, const internal::Spaces& spaces, const v3d::colour::Config& colours, std::vector<float>* values) {
    const std::expected<std::string, Failed> from = spaceFrom(spaces.from.empty() ? std::string(UNSTATED) : spaces.from, colours);
    if (!from) {
        return std::unexpected(from.error());
    }
    if (std::expected<void, Failed> linear = internal::convertColours(colours, { .from = *from, .to = std::string(LINEAR) }, values); !linear) {
        return linear;
    }
    for (std::size_t at = 0; at < values->size(); at++) {
        const auto place = static_cast<int>(at % THREE);
        (*values)[at] = ((*values)[at] * texture.scale[place]) + texture.bias[place];
    }
    return internal::convertColours(colours, { .from = std::string(LINEAR), .to = spaces.to }, values);
}

/** Put the colour or the normal of a composition into an image. **/
std::expected<void, Failed> addColour(const Composition& composition, const Picture& picture, const v3d::colour::Config& colours, Image* into) {
    const Texture& texture = *composition.colour;
    Texture plain = texture;
    plain.scale = glm::vec4(1.0F);
    plain.bias = glm::vec4(0.0F);
    std::vector<float> values = internal::readTexture(plain, *picture.image, THREE);
    if (composition.normal) {
        internal::turnNormals(texture, Texture::Green::Up, &values);
    } else {
        const std::string& stated = texture.colourSpace.empty() ? picture.header.colourSpace : texture.colourSpace;
        if (std::expected<void, Failed> converted = convert(texture, { .from = stated, .to = composition.colourSpace }, colours, &values); !converted) {
            return converted;
        }
    }
    values = stretched(values, picture.header.size, { into->width(), into->height() }, THREE);
    for (std::size_t component = 0; component < THREE; component++) {
        internal::writeChannel(std::span(values).subspan(component), { .channel = component, .stride = THREE }, into);
    }
    return {};
}

};  // namespace

std::expected<std::string, Failed> compose(const Composition& composition, const v3d::colour::Config& colours) {
    const std::expected<Pictures, Failed> pictures = picturesOf(composition);
    if (!pictures) {
        return std::unexpected(pictures.error());
    }
    if (pictures->empty()) {
        return v3d::type::fail("an image is made from at least one texture");
    }
    glm::uvec2 size(0U);
    Image::ChannelType type = Image::ChannelType::Integer8;
    for (const auto& [file, picture] : *pictures) {
        size = glm::max(size, picture.header.size);
        type = picture.image->channelType() == Image::ChannelType::Integer8 ? type : Image::ChannelType::Integer16;
    }
    const bool alpha = composition.channels.contains(Texture::Channel::Alpha);
    Image made(size, alpha ? Image::Format::RGBA : Image::Format::RGB, type);
    const std::size_t pixels = static_cast<std::size_t>(size.x) * size.y;
    const std::vector<float> ones(pixels, 1.0F);
    for (std::size_t channel = 0; channel < (alpha ? THREE + 1 : THREE); channel++) {
        internal::writeChannel(ones, { .channel = channel, .stride = 1 }, &made);
    }
    if (composition.colour) {
        if (const std::expected<void, Failed> added = addColour(composition, pictures->at(composition.colour->file), colours, &made); !added) {
            return std::unexpected(added.error());
        }
    }
    for (const auto& [channel, input] : composition.channels) {
        std::vector<float> values = ones;
        if (const Texture* const texture = std::get_if<Texture>(&input)) {
            const Picture& picture = pictures->at(texture->file);
            values = stretched(internal::readTexture(*texture, *picture.image, 1), picture.header.size, size, 1);
        } else if (const Constant* const constant = std::get_if<Constant>(&input)) {
            const float* const number = std::get_if<float>(&constant->value);
            values.assign(pixels, number != nullptr ? *number : 1.0F);
        }
        internal::writeChannel(values, { .channel = internal::placeOf(channel), .stride = 1 }, &made);
    }
    const bool colour = composition.colour && !composition.normal;
    return v3d::image::production::encode(made, "png", colour ? composition.colourSpace : std::string(DATA));
}

std::expected<glm::vec3, Failed> toRec709(const glm::vec3& colour, const std::string& space, const v3d::colour::Config& colours) {
    const std::expected<std::string, Failed> from = spaceFrom(space, colours);
    if (!from) {
        return std::unexpected(from.error());
    }
    std::vector<float> values { colour.x, colour.y, colour.z };
    if (const std::expected<void, Failed> converted = internal::convertColours(colours, { .from = *from, .to = std::string(LINEAR) }, &values); !converted) {
        return std::unexpected(converted.error());
    }
    return glm::vec3(values[0], values[1], values[2]);
}

};  // namespace v3d::material::textures
