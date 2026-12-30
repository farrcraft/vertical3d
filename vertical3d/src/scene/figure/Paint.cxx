/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Paint.h"

#include <api/animation/rig/Part.h>
#include <api/animation/rig/Slot.h>

#include <bit>
#include <cstdint>
#include <iomanip>
#include <ios>
#include <optional>
#include <sstream>
#include <string>

#include <boost/filesystem/path.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::scene::figure {

namespace {

/** FNV-1a's 64-bit offset basis and prime. **/
constexpr std::uint64_t HASH_BASIS = 0xcbf29ce484222325U;
constexpr std::uint64_t HASH_PRIME = 0x100000001b3U;

};  // namespace

/**
 **/
Paint Paint::of(const v3d::animation::rig::Part& part, const std::optional<Picture>& picture, bool lit) {
    using Blend = v3d::animation::rig::Slot::Blend;
    return { .picture = picture, .colour = part.colour, .dark = part.dark, .blend = part.blend,
        .lit = lit && part.blend != Blend::Additive && part.blend != Blend::Multiply };
}

/**
 **/
std::string Paint::name() const {
    // every field, with its numbers to the last bit
    std::ostringstream fields;
    fields << (picture ? picture->file : std::string()) << '\n' << picture.has_value() << (picture && picture->premultiplied) << dark.has_value() << lit
           << static_cast<int>(blend);
    const glm::vec3 black = dark.value_or(glm::vec3(0.0F));
    for (const float number : { colour.r, colour.g, colour.b, colour.a, black.r, black.g, black.b }) {
        // adding zero makes one number of the two zeros, which are equal
        fields << ' ' << std::bit_cast<std::uint32_t>(number + 0.0F);
    }
    std::uint64_t hash = HASH_BASIS;
    for (const char character : fields.str()) {
        hash = (hash ^ static_cast<unsigned char>(character)) * HASH_PRIME;
    }
    std::ostringstream made;
    made << "figure_";
    if (picture) {
        made << boost::filesystem::path(picture->file).stem().string() << '_';
    }
    made << std::hex << std::setfill('0') << std::setw(16) << hash;
    return made.str();
}

};  // namespace v3d::editor::scene::figure
