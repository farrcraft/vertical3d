/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Layers.h"

#include <api/image/Image.h>
#include <api/image/production/layer/Attributes.h>
#include <api/image/production/layer/BlendMode.h>
#include <api/image/production/layer/Layer.h>
#include <api/image/production/layer/Mask.h>
#include <api/image/production/layer/Omission.h>
#include <api/image/production/layer/Painting.h>
#include <vertical3d/src/scene/item/flat/Blend.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include "Layer.h"
#include "Tags.h"

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <glm/vec2.hpp>

namespace v3d::editor::scene::exchange::painted {

namespace {

namespace layer = v3d::image::production::layer;
using layer::BlendMode;
using v3d::image::Image;

/** Where a pixel lies on the canvas. It is wide enough that no place and offset can wrap. **/
using Place = glm::vec<2, std::int64_t>;

constexpr std::size_t CHANNELS = 4;
constexpr std::size_t ALPHA = 3;

/**
 * The mode a slot blends by, or nothing for one that no slot has.
 **/
std::optional<item::flat::Blend> blendOf(BlendMode mode) {
    switch (mode) {
        case BlendMode::Normal:
        case BlendMode::PassThrough:
            return item::flat::Blend::Normal;
        case BlendMode::LinearDodge:
            return item::flat::Blend::Additive;
        case BlendMode::Multiply:
            return item::flat::Blend::Multiply;
        case BlendMode::Screen:
            return item::flat::Blend::Screen;
        default:
            return std::nullopt;
    }
}

/**
 * A number held to 0 to 1. One that is not a number is 0.
 **/
float held(float value) {
    return value > 0.0F ? std::min(value, 1.0F) : 0.0F;
}

/**
 * A linear value as sRGB encodes it.
 **/
float encoded(float linear) {
    constexpr float KNEE = 0.0031308F;
    constexpr float SLOPE = 12.92F;
    constexpr float OFFSET = 0.055F;
    constexpr float GAMMA = 2.4F;
    return linear <= KNEE ? linear * SLOPE : ((1.0F + OFFSET) * std::pow(linear, 1.0F / GAMMA)) - OFFSET;
}

/**
 * A channel as a number from 0 to 1, and a number from 0 to 1 as a channel.
 **/
template <typename Value>
float numberOf(Value value) {
    if constexpr (std::is_same_v<Value, float>) {
        return held(value);
    } else {
        return static_cast<float>(value) / static_cast<float>(std::numeric_limits<Value>::max());
    }
}

template <typename Value>
Value channelOf(float number) {
    return static_cast<Value>(std::lround(number * static_cast<float>(std::numeric_limits<Value>::max())));
}

/**
 * How much of a layer a mask shows at a pixel of the canvas, from 0 to 1.
 * @tparam Value what a channel of the painting is stored as
 **/
template <typename Value>
float shownAt(const layer::Mask& mask, const Place& at) {
    if (!mask.pixels) {
        return mask.outside;
    }
    const Place from = at - Place(mask.place);
    if (from.x < 0 || from.y < 0 || from.x >= mask.pixels->width() || from.y >= mask.pixels->height()) {
        return mask.outside;
    }
    const std::size_t index = (static_cast<std::size_t>(from.y) * mask.pixels->width()) + static_cast<std::size_t>(from.x);
    return numberOf(std::as_const(*mask.pixels).values<Value>()[index]);
}

/**
 * A copy of a layer's pixels with its masks in the alpha.
 * @tparam Value what a channel of the painting is stored as
 * @tparam Made what one of the copy is. It is another type only for a linear painting
 **/
template <typename Value, typename Made>
void copy(const layer::Layer& from, const std::vector<const layer::Mask*>& masks, Image* to) {
    const std::span<const Value> read = std::as_const(*from.pixels).values<Value>();
    const std::span<Made> written = to->values<Made>();
    std::size_t index = 0;
    for (std::int64_t row = 0; row < to->height(); row++) {
        for (std::int64_t column = 0; column < to->width(); column++, index += CHANNELS) {
            for (std::size_t channel = 0; channel < ALPHA; channel++) {
                if constexpr (std::is_same_v<Value, Made>) {
                    written[index + channel] = read[index + channel];
                } else {
                    written[index + channel] = channelOf<Made>(encoded(numberOf(read[index + channel])));
                }
            }
            float alpha = numberOf(read[index + ALPHA]);
            for (const layer::Mask* const mask : masks) {
                alpha *= shownAt<Value>(*mask, Place(from.place) + Place(column, row));
            }
            written[index + ALPHA] = channelOf<Made>(alpha);
        }
    }
}

/**
 * A layer's pixels as a PNG can hold them, with its masks in the alpha.
 **/
boost::shared_ptr<Image> pixelsOf(const layer::Layer& from, const std::vector<const layer::Mask*>& masks) {
    const Image::ChannelType type = from.pixels->channelType();
    if (masks.empty() && type != Image::ChannelType::Float) {
        return from.pixels;
    }
    const bool byte = type == Image::ChannelType::Integer8;
    const boost::shared_ptr<Image> made = boost::make_shared<Image>(glm::uvec2(from.pixels->width(), from.pixels->height()), Image::Format::RGBA,
        byte ? Image::ChannelType::Integer8 : Image::ChannelType::Integer16);
    if (byte) {
        copy<std::uint8_t, std::uint8_t>(from, masks, made.get());
    } else if (type == Image::ChannelType::Integer16) {
        copy<std::uint16_t, std::uint16_t>(from, masks, made.get());
    } else {
        copy<float, std::uint16_t>(from, masks, made.get());
    }
    return made;
}

/**
 * What the reader does not give of a layer or a group, in words, or an empty string.
 **/
std::string omitted(const layer::Attributes& attributes) {
    std::string said;
    for (std::size_t each = 0; each < attributes.omissions.size(); each++) {
        if (each > 0) {
            said += each + 1 == attributes.omissions.size() ? " and " : ", ";
        }
        said += layer::nameOf(attributes.omissions[each]);
    }
    return said;
}

/**
 * Note what a layer or a group with something to show has that a figure does not show.
 * @param what the layer or the group, by its name
 **/
void noteOmitted(const std::string& what, const layer::Attributes& attributes, std::vector<std::string>* notes) {
    if (const std::string left = omitted(attributes); !left.empty()) {
        notes->push_back(what + " has " + left + ", which the figure does not show");
    }
}

/**
 * The groups a layer is in, the innermost first.
 **/
std::vector<const layer::Attributes*> groupsOf(const layer::Painting& painting, const layer::Attributes& attributes) {
    std::vector<const layer::Attributes*> groups;
    for (std::optional<std::size_t> each = attributes.group; each; each = groups.back()->group) {
        groups.push_back(&painting.groups[*each]);
    }
    return groups;
}

/**
 * Note the tags of a layer or a group that do not do what they say.
 **/
void noteTags(const std::string& what, const Tags& tags, std::vector<std::string>* notes) {
    if (tags.unnamed) {
        notes->push_back(what + " has a tag with no value and no name to take, so the tag does nothing");
    }
    if (tags.linked) {
        notes->push_back(what + " names a mesh to follow, which a figure from a painted file does not do");
    }
}

/**
 * Whether a layer or a group is to be left out, by a tag of its own or of a group it is in.
 **/
bool ignored(const layer::Painting& painting, const layer::Attributes& attributes) {
    const std::vector<const layer::Attributes*> groups = groupsOf(painting, attributes);
    return Tags::of(attributes.name).ignored ||
        std::ranges::any_of(groups, [](const layer::Attributes* group) { return Tags::of(group->name).ignored; });
}

/**
 * Give a layer what its tags and those of its groups say, and whether they are visible.
 * @param from the layer's attributes and those of each group it is in, the innermost first
 **/
void tag(const std::vector<const layer::Attributes*>& from, Layer* made) {
    const Tags own = Tags::of(from.front()->name);
    made->called = own.name.empty() ? own.slot.value_or("Layer") : own.name;
    for (const layer::Attributes* const each : from) {
        const Tags tags = Tags::of(each->name);
        made->slot = made->slot ? made->slot : tags.slot;
        made->skin = made->skin ? made->skin : tags.skin;
        made->mesh = made->mesh || tags.mesh;
        made->visible = made->visible && each->visible;
        made->visibleInSkin = made->visibleInSkin && (made->skin.has_value() || each->visible);
    }
}

/**
 * Note each group that the paint program blends as a whole, where that can be told from blending
 * its layers one by one.
 * @param blending each group with a layer that is not normal
 **/
void noteGroups(const layer::Painting& painting, const std::vector<const layer::Attributes*>& blending, std::vector<std::string>* notes) {
    for (const layer::Attributes& group : painting.groups) {
        if (ignored(painting, group)) {
            continue;
        }
        const std::string what = "the group " + group.name;
        noteTags(what, Tags::of(group.name), notes);
        noteOmitted(what, group, notes);
        if (group.blend != BlendMode::PassThrough && group.blend != BlendMode::Normal) {
            notes->push_back(what + " has a blend mode, which its layers do not take");
        } else if (group.blend == BlendMode::Normal && std::ranges::find(blending, &group) != blending.end()) {
            notes->push_back(what + " blends its layers with each other alone, and the figure blends them with all behind them");
        }
    }
}

};  // namespace

/**
 **/
std::vector<Layer> layersOf(const layer::Painting& painting, std::vector<std::string>* notes) {
    std::vector<Layer> layers;
    std::vector<const layer::Attributes*> blending;
    for (const layer::Layer& from : painting.layers) {
        if (ignored(painting, from.attributes)) {
            continue;
        }
        const std::string what = "the layer " + from.attributes.name;
        if (!from.pixels) {
            std::string note = what;
            if (const std::string left = omitted(from.attributes); !left.empty()) {
                note.append(", with ").append(left).append(",");
            }
            notes->push_back(note.append(" has no pixels, so it is left out"));
            continue;
        }
        noteOmitted(what, from.attributes, notes);
        noteTags(what, Tags::of(from.attributes.name), notes);
        const std::optional<item::flat::Blend> blend = blendOf(from.attributes.blend);
        if (!blend) {
            notes->push_back(what + " has a blend mode that no slot has, so it is normal");
        }
        std::vector<const layer::Attributes*> groups = groupsOf(painting, from.attributes);
        if (blend.value_or(item::flat::Blend::Normal) != item::flat::Blend::Normal) {
            blending.insert(blending.end(), groups.begin(), groups.end());
        }
        Layer made{ .id = from.attributes.id, .name = from.attributes.name, .called = {},
            .frame = { .corner = from.place, .size = glm::uvec2(from.pixels->width(), from.pixels->height()) }, .pixels = {},
            .blend = blend.value_or(item::flat::Blend::Normal) };
        std::vector<const layer::Mask*> masks;
        groups.insert(groups.begin(), &from.attributes);
        tag(groups, &made);
        for (const layer::Attributes* const each : groups) {
            made.opacity *= each->opacity;
            if (each->mask && each->mask->enabled) {
                masks.push_back(&*each->mask);
            }
        }
        made.pixels = pixelsOf(from, masks);
        layers.push_back(made);
    }
    noteGroups(painting, blending, notes);
    return layers;
}

};  // namespace v3d::editor::scene::exchange::painted
