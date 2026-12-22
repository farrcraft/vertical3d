/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/material/textures/Preset.h>

#include <api/asset/Json.h>
#include <api/asset/Migration.h>
#include <api/image/production/Encode.h>
#include <api/material/Input.h>
#include <api/material/OpenPbr.h>
#include <api/material/textures/internal/Names.h>
#include <api/material/Texture.h>
#include <api/material/Type.h>
#include <api/type/Failure.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <expected>
#include <format>
#include <initializer_list>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <boost/json.hpp>
#include <boost/system/error_code.hpp>

namespace v3d::material::textures {

namespace {

/** What a preset's document says it is, in its member format. **/
constexpr std::string_view FORMAT = "v3d-texture-preset";

/** The names of the parts of an image a channel reads. The whole of it is not named. **/
constexpr std::array<std::pair<std::string_view, Texture::Channel>, 4> PARTS { {
    { "red", Texture::Channel::Red },
    { "green", Texture::Channel::Green },
    { "blue", Texture::Channel::Blue },
    { "alpha", Texture::Channel::Alpha },
} };

constexpr std::string_view OPENGL = "opengl";
constexpr std::string_view DIRECTX = "directx";

using Told = std::expected<void, v3d::type::Failure>;

/** Refuses a member of a document that is not one it has, so a misspelt one is not passed over. **/
Told only(const boost::json::object& object, std::initializer_list<std::string_view> members, const std::string& what) {
    for (const auto& member : object) {
        if (std::ranges::find(members, std::string_view(member.key())) == members.end()) {
            return v3d::type::fail(what + " has no member " + std::string(member.key()));
        }
    }
    return {};
}

/** Reads a text into what holds it. One left out leaves it alone. **/
Told textInto(const boost::json::object& object, std::string_view key, std::string* into) {
    if (!object.contains(key)) {
        return {};
    }
    const std::optional<std::string> read = v3d::asset::readString(object, key);
    if (!read) {
        return v3d::type::fail(std::string(key) + " is not a string");
    }
    *into = *read;
    return {};
}

std::expected<Preset::Channel, v3d::type::Failure> channelOf(const boost::json::value& value) {
    const boost::json::object* const object = value.if_object();
    if (object == nullptr) {
        return v3d::type::fail("a channel is not an object");
    }
    Preset::Channel channel;
    std::string part;
    for (const Told& told : { only(*object, { "part", "input", "holds", "colour_space", "inverted" }, "a channel"), textInto(*object, "part", &part),
             textInto(*object, "input", &channel.input), textInto(*object, "holds", &channel.holds), textInto(*object, "colour_space", &channel.colourSpace) }) {
        if (!told) {
            return std::unexpected(told.error());
        }
    }
    if (!part.empty()) {
        const auto found = std::ranges::find(PARTS, part, &std::pair<std::string_view, Texture::Channel>::first);
        if (found == PARTS.end()) {
            return v3d::type::fail("a channel's part is red, green, blue or alpha, and is " + part);
        }
        channel.part = found->second;
    }
    if (object->contains("inverted")) {
        const std::optional<bool> inverted = v3d::asset::readBool(*object, "inverted");
        if (!inverted) {
            return v3d::type::fail("inverted is not true or false");
        }
        channel.inverted = *inverted;
    }
    return channel;
}

std::expected<Preset::Image, v3d::type::Failure> imageOf(const boost::json::value& value) {
    const boost::json::object* const object = value.if_object();
    if (object == nullptr) {
        return v3d::type::fail("an image is not an object");
    }
    Preset::Image image;
    for (const Told& told : { only(*object, { "name", "tags", "channels", "constants" }, "an image"), textInto(*object, "name", &image.name) }) {
        if (!told) {
            return std::unexpected(told.error());
        }
    }
    if (object->contains("tags")) {
        const boost::json::array* const tags = v3d::asset::readArray(*object, "tags");
        const auto text = [](const boost::json::value& tag) { return tag.is_string(); };
        if (tags == nullptr || !std::ranges::all_of(*tags, text)) {
            return v3d::type::fail("the tags of the image " + image.name + " are not a list of strings");
        }
        for (const boost::json::value& tag : *tags) {
            image.tags.emplace_back(tag.get_string());
        }
    }
    const boost::json::array* const channels = v3d::asset::readArray(*object, "channels");
    if (channels == nullptr) {
        return v3d::type::fail("the image " + image.name + " has no list of channels");
    }
    for (const boost::json::value& each : *channels) {
        const std::expected<Preset::Channel, v3d::type::Failure> channel = channelOf(each);
        if (!channel) {
            return v3d::type::fail("the image " + image.name + ": " + channel.error().reason);
        }
        image.channels.push_back(*channel);
    }
    if (object->contains("constants")) {
        const boost::json::object* const constants = v3d::asset::readObject(*object, "constants");
        if (constants == nullptr) {
            return v3d::type::fail("the constants of the image " + image.name + " are not an object");
        }
        for (const auto& constant : *constants) {
            const std::optional<double> number = v3d::asset::readNumber(*constants, constant.key());
            if (!number) {
                return v3d::type::fail("the constant " + std::string(constant.key()) + " of the image " + image.name + " is not a number");
            }
            image.constants.emplace(constant.key(), static_cast<float>(*number));
        }
    }
    return image;
}

/** What is wrong with what a channel feeds. **/
std::optional<std::string> faultOf(const Preset::Channel& channel) {
    if (channel.input.empty()) {
        return channel.holds.empty() ? std::optional("has a channel that neither feeds an input nor says what it holds") : std::nullopt;
    }
    const Parameter* const input = openPbrInput(channel.input);
    if (input == nullptr) {
        return "feeds " + channel.input + ", which OpenPBR Surface does not have";
    }
    const bool colour = input->type == Type::Color3;
    if (!colour && input->type != Type::Float && !isNormal(channel.input)) {
        return "feeds " + channel.input + ", which no image can";
    }
    if (input->type != Type::Float && channel.part != Texture::Channel::All) {
        return "feeds " + channel.input + " from one channel, and it takes three";
    }
    if (isNormal(channel.input) && channel.inverted) {
        return "inverts a normal";
    }
    if (colour == channel.colourSpace.empty()) {
        return colour ? "states no colour space for " + channel.input : "states a colour space for " + channel.input + ", which is not a colour";
    }
    return std::nullopt;
}

/** What is wrong with one image, apart from its names. **/
std::vector<std::string> faultsOf(const Preset::Image& image, const std::string& type) {
    std::vector<std::string> faults;
    if (image.channels.empty()) {
        faults.emplace_back("has no channels");
    }
    std::set<Texture::Channel> parts;
    for (const Preset::Channel& channel : image.channels) {
        if (const std::optional<std::string> fault = faultOf(channel)) {
            faults.push_back(*fault);
        }
        if (!parts.insert(channel.part).second) {
            faults.emplace_back("has two channels in one part");
        }
    }
    const bool alpha = parts.contains(Texture::Channel::Alpha);
    // the whole image is its red, green and blue, so only an alpha can stand beside it
    if (parts.contains(Texture::Channel::All) && parts.size() > (alpha ? 2U : 1U)) {
        faults.emplace_back("has a channel within its whole image");
    }
    if (alpha && (type == "exr" || type == "jpg" || type == "jpeg" || type == "hdr")) {
        faults.push_back("has an alpha, which a file of type " + type + " multiplies into the colour or does not hold");
    }
    for (const Preset::Channel& channel : image.channels) {
        if (type == "hdr" && !channel.colourSpace.empty() && channel.colourSpace != "lin_rec709_scene") {
            faults.push_back("holds " + channel.input + " in " + channel.colourSpace + ", and a file of type hdr is always in lin_rec709_scene");
        }
    }
    for (const auto& [name, value] : image.constants) {
        const Parameter* const input = openPbrInput(name);
        if (input == nullptr || input->type != Type::Float || !std::isfinite(value)) {
            faults.push_back("has a constant " + name + ", which is not a number OpenPBR Surface takes");
        }
    }
    return faults;
}

/** What is wrong with the names the images are written with: each must read back as itself. **/
std::vector<std::string> misread(const Preset& preset) {
    static constexpr std::string_view SAMPLE = "Sample";
    static constexpr int TILE = 1011;
    std::vector<std::string> faults;
    const internal::Names names(preset);
    for (std::size_t index = 0; index < preset.images.size(); index++) {
        const std::string& name = preset.images[index].name;
        for (const bool tiled : { false, true }) {
            const std::string file = internal::fileNameOf(preset, preset.images[index], std::string(SAMPLE), tiled ? TILE : 0);
            const std::optional<internal::Names::Place> place = names.place(file);
            if (!place || place->image != index || place->set != SAMPLE || place->tile != (tiled ? std::optional(TILE) : std::nullopt)) {
                faults.push_back(std::format("the image {} is written as {}, which does not read back as that image", name, file));
            }
        }
    }
    return faults;
}

boost::json::object documentOf(const Preset::Channel& channel) {
    boost::json::object document;
    const auto part = std::ranges::find(PARTS, channel.part, &std::pair<std::string_view, Texture::Channel>::second);
    if (part != PARTS.end()) {
        document["part"] = part->first;
    }
    for (const auto& [key, value] : { std::pair("input", &channel.input), std::pair("holds", &channel.holds), std::pair("colour_space", &channel.colourSpace) }) {
        if (!value->empty()) {
            document[key] = *value;
        }
    }
    if (channel.inverted) {
        document["inverted"] = true;
    }
    return document;
}

boost::json::object documentOf(const Preset::Image& image) {
    boost::json::object document { { "name", image.name } };
    if (!image.tags.empty()) {
        document["tags"] = boost::json::array(image.tags.begin(), image.tags.end());
    }
    boost::json::array channels;
    for (const Preset::Channel& channel : image.channels) {
        channels.push_back(documentOf(channel));
    }
    document["channels"] = channels;
    if (!image.constants.empty()) {
        boost::json::object constants;
        for (const auto& [name, value] : image.constants) {
            constants[name] = value;
        }
        document["constants"] = constants;
    }
    return document;
}

};  // namespace

std::expected<Preset, v3d::type::Failure> parsePreset(std::string_view text) {
    boost::system::error_code error;
    boost::json::value value = boost::json::parse(text, error);
    if (error || !value.is_object()) {
        return v3d::type::fail(error ? "it is not JSON: " + error.message() : "it is not a JSON object");
    }
    boost::json::object& document = value.get_object();
    if (v3d::asset::readString(document, "format") != FORMAT) {
        return v3d::type::fail("it is not a texture preset, whose format is " + std::string(FORMAT));
    }
    switch (v3d::asset::readForward(&document, kPresetVersion, {})) {
        case v3d::asset::Reading::Current:
        case v3d::asset::Reading::Migrated:
            break;
        case v3d::asset::Reading::Newer:
            return v3d::type::fail("a later version wrote it");
        case v3d::asset::Reading::Refused:
            return v3d::type::fail("it has no version that can be read");
    }
    Preset preset;
    std::string normals(OPENGL);
    for (const Told& told : { only(document, { "version", "format", "name", "description", "file", "tiled", "type", "normals", "images" }, "a preset"),
             textInto(document, "name", &preset.name), textInto(document, "description", &preset.description),
             textInto(document, "file", &preset.file), textInto(document, "tiled", &preset.tiled),
             textInto(document, "type", &preset.type), textInto(document, "normals", &normals) }) {
        if (!told) {
            return std::unexpected(told.error());
        }
    }
    if (normals != OPENGL && normals != DIRECTX) {
        return v3d::type::fail("normals is opengl or directx, and is " + normals);
    }
    preset.green = normals == DIRECTX ? Texture::Green::Down : Texture::Green::Up;
    const boost::json::array* const images = v3d::asset::readArray(document, "images");
    if (images == nullptr) {
        return v3d::type::fail("it has no list of images");
    }
    for (const boost::json::value& each : *images) {
        const std::expected<Preset::Image, v3d::type::Failure> image = imageOf(each);
        if (!image) {
            return std::unexpected(image.error());
        }
        preset.images.push_back(*image);
    }
    if (const std::vector<std::string> faults = check(preset); !faults.empty()) {
        return v3d::type::fail(faults.front());
    }
    return preset;
}

boost::json::object documentOf(const Preset& preset) {
    boost::json::object document { { "version", kPresetVersion }, { "format", FORMAT }, { "name", preset.name }, { "description", preset.description },
        { "file", preset.file }, { "tiled", preset.tiled }, { "type", preset.type },
        { "normals", preset.green == Texture::Green::Down ? DIRECTX : OPENGL } };
    boost::json::array images;
    for (const Preset::Image& image : preset.images) {
        images.push_back(documentOf(image));
    }
    document["images"] = images;
    return document;
}

std::vector<std::string> check(const Preset& preset) {
    std::vector<std::string> faults;
    if (preset.name.empty()) {
        faults.emplace_back("it has no name");
    }
    if (!v3d::image::production::writes(preset.type)) {
        faults.push_back("no image is written as " + preset.type);
    }
    if (preset.images.empty()) {
        faults.emplace_back("it has no images");
    }
    for (const Preset::Image& image : preset.images) {
        for (const std::string& fault : faultsOf(image, preset.type)) {
            faults.push_back("the image " + image.name + " " + fault);
        }
        // two images may feed one input, since a set can hold a value both packed and alone
        std::set<std::string> fed;
        for (const Preset::Channel& channel : image.channels) {
            if (!channel.input.empty() && !fed.insert(channel.input).second) {
                faults.push_back("the image " + image.name + " feeds " + channel.input + " from two channels");
            }
        }
    }
    faults.append_range(misread(preset));
    return faults;
}

};  // namespace v3d::material::textures
