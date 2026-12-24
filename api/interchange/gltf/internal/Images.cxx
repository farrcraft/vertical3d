/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Images.h"

#include <api/asset/File.h>
#include <api/asset/Writer.h>
#include <api/interchange/Image.h>
#include <api/interchange/MaterialTools.h>
#include <api/interchange/Scene.h>
#include <api/material/Composition.h>
#include <api/material/Constant.h>
#include <api/material/Texture.h>
#include <api/material/Type.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/json.hpp>
#include <boost/system/error_code.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::interchange::gltf::internal {

namespace {

using v3d::material::Texture;
using Channel = Texture::Channel;

/** The numbers glTF gives how a texture wraps and how it is filtered. **/
constexpr std::int64_t REPEAT = 10497;
constexpr std::int64_t CLAMP_TO_EDGE = 33071;
constexpr std::int64_t MIRRORED_REPEAT = 33648;
constexpr std::int64_t NEAREST = 9728;
constexpr std::int64_t LINEAR = 9729;
constexpr std::int64_t LINEAR_MIPMAP_LINEAR = 9987;

/** The space glTF's colour images are in, and what an image of anything else is in. **/
constexpr std::string_view SRGB = "srgb_rec709_scene";
constexpr std::string_view DATA = "data";

constexpr std::string_view TILES = "<UDIM>";

/** Where a PNG says what its pixels hold, and the kinds that are grey and that have no alpha. **/
constexpr std::size_t PNG_KIND = 25;
constexpr char PNG_GREY = 0;
constexpr char PNG_COLOUR = 2;

bool png(std::string_view bytes) {
    return bytes.starts_with("\x89PNG") && bytes.size() > PNG_KIND;
}

bool jpeg(std::string_view bytes) {
    return bytes.starts_with("\xFF\xD8\xFF");
}

/** Whether an image may have an alpha that is not one. **/
bool translucent(std::string_view bytes) {
    const bool opaque = jpeg(bytes) || (png(bytes) && (bytes[PNG_KIND] == PNG_GREY || bytes[PNG_KIND] == PNG_COLOUR));
    return !opaque;
}

bool grey(std::string_view bytes) {
    return png(bytes) && bytes[PNG_KIND] == PNG_GREY;
}

/**
 * Whether glTF's factor, from zero to one with nothing added, can stand for a scale and a bias.
 **/
bool factored(float scale, float bias) {
    return scale >= 0.0F && scale <= 1.0F && bias == 0.0F;
}

bool factored(const Texture& texture) {
    return factored(texture.scale.x, texture.bias.x) && factored(texture.scale.y, texture.bias.y) && factored(texture.scale.z, texture.bias.z);
}

/** Whether two textures lie on the surface alike, so one image can hold both. **/
bool alike(const Texture& one, const Texture& other) {
    const auto placement = [](const Texture& texture) {
        return std::tie(texture.uvs, texture.wrapU, texture.wrapV, texture.offset, texture.rotation, texture.uvScale);
    };
    return placement(one) == placement(other);
}

/** A texture whose scale a factor stands for, so that the image holds none of it. **/
Texture unscaled(Texture texture) {
    if (factored(texture)) {
        texture.scale = glm::vec4(1.0F);
        texture.bias = glm::vec4(0.0F);
    }
    return texture;
}

/** The same of one channel. **/
Texture unscaledChannel(Texture texture) {
    if (factored(texture.scale.x, texture.bias.x)) {
        texture.scale = glm::vec4(1.0F);
        texture.bias = glm::vec4(0.0F);
    }
    return texture;
}

/** A texture as a composition reads it, with what does not change the image left out. **/
Texture unplaced(const Texture& texture, const std::string& file) {
    Texture made;
    made.file = file;
    made.colourSpace = texture.colourSpace;
    made.channel = texture.channel;
    made.scale = texture.scale;
    made.bias = texture.bias;
    made.green = texture.green;
    return made;
}

std::int64_t wrapOf(Texture::Wrap wrap) {
    switch (wrap) {
        case Texture::Wrap::Clamp:
            return CLAMP_TO_EDGE;
        case Texture::Wrap::Mirror:
            return MIRRORED_REPEAT;
        case Texture::Wrap::Repeat:
            break;
    }
    return REPEAT;
}

/** The place of a value among an array's, which gains it when it does not hold it. **/
std::size_t placeIn(boost::json::array* values, const boost::json::value& value) {
    const auto* const found = std::ranges::find(*values, value);
    const auto place = static_cast<std::size_t>(found - values->begin());
    if (found == values->end()) {
        values->push_back(value);
    }
    return place;
}

/** What a composed image is named after: its material and the input it holds. **/
std::string nameOf(const Images::Wanted& wanted) {
    return wanted.material + "_" + wanted.input;
}

};  // namespace

Images::Images(const Scene& scene, const MaterialTools& tools) : scene_(scene), tools_(tools) {
}

Images::~Images() {
    if (!held_.empty()) {
        boost::system::error_code ignored;
        boost::filesystem::remove_all(held_, ignored);
    }
}

const std::vector<Image>& Images::images() const noexcept {
    return images_;
}

boost::json::array& Images::textures() noexcept {
    return textures_;
}

boost::json::array& Images::samplers() noexcept {
    return samplers_;
}

bool Images::placed() const noexcept {
    return placed_;
}

const std::vector<std::string>& Images::notes() const noexcept {
    return notes_;
}

std::optional<Images::Held> Images::add(const Wanted& asked, const UvSet& uvSet) {
    Wanted wanted = asked;
    std::vector<Texture> all;
    if (wanted.colour) {
        all.push_back(*wanted.colour);
    }
    for (const auto& [channel, texture] : wanted.channels) {
        all.push_back(texture);
    }
    if (all.empty()) {
        return std::nullopt;
    }
    const std::string what = "material " + wanted.material + "'s " + wanted.input;
    const Texture placement = all.front();
    const auto apart = [&placement](const auto& each) { return !alike(each.second, placement); };
    if (std::erase_if(wanted.channels, apart) > 0) {
        notes_.push_back(what + " is of textures placed apart, which one glTF texture cannot hold, so only the first is written");
    }
    const auto tiled = [](const Texture& texture) { return texture.file.find(TILES) != std::string::npos; };
    if (std::ranges::any_of(all, tiled)) {
        notes_.push_back(what + " is an image of tiles, which glTF cannot hold, so it is left out");
        return std::nullopt;
    }
    std::optional<std::size_t> image = asItIs(wanted);
    if (!image) {
        image = composed(wanted);
    }
    if (!image) {
        return std::nullopt;
    }
    Held held{ .info = infoOf(*image, placement, uvSet) };
    if (wanted.colour && !wanted.normal && factored(*wanted.colour)) {
        held.colour = glm::vec3(wanted.colour->scale);
    }
    for (const auto& [channel, texture] : wanted.channels) {
        held.channels[channel] = factored(texture.scale.x, texture.bias.x) ? texture.scale.x : 1.0F;
    }
    return held;
}

std::optional<std::string> Images::bytesOf(const std::string& file) const {
    const auto within = std::ranges::find(scene_.images, file, &Image::name);
    if (within != scene_.images.end()) {
        return within->bytes;
    }
    return v3d::asset::readFile(file);
}

std::string Images::onDisk(const std::string& file) {
    const auto within = std::ranges::find(scene_.images, file, &Image::name);
    if (within == scene_.images.end()) {
        return file;
    }
    if (held_.empty()) {
        held_ = boost::filesystem::temp_directory_path() / boost::filesystem::unique_path("v3d_gltf_%%%%%%%%");
        boost::system::error_code ignored;
        boost::filesystem::create_directories(held_, ignored);
    }
    const boost::filesystem::path path = held_ / file;
    // one that cannot be written cannot be read, which the composition then says
    static_cast<void>(v3d::asset::writeFile(path, within->bytes).has_value());
    return path.generic_string();
}

std::optional<std::size_t> Images::asItIs(const Wanted& wanted) {
    const Texture& first = wanted.colour ? *wanted.colour : wanted.channels.begin()->second;
    const std::optional<std::string> bytes = bytesOf(first.file);
    if (!bytes || (!png(*bytes) && !jpeg(*bytes))) {
        return std::nullopt;
    }
    if (wanted.colour) {
        const bool stated = wanted.normal || first.colourSpace.empty() || first.colourSpace == SRGB;
        if (!stated || !factored(first) || (wanted.normal && first.green == Texture::Green::Down)) {
            return std::nullopt;
        }
    }
    const auto held = [&](const auto& each) {
        const auto& [into, texture] = each;
        const bool whole = texture.channel == Channel::All || texture.channel == Channel::Red;
        const bool there = texture.channel == into || (whole && into == Channel::Red) || (whole && into != Channel::Alpha && grey(*bytes));
        return texture.file == first.file && there && factored(texture.scale.x, texture.bias.x);
    };
    if (!std::ranges::all_of(wanted.channels, held)) {
        return std::nullopt;
    }
    const auto solid = [&bytes](const auto& each) { return each.first == Channel::Alpha && each.second == 1.0F && !translucent(*bytes); };
    if (!std::ranges::all_of(wanted.numbers, solid)) {
        return std::nullopt;
    }
    const auto found = files_.find(first.file);
    if (found != files_.end()) {
        return found->second;
    }
    addImage(&images_, boost::filesystem::path(first.file).filename().string(), *bytes);
    files_.emplace(first.file, images_.size() - 1);
    return images_.size() - 1;
}

std::optional<std::size_t> Images::composed(const Wanted& wanted) {
    const std::string what = "material " + wanted.material + "'s " + wanted.input;
    if (!tools_.compose) {
        notes_.push_back(what + " is an image that has to be made into one glTF holds, so it is left out");
        return std::nullopt;
    }
    v3d::material::Composition composition;
    composition.normal = wanted.normal;
    composition.colourSpace = wanted.colour && !wanted.normal ? SRGB : DATA;
    if (wanted.colour) {
        composition.colour = unplaced(unscaled(*wanted.colour), onDisk(wanted.colour->file));
    }
    for (const auto& [channel, texture] : wanted.channels) {
        composition.channels.emplace(channel, unplaced(unscaledChannel(texture), onDisk(texture.file)));
    }
    for (const auto& [channel, number] : wanted.numbers) {
        composition.channels.emplace(channel, v3d::material::Constant{ .type = v3d::material::Type::Float, .value = number, .colourSpace = {} });
    }
    const auto same = std::ranges::find(made_, composition, [](const auto& each) { return each.first; });
    if (same != made_.end()) {
        return same->second;
    }
    const auto bytes = tools_.compose(composition);
    if (!bytes) {
        notes_.push_back(what + " is left out, because " + bytes.error().describe());
        return std::nullopt;
    }
    addImage(&images_, nameOf(wanted), *bytes);
    made_.emplace_back(composition, images_.size() - 1);
    return images_.size() - 1;
}

boost::json::object Images::infoOf(std::size_t image, const Texture& texture, const UvSet& uvSet) {
    const boost::json::object made{ { "sampler", samplerOf(texture) }, { "source", image } };
    boost::json::object info{ { "index", placeIn(&textures_, made) } };
    if (const std::size_t set = uvSet(texture.uvs); set > 0) {
        info["texCoord"] = set;
    }
    if (texture.offset == glm::vec2(0.0F) && texture.rotation == 0.0F && texture.uvScale == glm::vec2(1.0F)) {
        return info;
    }
    // glTF places UVs whose v runs down from the top left. With v turned to run up, the same turn
    // and scale land the image where the texture's offset does
    const float across = texture.offset.x - (texture.uvScale.y * std::sin(texture.rotation));
    const float down = 1.0F - texture.offset.y - (texture.uvScale.y * std::cos(texture.rotation));
    boost::json::object transform{ { "offset", { across, down } }, { "rotation", texture.rotation }, { "scale", { texture.uvScale.x, texture.uvScale.y } } };
    info["extensions"] = boost::json::object{ { "KHR_texture_transform", std::move(transform) } };
    placed_ = true;
    return info;
}

std::size_t Images::samplerOf(const Texture& texture) {
    const bool closest = texture.filter == Texture::Filter::Closest;
    return placeIn(&samplers_,
        boost::json::object{ { "magFilter", closest ? NEAREST : LINEAR }, { "minFilter", closest ? NEAREST : LINEAR_MIPMAP_LINEAR },
            { "wrapS", wrapOf(texture.wrapU) }, { "wrapT", wrapOf(texture.wrapV) } });
}

};  // namespace v3d::interchange::gltf::internal
