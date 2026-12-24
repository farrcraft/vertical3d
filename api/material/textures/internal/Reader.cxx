/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/material/textures/internal/Reader.h>

#include <api/colour/Config.h>
#include <api/image/Image.h>
#include <api/image/production/Header.h>
#include <api/image/production/Read.h>
#include <api/material/Constant.h>
#include <api/material/Input.h>
#include <api/material/textures/internal/Grouping.h>
#include <api/material/textures/internal/Names.h>
#include <api/material/textures/Preset.h>
#include <api/material/textures/Set.h>
#include <api/material/Texture.h>
#include <api/material/Type.h>
#include <api/type/Failure.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <iterator>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include <boost/filesystem/path.hpp>
#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

namespace v3d::material::textures::internal {

namespace {

constexpr std::string_view SRGB = "srgb_rec709_scene";

/** A tile's number that is also a common size. **/
constexpr int SIZE_TILE = 1024;

/** Whether an image of so many channels, as Header::channels counts them, has a part. **/
bool has(Texture::Channel part, std::uint32_t channels) {
    switch (part) {
        case Texture::Channel::All:
        case Texture::Channel::Red:
            return true;
        case Texture::Channel::Green:
        case Texture::Channel::Blue:
            return channels > 2;
        case Texture::Channel::Alpha:
            return channels == 2 || channels == 4;
    }
    return false;
}

/**
 * The space a file states, or empty for none. A png, a jpg and a bmp are said to be sRGB when they
 * state nothing, so one that is said to be sRGB is not known to state it.
 **/
std::string statedBy(const v3d::image::production::Header& header) {
    const bool assumed = header.kind == "png" || header.kind == "jpg" || header.kind == "bmp";
    return assumed && header.colourSpace == SRGB ? std::string() : header.colourSpace;
}

};  // namespace

Reader::Reader(const Grouping::Group& group, const v3d::colour::Config& colours) : group_(&group), colours_(&colours) {
    set_.name = group.name;
    set_.preset = group.preset->name;
}

Set Reader::read() {
    const std::vector<Preset::Image>& images = group_->preset->images;
    for (std::size_t image = 0; image < images.size(); image++) {
        const std::optional<Source> source = sourceOf(image);
        if (!source) {
            continue;
        }
        sources_.push_back(*source);
        feed(images[image], *source);
    }
    noteTiles();
    noteSizes();
    return set_;
}

std::optional<Reader::Source> Reader::sourceOf(std::size_t image) {
    std::map<std::string, Source> named;
    for (const Grouping::Member& member : group_->members) {
        if (member.place.image != image) {
            continue;
        }
        Source& source = named[member.place.pattern];
        source.file = member.file.parent_path() / member.place.pattern;
        source.green = member.place.green;
        source.tiles.emplace(member.place.tile.value_or(0), member);
    }
    for (auto each = named.begin(); each != named.end();) {
        readHeaders(&each->second);
        each = each->second.tiles.empty() ? named.erase(each) : std::next(each);
    }
    const auto most = std::ranges::max_element(named, {}, [](const auto& each) { return each.second.tiles.size(); });
    if (most == named.end()) {
        return std::nullopt;
    }
    for (const auto& [pattern, source] : named) {
        if (pattern != most->first) {
            set_.notes.push_back(pattern + " is left out, because " + most->first + " is the same image");
        }
    }
    return most->second;
}

void Reader::readHeaders(Source* source) {
    for (auto tile = source->tiles.begin(); tile != source->tiles.end();) {
        const std::expected<v3d::image::production::Header, v3d::type::Failure> header =
            v3d::image::production::readHeader(tile->second.file.string());
        if (header) {
            source->headers.emplace(tile->first, *header);
            ++tile;
        } else {
            set_.notes.push_back(tile->second.file.filename().string() + " is left out: " + header.error().reason);
            tile = source->tiles.erase(tile);
        }
    }
}

void Reader::feed(const Preset::Image& image, const Source& source) {
    const std::size_t before = set_.inputs.size();
    for (const Preset::Channel& channel : image.channels) {
        feed(channel, source);
    }
    if (set_.inputs.size() == before) {
        return;
    }
    for (const auto& [tile, member] : source.tiles) {
        set_.files.push_back(member.file);
    }
    for (const auto& [name, value] : image.constants) {
        set_.inputs.try_emplace(name, Constant { .type = Type::Float, .value = value });
    }
}

void Reader::feed(const Preset::Channel& channel, const Source& source) {
    const std::string named = source.file.filename().string();
    if (channel.input.empty()) {
        set_.notes.push_back(named + " holds " + channel.holds + ", which no input of OpenPBR Surface takes, so it is left out");
        return;
    }
    if (!has(channel.part, source.headers.begin()->second.channels)) {
        // an alpha is packed only when there is something to put in it
        if (channel.part != Texture::Channel::Alpha) {
            set_.notes.push_back(named + " has too few channels to hold " + channel.input);
        }
        return;
    }
    Texture texture { .file = source.file.generic_string(), .channel = channel.part };
    if (isNormal(channel.input)) {
        texture.green = source.green.value_or(group_->preset->green);
    } else if (!channel.colourSpace.empty()) {
        texture.colourSpace = spaceOf(channel, source);
    }
    if (channel.inverted) {
        texture.scale = glm::vec4(-1.0F);
        texture.bias = glm::vec4(1.0F);
    }
    const auto found = set_.inputs.find(channel.input);
    if (found != set_.inputs.end() && std::holds_alternative<Texture>(found->second)) {
        set_.notes.push_back(channel.input + " is not read from " + named + ", because "
            + boost::filesystem::path(std::get<Texture>(found->second).file).filename().string() + " holds it");
        return;
    }
    set_.inputs.insert_or_assign(channel.input, texture);
}

std::string Reader::spaceOf(const Preset::Channel& channel, const Source& source) {
    const std::string file = source.tiles.begin()->second.file.generic_string();
    const std::string named = source.tiles.begin()->second.file.filename().string();
    const v3d::image::production::Header& header = source.headers.begin()->second;
    std::string space = colours_->ruledSpace(file);
    std::string_view why = "as the colour configuration rules";
    if (space.empty()) {
        space = statedBy(header);
        why = "as the file states";
        for (const auto& [tile, other] : source.headers) {
            if (statedBy(other) != space) {
                set_.notes.push_back(source.tiles.at(tile).file.filename().string() + " does not state the space that " + named + " does, and is read as it is");
            }
        }
    }
    if (!space.empty()) {
        if (space != channel.colourSpace) {
            set_.notes.push_back(std::format("{} is read as {}, {}, in place of the preset's {}", named, space, why, channel.colourSpace));
        }
        return space;
    }
    const bool floats = header.type == v3d::image::Image::ChannelType::Half || header.type == v3d::image::Image::ChannelType::Float;
    if (header.unnamedSpace) {
        set_.notes.push_back(std::format("{} states a space that has no name, and is read as the preset's {}", named, channel.colourSpace));
    } else if (floats && channel.colourSpace == SRGB) {
        set_.notes.push_back(std::format("{} holds floats, which are linear as a rule, and is read as the preset's {}", named, channel.colourSpace));
    } else if (!header.colourSpace.empty() && header.colourSpace != channel.colourSpace) {
        set_.notes.push_back(std::format("{} may be in {}, and is read as the preset's {}", named, header.colourSpace, channel.colourSpace));
    }
    return channel.colourSpace;
}

void Reader::noteTiles() {
    std::set<int> tiles;
    for (const Source& source : sources_) {
        for (const auto& [tile, member] : source.tiles) {
            tiles.insert(tile);
        }
    }
    // zero is an image with no tiles, which covers every one
    tiles.erase(0);
    for (const Source& source : sources_) {
        if (source.tiles.contains(0)) {
            continue;
        }
        for (const int tile : tiles) {
            if (!source.tiles.contains(tile)) {
                set_.notes.push_back(std::format("{} has no tile {}", source.file.filename().string(), tile));
            }
        }
    }
    if (tiles.size() == 1 && tiles.contains(SIZE_TILE)) {
        set_.notes.push_back(std::format("{} in the names is read as a UDIM tile, not a size", SIZE_TILE));
    }
}

void Reader::noteSizes() {
    std::optional<glm::uvec2> first;
    std::string named;
    for (const Source& source : sources_) {
        for (const auto& [tile, header] : source.headers) {
            const std::string file = source.tiles.at(tile).file.filename().string();
            if (!first) {
                first = header.size;
                named = file;
            } else if (header.size != *first) {
                set_.notes.push_back(std::format("{} is {} by {}, and {} is {} by {}", file, header.size.x, header.size.y, named, first->x, first->y));
            }
        }
    }
}

};  // namespace v3d::material::textures::internal
