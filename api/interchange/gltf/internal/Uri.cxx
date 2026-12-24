/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Uri.h"

#include <array>
#include <cctype>
#include <cstdio>
#include <string>
#include <string_view>

namespace v3d::interchange::gltf::internal {

std::string uriOf(std::string_view name) {
    std::string uri;
    for (const char character : name) {
        const auto byte = static_cast<unsigned char>(character);
        const bool unreserved = (std::isalnum(byte) != 0 && byte < 0x80U) || character == '-' || character == '.' || character == '_' ||
            character == '~';
        if (unreserved) {
            uri.push_back(character);
        } else {
            std::array<char, 4> escaped{};
            std::snprintf(escaped.data(), escaped.size(), "%%%02X", static_cast<unsigned int>(byte));
            uri.append(escaped.data(), 3);
        }
    }
    return uri;
}

};  // namespace v3d::interchange::gltf::internal
