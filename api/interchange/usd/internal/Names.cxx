/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Names.h"

#include <pxr/usd/sdf/path.h>

#include <cstddef>
#include <set>
#include <string>
#include <string_view>

namespace v3d::interchange::usd::internal {

std::string identifierOf(const std::string& name, std::string_view fallback) {
    if (name.empty()) {
        return std::string(fallback);
    }
    if (pxr::SdfPath::IsValidIdentifier(name)) {
        return name;
    }
    std::string made;
    std::size_t at = 0;
    while (at < name.size()) {
        const auto lead = static_cast<unsigned char>(name[at]);
        std::size_t length = 1;
        // the lead byte of a UTF-8 character says how many bytes it takes
        constexpr unsigned int FOUR = 0xF0U;
        constexpr unsigned int THREE = 0xE0U;
        constexpr unsigned int TWO = 0xC0U;
        if (lead >= FOUR) {
            length = 4;
        } else if (lead >= THREE) {
            length = 3;
        } else if (lead >= TWO) {
            length = 2;
        }
        const std::string character = name.substr(at, length);
        at += length;
        if (made.empty() && pxr::SdfPath::IsValidIdentifier(character)) {
            made += character;
        } else if (pxr::SdfPath::IsValidIdentifier("_" + character)) {
            made += made.empty() ? "_" + character : character;
        } else {
            made += "_";
        }
    }
    return pxr::SdfPath::IsValidIdentifier(made) ? made : std::string(fallback);
}

std::string untaken(const std::string& name, std::set<std::string>* taken) {
    std::string chosen = name;
    for (std::size_t suffix = 1; taken->contains(chosen); suffix++) {
        chosen = name + "_" + std::to_string(suffix);
    }
    taken->insert(chosen);
    return chosen;
}

};  // namespace v3d::interchange::usd::internal
