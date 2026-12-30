/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Reader.h"

#include <api/image/Image.h>
#include <api/image/production/layer/Attributes.h>
#include <api/image/production/layer/Mask.h>
#include <api/image/production/layer/Omission.h>
#include <api/image/production/layer/Painting.h>
#include <api/image/production/layer/internal/Blend.h>
#include <api/image/production/layer/internal/Bounds.h>
#include <api/image/production/layer/internal/Cursor.h>
#include <api/image/production/layer/internal/Extent.h>
#include <api/image/production/layer/internal/MaskChoice.h>
#include <api/image/production/layer/internal/Record.h>
#include <api/image/production/layer/internal/Records.h>
#include <api/image/production/layer/internal/Tag.h>
#include <api/image/production/layer/internal/Unpack.h>
#include <api/type/Failure.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <expected>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <glm/vec2.hpp>

namespace v3d::image::production::layer::internal {

namespace {

/** The numbers a file gives its colour modes. **/
constexpr std::uint16_t GREY = 1;
constexpr std::uint16_t RGB = 3;

/** The value of a channel that is one, or fully opaque. **/
template <typename Value>
constexpr Value ONE = std::is_floating_point_v<Value> ? Value { 1 } : std::numeric_limits<Value>::max();

/** Why a file of another colour mode is not read. **/
std::string refusalOf(std::uint16_t mode) {
    constexpr std::string_view names[] = { "bitmap", "grey", "indexed", "RGB", "CMYK", "", "", "multichannel", "duotone", "Lab" };
    const std::string_view name = mode < std::size(names) ? names[mode] : std::string_view();
    const std::string said = name.empty() ? "of the unknown colour mode " + std::to_string(mode) : (name == "indexed" ? "an " : "a ") + std::string(name) + " file";
    return "it is " + said + ", and only RGB and grey are read";
}

/** The type of channels of so many bits, or nothing for a number no type has. **/
std::optional<Image::ChannelType> typeOf(std::uint16_t bits) {
    switch (bits) {
    case 8:
        return Image::ChannelType::Integer8;
    case 16:
        return Image::ChannelType::Integer16;
    case 32:
        return Image::ChannelType::Float;
    default:
        return std::nullopt;
    }
}

/** Put a channel's samples into one of an image's channels. **/
void place(std::span<const std::uint8_t> plane, std::size_t channel, Image * image) {
    const std::size_t width = image->channelBytes();
    const std::size_t step = static_cast<std::size_t>(image->format()) * width;
    std::size_t to = channel * width;
    for (std::size_t from = 0; from < plane.size(); from += width) {
        std::memcpy(image->data() + to, &plane[from], width);
        to += step;
    }
}

template <typename Value>
void fillAlpha(Image * image) {
    const std::span<Value> values = image->values<Value>();
    for (std::size_t i = 3; i < values.size(); i += 4) {
        values[i] = ONE<Value>;
    }
}

/** What is left of a mask's value at a density, both from 0 to 1. **/
float soften(float value, float density) {
    return 1.0F - (density * (1.0F - value));
}

template <typename Value>
void soften(float density, Image * image) {
    constexpr auto one = static_cast<float>(ONE<Value>);
    for (Value & value : image->values<Value>()) {
        const float held = soften(static_cast<float>(value) / one, density) * one;
        if constexpr (std::is_floating_point_v<Value>) {
            value = held;
        } else {
            value = static_cast<Value>(std::lround(held));  // checked: from 0 to one, as value and density are
        }
    }
}

/** Call a function template's instance for the type of an image's channels. **/
template <typename Action>
void byType(const Image & image, const Action & action) {
    switch (image.channelType()) {
    case Image::ChannelType::Integer8:
        action(std::uint8_t {});
        break;
    case Image::ChannelType::Integer16:
        action(std::uint16_t {});
        break;
    case Image::ChannelType::Half:
    case Image::ChannelType::Float:
        action(float {});
        break;
    }
}

glm::uvec2 sizeOf(const Bounds & bounds) {
    return { static_cast<std::uint32_t>(bounds.width()), static_cast<std::uint32_t>(bounds.height()) };
}

};  // namespace

Reader::Reader(std::span<const std::uint8_t> bytes) : bytes_(bytes) {
}

std::expected<Painting, v3d::type::Failure> Reader::read() {
    Cursor cursor(bytes_);
    Status done = header(&cursor);
    if (!done) {
        return std::unexpected(std::move(done.error()));
    }
    const std::expected<std::span<const std::uint8_t>, v3d::type::Failure> held = records(&cursor);
    if (!held) {
        return std::unexpected(held.error());
    }
    if (!held->empty()) {
        done = layers(Cursor(*held));
        if (!done) {
            return std::unexpected(std::move(done.error()));
        }
    }
    return std::move(painting_);
}

Reader::Status Reader::header(Cursor * cursor) {
    constexpr std::uint64_t reserved = 6;
    if (cursor->key() != "8BPS") {
        return v3d::type::fail("it is neither a PSD nor a PSB");
    }
    const std::uint16_t version = cursor->u16();
    cursor->take(reserved);
    cursor->u16();
    const std::uint32_t height = cursor->u32();
    const std::uint32_t width = cursor->u32();
    const std::uint16_t bits = cursor->u16();
    const std::uint16_t mode = cursor->u16();
    if (!cursor->good()) {
        return v3d::type::fail("its header is cut short");
    }
    if (version != 1 && version != 2) {
        return v3d::type::fail("it is of the unknown version " + std::to_string(version));
    }
    if (mode != GREY && mode != RGB) {
        return v3d::type::fail(refusalOf(mode));
    }
    const std::optional<Image::ChannelType> type = typeOf(bits);
    if (!type) {
        return v3d::type::fail("its channels are of " + std::to_string(bits) + " bits, and only 8, 16 and 32 are read");
    }
    if (width == 0 || height == 0 || width > LARGEST || height > LARGEST) {
        return v3d::type::fail("its canvas is " + std::to_string(width) + " by " + std::to_string(height) + " pixels");
    }
    wide_ = version == 2;
    colours_ = mode == GREY ? 1 : 3;
    painting_.size = { width, height };
    painting_.type = *type;
    return {};
}

std::expected<std::span<const std::uint8_t>, v3d::type::Failure> Reader::records(Cursor * cursor) const {
    constexpr std::size_t padding = 4;
    // the colour table and the resources
    cursor->take(cursor->u32());
    cursor->take(cursor->u32());
    Cursor section(cursor->take(wide_ ? cursor->u64() : cursor->u32()));
    if (!cursor->good()) {
        return v3d::type::fail("it ends before its layers do");
    }
    if (section.left() == 0) {
        return std::span<const std::uint8_t>();
    }
    const std::span<const std::uint8_t> held = section.take(wide_ ? section.u64() : section.u32());
    if (!section.good()) {
        return v3d::type::fail("it ends before its layers do");
    }
    if (!held.empty() || section.left() < 4) {
        return held;
    }
    // the settings of the mask that every layer has in common
    section.take(section.u32());
    while (section.left() >= TAG_BYTES) {
        const std::expected<Tag, v3d::type::Failure> tag = readTag(&section, wide_, padding);
        if (!tag) {
            return std::unexpected(tag.error());
        }
        if ((tag->key == "Lr16" || tag->key == "Lr32" || tag->key == "Layr") && !tag->data.empty()) {
            return tag->data;
        }
    }
    return std::span<const std::uint8_t>();
}

Reader::Status Reader::layers(Cursor cursor) {
    // a negative count says that the merged picture has an alpha
    const int count = std::abs(static_cast<int>(cursor.i16()));
    std::vector<Record> held;
    for (int i = 0; i < count; ++i) {
        std::expected<Record, v3d::type::Failure> record = readRecord(&cursor, wide_);
        if (!record) {
            return std::unexpected(std::move(record.error()));
        }
        held.push_back(std::move(*record));
    }
    for (const Record & record : held) {
        Status added = add(record, &cursor);
        if (!added) {
            added.error().reason = "layer \"" + record.name + "\": " + added.error().reason;
            return added;
        }
    }
    if (!open_.empty()) {
        return v3d::type::fail("it holds the end of a group and not its start");
    }
    return {};
}

Reader::Status Reader::add(const Record & record, Cursor * cursor) {
    Attributes said = attributes(record);
    const std::optional<MaskChoice> choice = chooseMask(record, &said.omissions);
    const std::expected<Planes, v3d::type::Failure> unpacked = planes(record, choice, cursor);
    if (!unpacked) {
        return std::unexpected(unpacked.error());
    }
    if (record.section == Record::Section::GroupEnd) {
        Attributes group;
        if (!open_.empty()) {
            group.group = open_.back();
        }
        open_.push_back(painting_.groups.size());
        painting_.groups.push_back(std::move(group));
        return {};
    }
    if (choice) {
        std::expected<Mask, v3d::type::Failure> held = mask(*choice, *unpacked);
        if (!held) {
            return std::unexpected(std::move(held.error()));
        }
        said.mask = std::move(*held);
    }
    if (record.section != Record::Section::Layer) {
        if (open_.empty()) {
            return v3d::type::fail("it is the start of a group that has no end");
        }
        Attributes & group = painting_.groups[open_.back()];
        said.group = group.group;
        group = std::move(said);
        open_.pop_back();
        return {};
    }
    if (!open_.empty()) {
        said.group = open_.back();
    }
    std::expected<boost::shared_ptr<Image>, v3d::type::Failure> image = pixels(record, *unpacked);
    if (!image) {
        return std::unexpected(std::move(image.error()));
    }
    painting_.layers.push_back({ .attributes = std::move(said), .place = { record.bounds.left, record.bounds.top }, .pixels = std::move(*image) });
    return {};
}

std::expected<Reader::Planes, v3d::type::Failure> Reader::planes(const Record & record, const std::optional<MaskChoice> & choice, Cursor * cursor) const {
    Planes out;
    for (const Record::Channel & channel : record.channels) {
        const std::span<const std::uint8_t> data = cursor->take(channel.length);
        if (!cursor->good()) {
            return v3d::type::fail("the file ends before its pixels do");
        }
        const bool painted = channel.id == ALPHA || (channel.id >= 0 && channel.id < colours_);
        if (!painted && (!choice || channel.id != choice->channel)) {
            continue;
        }
        const Bounds & bounds = painted ? record.bounds : choice->bounds;
        if (bounds.empty()) {
            continue;
        }
        if (bounds.width() > LARGEST || bounds.height() > LARGEST) {
            return v3d::type::fail("it is " + std::to_string(bounds.width()) + " by " + std::to_string(bounds.height()) + " pixels");
        }
        std::expected<std::vector<std::uint8_t>, v3d::type::Failure> samples = unpack(data, extentOf(bounds), wide_);
        if (!samples) {
            return std::unexpected(std::move(samples.error()));
        }
        out.insert_or_assign(channel.id, std::move(*samples));
    }
    return out;
}

Attributes Reader::attributes(const Record & record) {
    constexpr float full = 255.0F * 255.0F;
    Attributes out;
    out.id = record.id;
    out.name = record.name;
    out.visible = !record.hidden;
    out.opacity = static_cast<float>(record.opacity * record.fill) / full;
    out.blend = blendOf(record.groupBlend.empty() ? record.blend : record.groupBlend);
    if (record.clipped) {
        out.omissions.push_back(Omission::Clipping);
    }
    if (record.adjustment) {
        out.omissions.push_back(Omission::Adjustment);
    }
    if (record.filled && record.bounds.empty()) {
        out.omissions.push_back(Omission::Fill);
    }
    if (record.artboard) {
        out.omissions.push_back(Omission::Artboard);
    }
    if (record.effects.value_or(record.oldEffects)) {
        out.omissions.push_back(Omission::Effects);
    }
    return out;
}

std::expected<boost::shared_ptr<Image>, v3d::type::Failure> Reader::pixels(const Record & record, const Planes & planes) const {
    if (record.bounds.empty()) {
        return boost::shared_ptr<Image>();
    }
    for (std::int16_t colour = 0; colour < colours_; ++colour) {
        if (!planes.contains(colour)) {
            return v3d::type::fail("it has a size, and not every colour");
        }
    }
    boost::shared_ptr<Image> out = boost::make_shared<Image>(sizeOf(record.bounds), Image::Format::RGBA, painting_.type);
    for (std::int16_t channel = 0; channel < 3; ++channel) {
        place(planes.at(std::min<std::int16_t>(channel, static_cast<std::int16_t>(colours_ - 1))), static_cast<std::size_t>(channel), out.get());
    }
    const Planes::const_iterator alpha = planes.find(ALPHA);
    if (alpha != planes.end()) {
        place(alpha->second, 3, out.get());
    } else {
        byType(*out, [&out]<typename Value>(Value /*type*/) { fillAlpha<Value>(out.get()); });
    }
    return out;
}

std::expected<Mask, v3d::type::Failure> Reader::mask(const MaskChoice & choice, const Planes & planes) const {
    constexpr float full = 255.0F;
    const float density = static_cast<float>(choice.density) / full;
    Mask out;
    out.place = { choice.bounds.left, choice.bounds.top };
    out.outside = soften(static_cast<float>(choice.outside) / full, density);
    out.enabled = choice.enabled;
    if (choice.bounds.empty()) {
        return out;
    }
    const Planes::const_iterator held = planes.find(choice.channel);
    if (held == planes.end()) {
        return v3d::type::fail("its mask has a size and no pixels");
    }
    out.pixels = boost::make_shared<Image>(sizeOf(choice.bounds), Image::Format::Grey, painting_.type);
    place(held->second, 0, out.pixels.get());
    if (choice.density < 255) {
        byType(*out.pixels, [&out, density]<typename Value>(Value /*type*/) { soften<Value>(density, out.pixels.get()); });
    }
    return out;
}

Extent Reader::extentOf(const Bounds & bounds) const {
    std::size_t bytes = sizeof(std::uint8_t);
    if (painting_.type == Image::ChannelType::Integer16) {
        bytes = sizeof(std::uint16_t);
    } else if (painting_.type == Image::ChannelType::Float) {
        bytes = sizeof(float);
    }
    return { .width = bounds.width(), .height = bounds.height(), .sampleBytes = bytes };
}

};  // namespace v3d::image::production::layer::internal
