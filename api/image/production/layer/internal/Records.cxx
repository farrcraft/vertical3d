/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Records.h"

#include <api/image/production/layer/internal/Cursor.h>
#include <api/image/production/layer/internal/Record.h>
#include <api/image/production/layer/internal/Tag.h>
#include <api/image/production/layer/internal/TagHead.h>
#include <api/image/production/layer/internal/Text.h>
#include <api/type/Failure.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <span>
#include <string_view>
#include <utility>

namespace v3d::image::production::layer::internal {

namespace {

constexpr std::string_view SIGNATURE = "8BIM";
constexpr std::string_view WIDE_SIGNATURE = "8B64";

/** The blocks whose length takes eight bytes in a PSB, whatever their signature. **/
constexpr std::string_view WIDE_TAGS[] = {
    "LMsk", "Lr16", "Lr32", "Layr", "Mt16", "Mt32", "Mtrn", "Alph", "FMsk", "lnk2", "FEid", "FXid", "PxSD", "cinf", "lnkE", "pths",
};

/** The blocks that hold a file's layers: those of 16 bits, of 32 bits and of 8. **/
constexpr std::string_view LAYER_TAGS[] = { "Lr16", "Lr32", "Layr" };

constexpr const char* TAG_CUT_SHORT = "a block of layer information is cut short";

/** The block each kind of adjustment layer has. **/
constexpr std::string_view ADJUSTMENTS[] = {
    "brit", "levl", "curv", "expA", "vibA", "hue ", "hue2", "blnc", "blwh", "phfl", "mixr", "clrL", "nvrt", "post", "thrs", "grdm", "selc",
};

/** The block each kind of fill layer has: a colour, a gradient and a pattern. **/
constexpr std::string_view FILLS[] = { "SoCo", "GdFl", "PtFl" };

/** The blocks that hold a layer's effects, but for the one every version writes. **/
constexpr std::string_view EFFECTS[] = { "lfx2", "lmfx", "lfxs" };

/** The start of the setting that turns all of a layer's effects on or off. Its value follows. **/
constexpr std::string_view EFFECTS_SWITCH = "masterFXSwitchbool";

/** The bit of a layer's flags that hides it, and of a path's that turns it off. **/
constexpr std::uint8_t HIDDEN = 0x02;
constexpr std::uint32_t PATH_DISABLED = 0x04;

/** Whether a block's effects are switched on, as they are where it does not say. **/
bool switchedOn(std::span<const std::uint8_t> data) {
    const std::string_view text(reinterpret_cast<const char*>(data.data()), data.size());
    const std::size_t at = text.find(EFFECTS_SWITCH);
    const std::size_t value = at + EFFECTS_SWITCH.size();
    return at == std::string_view::npos || value >= text.size() || text[value] != '\0';
}

void applySection(Cursor cursor, Record * out) {
    const std::uint32_t section = cursor.u32();
    if (section > static_cast<std::uint32_t>(Record::Section::GroupEnd)) {
        return;
    }
    out->section = static_cast<Record::Section>(section);
    if (cursor.left() >= 2 * SIGNATURE.size() && cursor.key() == SIGNATURE) {
        out->groupBlend = cursor.key();
    }
}

/** Take what a tagged block says of a layer. **/
void apply(const Tag & tag, Record * out) {
    Cursor cursor(tag.data);
    if (tag.key == "luni") {
        const std::uint64_t units = cursor.u32();
        const std::span<const std::uint8_t> name = cursor.take(units * 2);
        if (cursor.good()) {
            out->name = fromUtf16(name);
        }
    } else if (tag.key == "lyid") {
        const std::uint32_t id = cursor.u32();
        if (cursor.good()) {
            out->id = id;
        }
    } else if (tag.key == "lsct" || tag.key == "lsdk") {
        applySection(cursor, out);
    } else if (tag.key == "iOpa") {
        const std::uint8_t fill = cursor.u8();
        if (cursor.good()) {
            out->fill = fill;
        }
    } else if (tag.key == "vmsk" || tag.key == "vsms") {
        cursor.u32();
        out->vectorMask = (cursor.u32() & PATH_DISABLED) == 0;
    } else if (tag.key == "artb") {
        out->artboard = true;
    } else if (tag.key == "lrFX") {
        out->oldEffects = true;
    } else if (std::ranges::contains(EFFECTS, tag.key)) {
        out->effects = out->effects.value_or(false) || switchedOn(tag.data);
    } else if (std::ranges::contains(ADJUSTMENTS, tag.key)) {
        out->adjustment = true;
    } else if (std::ranges::contains(FILLS, tag.key)) {
        out->filled = true;
    }
}

/** Read the rest of a record: its mask, its blending ranges, its name and its blocks. **/
std::expected<void, v3d::type::Failure> readFurther(Cursor cursor, bool wide, Record * out) {
    constexpr std::size_t settingsBytes = 18;
    constexpr std::size_t namePadding = 4;
    Cursor mask(cursor.take(cursor.u32()));
    if (mask.left() >= settingsBytes) {
        Record::MaskSettings settings;
        settings.bounds = mask.bounds();
        settings.outside = mask.u8();
        settings.flags = mask.u8();
        settings.rest = mask.take(mask.left());
        out->mask = settings;
    }
    cursor.take(cursor.u32());
    const std::size_t length = cursor.u8();
    out->name = fromBytes(cursor.take(length));
    cursor.take(namePadding - 1 - (length % namePadding));
    if (!cursor.good()) {
        return v3d::type::fail("a layer's record is cut short");
    }
    while (cursor.left() >= TAG_BYTES) {
        const std::expected<Tag, v3d::type::Failure> tag = readTag(&cursor, wide, 1);
        if (!tag) {
            return std::unexpected(tag.error());
        }
        apply(*tag, out);
    }
    return {};
}

};  // namespace

std::expected<Record, v3d::type::Failure> readRecord(Cursor * cursor, bool wide) {
    Record out;
    out.bounds = cursor->bounds();
    const std::uint16_t channels = cursor->u16();
    for (std::uint16_t i = 0; i < channels && cursor->good(); ++i) {
        const std::int16_t id = cursor->i16();
        out.channels.push_back({ .id = id, .length = wide ? cursor->u64() : cursor->u32() });
    }
    const std::string_view signature = cursor->key();
    out.blend = cursor->key();
    out.opacity = cursor->u8();
    out.clipped = cursor->u8() != 0;
    out.hidden = (cursor->u8() & HIDDEN) != 0;
    cursor->u8();
    const Cursor further(cursor->take(cursor->u32()));
    if (!cursor->good()) {
        return v3d::type::fail("a layer's record is cut short");
    }
    if (signature != SIGNATURE) {
        return v3d::type::fail("a layer's record has no blend mode");
    }
    std::expected<void, v3d::type::Failure> read = readFurther(further, wide, &out);
    if (!read) {
        return std::unexpected(std::move(read.error()));
    }
    return out;
}

std::expected<TagHead, v3d::type::Failure> readTagHead(Cursor * cursor, bool wide) {
    const std::string_view signature = cursor->key();
    TagHead out;
    out.key = cursor->key();
    if (signature != SIGNATURE && signature != WIDE_SIGNATURE) {
        return v3d::type::fail("a block of layer information has no signature");
    }
    const bool longer = wide && (signature == WIDE_SIGNATURE || std::ranges::contains(WIDE_TAGS, out.key));
    out.length = longer ? cursor->u64() : cursor->u32();
    if (!cursor->good()) {
        return v3d::type::fail(TAG_CUT_SHORT);
    }
    return out;
}

bool holdsLayers(std::string_view key) {
    return std::ranges::contains(LAYER_TAGS, key);
}

std::expected<Tag, v3d::type::Failure> readTag(Cursor * cursor, bool wide, std::size_t padding) {
    const std::expected<TagHead, v3d::type::Failure> head = readTagHead(cursor, wide);
    if (!head) {
        return std::unexpected(head.error());
    }
    const Tag out { .key = head->key, .data = cursor->take(head->length) };
    if (!cursor->good()) {
        return v3d::type::fail(TAG_CUT_SHORT);
    }
    const std::size_t past = (padding - (out.data.size() % padding)) % padding;
    cursor->take(std::min(past, cursor->left()));
    return out;
}

};  // namespace v3d::image::production::layer::internal
