/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/material/textures/internal/Writer.h>

#include <api/asset/Writer.h>
#include <api/colour/Config.h>
#include <api/colour/Transform.h>
#include <api/image/Channels.h>
#include <api/image/Image.h>
#include <api/image/production/Encode.h>
#include <api/image/production/Picture.h>
#include <api/image/production/Read.h>
#include <api/image/Writer.h>
#include <api/material/Constant.h>
#include <api/material/Input.h>
#include <api/material/Material.h>
#include <api/material/OpenPbr.h>
#include <api/material/textures/Destination.h>
#include <api/material/textures/internal/Names.h>
#include <api/material/textures/internal/Pixels.h>
#include <api/material/textures/Preset.h>
#include <api/material/textures/Written.h>
#include <api/material/Texture.h>
#include <api/material/Type.h>
#include <api/type/Failure.h>

#include <algorithm>
#include <cstddef>
#include <expected>
#include <format>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include <boost/filesystem/directory.hpp>
#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/system/error_code.hpp>
#include <glm/common.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::material::textures::internal {

namespace {

using v3d::image::Image;
using Failed = v3d::type::Failure;

/** The floats of a colour or a normal. **/
constexpr std::size_t THREE = 3;

/** A normal map's value for a normal along the surface's own. **/
constexpr glm::vec3 FLAT { 0.5F, 0.5F, 1.0F };

/** The space a colour image is in when neither its texture nor its file says. **/
constexpr std::string_view UNSTATED = "srgb_rec709_scene";

/** The space of values that are not colours. **/
constexpr std::string_view DATA = "data";

/** Whether an input's values are three floats rather than one. **/
bool wide(const std::string& input) {
    const Parameter* const found = openPbrInput(input);
    return found != nullptr && found->type != Type::Float;
}

/** The channel of a pixel that a part of an image is. The whole of it starts at the first. **/
std::size_t placeOf(Texture::Channel part) {
    switch (part) {
        case Texture::Channel::All:
        case Texture::Channel::Red:
            return 0;
        case Texture::Channel::Green:
            return 1;
        case Texture::Channel::Blue:
            return 2;
        case Texture::Channel::Alpha:
            return THREE;
    }
    return 0;
}

/** Whether a texture lies on the surface as one with nothing set does. **/
bool placedPlainly(const Texture& texture) {
    return texture.uvs.empty() && texture.offset == glm::vec2(0.0F) && texture.rotation == 0.0F && texture.uvScale == glm::vec2(1.0F);
}

};  // namespace

Writer::Writer(const Material& material, const Preset& preset, const v3d::colour::Config& colours) :
    material_(&material),
    inputs_(material.surface ? &material.surface->inputs : nullptr),
    preset_(&preset),
    colours_(&colours) {
}

std::expected<Written, Failed> Writer::write(const Destination& destination) {
    if (!material_->surface || material_->surface->definition != kOpenPbrSurface) {
        return v3d::type::fail("the surface of the material " + material_->name + " is not OpenPBR Surface, which a texture set is written from");
    }
    if (const std::vector<std::string> faults = check(*preset_); !faults.empty()) {
        return v3d::type::fail("the preset " + preset_->name + " cannot be written by: " + faults.front());
    }
    for (const Preset::Image& image : preset_->images) {
        if (const std::expected<void, Failed> made = encode(image, destination); !made) {
            return std::unexpected(made.error());
        }
    }
    if (encoded_.empty()) {
        return v3d::type::fail("no texture of the material " + material_->name + " feeds an image of the preset " + preset_->name);
    }
    noteLeft();
    boost::system::error_code error;
    boost::filesystem::create_directories(destination.directory, error);
    if (error) {
        return v3d::type::fail(destination.directory.string() + " cannot be made: " + error.message());
    }
    for (const Encoded& each : encoded_) {
        if (const std::expected<void, Failed> done = v3d::asset::writeFile(each.file, each.bytes); !done) {
            return std::unexpected(done.error());
        }
        written_.files.push_back(each.file);
    }
    return written_;
}

const Texture* Writer::textureOf(const std::string& input) const {
    const auto found = inputs_->find(input);
    return found == inputs_->end() ? nullptr : std::get_if<Texture>(&found->second);
}

std::expected<Writer::Tiles, Failed> Writer::tilesOf(const Texture& texture) {
    const boost::filesystem::path file(texture.file);
    const std::string name = file.filename().string();
    const std::size_t at = name.find(UDIM);
    if (at == std::string::npos) {
        return Tiles { { 0, file } };
    }
    static constexpr int FIRST = 1001;
    static constexpr int LAST = 1100;
    Tiles tiles;
    boost::system::error_code error;
    for (int tile = FIRST; tile <= LAST; tile++) {
        const boost::filesystem::path each = file.parent_path() / replaced(name, UDIM, std::to_string(tile));
        if (boost::filesystem::is_regular_file(each, error)) {
            tiles.emplace(tile, each);
        }
    }
    if (tiles.empty()) {
        return v3d::type::fail(texture.file + " has no tiles");
    }
    return tiles;
}

std::expected<Writer::Fed, Failed> Writer::fedInto(const Preset::Image& image) const {
    Fed fed;
    for (const Preset::Channel& channel : image.channels) {
        const Texture* const texture = textureOf(channel.input);
        // the first image to hold an input is the one that holds it when the set is read
        if (texture == nullptr || held_.contains(channel.input)) {
            continue;
        }
        const std::expected<Tiles, Failed> files = tilesOf(*texture);
        if (!files) {
            return std::unexpected(files.error());
        }
        fed.emplace(channel.input, *files);
    }
    return fed;
}

std::expected<void, Failed> Writer::encode(const Preset::Image& image, const Destination& destination) {
    const std::expected<Fed, Failed> fed = fedInto(image);
    if (!fed) {
        return std::unexpected(fed.error());
    }
    if (fed->empty()) {
        return {};
    }
    std::set<int> tiles;
    for (const auto& [input, files] : *fed) {
        for (const auto& [tile, file] : files) {
            tiles.insert(tile);
        }
    }
    // an image with no tiles is on every tile of the ones it is packed with
    if (tiles.size() > 1) {
        tiles.erase(0);
    }
    for (const Preset::Channel& channel : image.channels) {
        held_.insert(channel.input);
    }
    for (const int tile : tiles) {
        for (const auto& [input, files] : *fed) {
            if (!files.contains(tile) && !files.contains(0)) {
                written_.notes.push_back(std::format("{} has no tile {}, which holds the input's default", input, tile));
            }
        }
        const std::expected<Pictures, Failed> pictures = picturesOf(*fed, tile);
        if (!pictures) {
            return std::unexpected(pictures.error());
        }
        const boost::filesystem::path file = destination.directory / fileNameOf(*preset_, image, destination.set, tile);
        const Preset::Image ruled = ruledFor(image, file);
        const std::expected<boost::shared_ptr<Image>, Failed> made = compose(ruled, *pictures);
        if (!made) {
            return v3d::type::fail("the image " + image.name + " cannot be made: " + made.error().reason);
        }
        const v3d::image::Encoded bytes = v3d::image::production::encode(**made, preset_->type, statedFor(ruled, file));
        if (!bytes) {
            return v3d::type::fail("the image " + image.name + " cannot be written: " + bytes.error().reason);
        }
        encoded_.push_back({ .file = file, .bytes = *bytes });
    }
    return {};
}

Preset::Image Writer::ruledFor(const Preset::Image& image, const boost::filesystem::path& file) const {
    Preset::Image out = image;
    const std::string space = colours_->ruledSpace(file.generic_string());
    for (Preset::Channel& channel : out.channels) {
        if (!space.empty() && !channel.colourSpace.empty()) {
            channel.colourSpace = space;
        }
    }
    return out;
}

std::string Writer::statedFor(const Preset::Image& image, const boost::filesystem::path& file) const {
    std::string space(DATA);
    for (const Preset::Channel& channel : image.channels) {
        space = channel.colourSpace.empty() ? space : channel.colourSpace;
    }
    const bool nameless = space == colours_->ruledSpace(file.generic_string()) && colours_->spaceOf(space).empty();
    return nameless ? std::string() : space;
}

std::expected<Writer::Pictures, Failed> Writer::picturesOf(const Fed& fed, int tile) {
    Pictures pictures;
    for (const auto& [input, files] : fed) {
        auto found = files.find(tile);
        if (found == files.end()) {
            found = files.find(0);
        }
        if (found == files.end()) {
            continue;
        }
        std::expected<v3d::image::production::Picture, Failed> picture = v3d::image::production::read(found->second.string());
        if (!picture) {
            return std::unexpected(picture.error());
        }
        v3d::image::unpremultiply(picture->image.get());
        pictures.emplace(input, *picture);
    }
    return pictures;
}

std::expected<boost::shared_ptr<Image>, Failed> Writer::blank(const Preset::Image& image, const Pictures& pictures) const {
    const glm::uvec2 size = pictures.begin()->second.header.size;
    Image::ChannelType type = Image::ChannelType::Integer8;
    for (const auto& [input, picture] : pictures) {
        if (picture.header.size != size) {
            return v3d::type::fail(std::format("{} is {} by {}, and {} is {} by {}", pictures.begin()->first, size.x, size.y, input,
                picture.header.size.x, picture.header.size.y));
        }
        type = std::max(type, picture.image->channelType());
    }
    if (preset_->type == "exr" || preset_->type == "hdr") {
        // as deep as the integers they are made from
        type = type == Image::ChannelType::Integer16 ? Image::ChannelType::Float : std::max(type, Image::ChannelType::Half);
    }
    const auto feeds = [&image, &pictures](Texture::Channel part) {
        return std::ranges::any_of(image.channels, [&](const Preset::Channel& channel) { return channel.part == part && pictures.contains(channel.input); });
    };
    Image::Format format = Image::Format::RGB;
    if (feeds(Texture::Channel::Alpha)) {
        format = Image::Format::RGBA;
    } else if (image.channels.size() == 1 && image.channels.front().part == Texture::Channel::All && !wide(image.channels.front().input)) {
        format = Image::Format::Grey;
    }
    return boost::make_shared<Image>(size, format, type);
}

std::expected<boost::shared_ptr<Image>, Failed> Writer::compose(const Preset::Image& image, const Pictures& pictures) const {
    std::expected<boost::shared_ptr<Image>, Failed> made = blank(image, pictures);
    if (!made) {
        return made;
    }
    Image* const into = made->get();
    const auto channels = static_cast<std::size_t>(into->format());
    const std::size_t pixels = static_cast<std::size_t>(into->width()) * into->height();
    for (const Preset::Channel& channel : image.channels) {
        const std::size_t first = placeOf(channel.part);
        if (first >= channels) {
            continue;
        }
        const auto picture = pictures.find(channel.input);
        const std::expected<std::vector<float>, Failed> values = valuesOf(channel, picture == pictures.end() ? nullptr : &picture->second, pixels);
        if (!values) {
            return std::unexpected(values.error());
        }
        const std::size_t width = values->size() / std::max<std::size_t>(pixels, 1);
        // a number that is the whole of an image is in each of its colours
        const std::size_t planes = channel.part == Texture::Channel::All ? std::min(channels, THREE) : 1;
        for (std::size_t plane = 0; plane < planes; plane++) {
            writeChannel(std::span(*values).subspan(width == 1 ? 0 : plane), { .channel = first + plane, .stride = width }, into);
        }
    }
    return made;
}

std::expected<std::vector<float>, Failed> Writer::valuesOf(const Preset::Channel& channel, const v3d::image::production::Picture* picture, std::size_t pixels) const {
    std::vector<float> values;
    if (picture == nullptr) {
        std::expected<std::vector<float>, Failed> constant = constantOf(channel, pixels);
        if (!constant) {
            return constant;
        }
        values = std::move(*constant);
    } else {
        const Texture& texture = *textureOf(channel.input);
        values = readBy(texture, *picture, wide(channel.input) ? THREE : 1);
        if (isNormal(channel.input)) {
            turn(texture, &values);
        } else if (!channel.colourSpace.empty()) {
            std::string from = texture.colourSpace.empty() ? picture->header.colourSpace : texture.colourSpace;
            from = from.empty() ? std::string(UNSTATED) : from;
            if (const std::expected<void, Failed> converted = convert(from, channel.colourSpace, &values); !converted) {
                return std::unexpected(converted.error());
            }
        }
    }
    if (channel.inverted) {
        std::ranges::transform(values, values.begin(), [](float value) { return 1.0F - value; });
    }
    return values;
}

void Writer::turn(const Texture& texture, std::vector<float>* normals) const {
    const float green = texture.green == preset_->green ? texture.normalScale : -texture.normalScale;
    for (std::size_t at = 0; at + 1 < normals->size(); at += THREE) {
        (*normals)[at] = 0.5F + (((*normals)[at] - 0.5F) * texture.normalScale);
        (*normals)[at + 1] = 0.5F + (((*normals)[at + 1] - 0.5F) * green);
    }
}

std::expected<std::vector<float>, Failed> Writer::constantOf(const Preset::Channel& channel, std::size_t pixels) const {
    // white is no occlusion, and the whole of any other weight
    if (channel.input.empty()) {
        return std::vector<float>(pixels, 1.0F);
    }
    const auto found = inputs_->find(channel.input);
    const Constant* const set = found == inputs_->end() ? nullptr : std::get_if<Constant>(&found->second);
    const Value value = set != nullptr ? set->value : openPbrInput(channel.input)->value;
    if (const float* const number = std::get_if<float>(&value)) {
        return std::vector<float>(pixels, *number);
    }
    const glm::vec3* const three = std::get_if<glm::vec3>(&value);
    const glm::vec3 each = isNormal(channel.input) || three == nullptr ? FLAT : *three;
    std::vector<float> values;
    values.reserve(pixels * THREE);
    for (std::size_t pixel = 0; pixel < pixels; pixel++) {
        values.insert(values.end(), { each.x, each.y, each.z });
    }
    if (!channel.colourSpace.empty()) {
        const std::string from = set == nullptr || set->colourSpace.empty() ? colours_->workingSpace() : set->colourSpace;
        if (const std::expected<void, Failed> converted = convert(from, channel.colourSpace, &values); !converted) {
            return std::unexpected(converted.error());
        }
    }
    return values;
}

std::vector<float> Writer::readBy(const Texture& texture, const v3d::image::production::Picture& picture, std::size_t width) {
    const std::size_t pixels = static_cast<std::size_t>(picture.image->width()) * picture.image->height();
    std::vector<float> values(pixels * width);
    for (std::size_t component = 0; component < width; component++) {
        const std::size_t from = width == 1 ? placeOf(texture.channel) : component;
        readChannel(*picture.image, from, std::span(values).subspan(component), width);
        const auto place = static_cast<int>(component);
        // a value neither scaled nor moved is kept to the bit
        if (texture.scale[place] != 1.0F || texture.bias[place] != 0.0F) {
            for (std::size_t at = component; at < values.size(); at += width) {
                values[at] = (values[at] * texture.scale[place]) + texture.bias[place];
            }
        }
    }
    return values;
}

std::expected<void, Failed> Writer::convert(const std::string& from, const std::string& to, std::vector<float>* values) const {
    if (from == to) {
        return {};
    }
    for (const std::string& space : { from, to }) {
        const std::expected<bool, Failed> data = colours_->data(space);
        if (!data) {
            return std::unexpected(data.error());
        }
        if (*data) {
            return {};
        }
    }
    const std::expected<v3d::colour::Transform, Failed> into = colours_->input(from);
    if (!into) {
        return std::unexpected(into.error());
    }
    const std::expected<v3d::colour::Transform, Failed> out = colours_->outputIn(to);
    if (!out) {
        return std::unexpected(out.error());
    }
    into->apply(values->data(), values->size() / THREE, THREE);
    out->apply(values->data(), values->size() / THREE, THREE);
    return {};
}

void Writer::noteLeft() {
    std::map<std::string, float> constants;
    for (const Preset::Image& image : preset_->images) {
        const auto textured = [this](const Preset::Channel& channel) { return textureOf(channel.input) != nullptr; };
        if (std::ranges::any_of(image.channels, textured)) {
            constants.insert(image.constants.begin(), image.constants.end());
        }
    }
    for (const auto& [name, input] : *inputs_) {
        if (const Texture* const texture = std::get_if<Texture>(&input)) {
            if (!held_.contains(name)) {
                written_.notes.push_back(name + " is left out, because the preset " + preset_->name + " has no image for it");
            } else if (!placedPlainly(*texture)) {
                written_.notes.push_back(name + " is placed on the surface, which the set does not say");
            }
            continue;
        }
        const auto given = constants.find(name);
        const Constant* const constant = std::get_if<Constant>(&input);
        const bool same = constant != nullptr && given != constants.end() && constant->value == Value(given->second);
        if (same || (constant != nullptr && held_.contains(name))) {
            continue;
        }
        const std::string kind = constant != nullptr ? "a constant" : "fed by no texture";
        written_.notes.push_back(std::format("{} is left out, because it is {} and the set holds images", name, kind));
    }
}

};  // namespace v3d::material::textures::internal
