/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "GltfData.h"

#include <api/type/Failure.h>

#include <algorithm>
#include <charconv>
#include <cstddef>
#include <expected>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

#include <boost/json.hpp>

namespace v3d::asset::media::internal {

std::expected<std::optional<boost::json::object>, v3d::type::Failure> extension(const cgltf_extension* list, cgltf_size count, std::string_view name) {
    for (cgltf_size index = 0; index < count; index++) {
        const cgltf_extension& found = list[index];
        if (found.name == nullptr || std::string_view(found.name) != name) {
            continue;
        }
        boost::system::error_code error;
        const boost::json::value parsed = boost::json::parse(found.data != nullptr ? found.data : "", error);
        if (error || !parsed.is_object()) {
            return v3d::type::fail("its " + std::string(name) + " is not a JSON object");
        }
        return parsed.as_object();
    }
    return std::nullopt;
}

std::expected<std::optional<std::string>, v3d::type::Failure> pointerOf(const cgltf_animation_channel& channel) {
    const std::expected<std::optional<boost::json::object>, v3d::type::Failure> found = extension(channel.extensions, channel.extensions_count, "KHR_animation_pointer");
    if (!found) {
        return v3d::type::fail("a channel's " + found.error().reason);
    }
    const boost::json::value* text = *found ? (*found)->if_contains("pointer") : nullptr;
    if (text == nullptr || !text->is_string()) {
        return std::nullopt;
    }
    return std::string(text->as_string());
}

std::vector<std::string> pointerParts(std::string_view pointer) {
    std::vector<std::string> parts;
    if (!pointer.starts_with('/')) {
        return parts;
    }
    for (std::size_t start = 1; start <= pointer.size();) {
        const std::size_t end = std::min(pointer.find('/', start), pointer.size());
        std::string part(pointer.substr(start, end - start));
        for (std::size_t at = part.find('~'); at != std::string::npos && at + 1 < part.size(); at = part.find('~', at + 1)) {
            part.replace(at, 2, part[at + 1] == '1' ? "/" : "~");
        }
        parts.push_back(part);
        start = end + 1;
    }
    return parts;
}

std::optional<std::size_t> pointerIndex(const std::string& part) {
    std::size_t value = 0;
    const auto [end, error] = std::from_chars(part.data(), part.data() + part.size(), value);
    if (error != std::errc() || end != part.data() + part.size() || part.empty()) {
        return std::nullopt;
    }
    return value;
}

std::vector<float> floats(const cgltf_accessor& accessor) {
    std::vector<float> found(cgltf_accessor_unpack_floats(&accessor, nullptr, 0));
    cgltf_accessor_unpack_floats(&accessor, found.data(), found.size());
    return found;
}

};  // namespace v3d::asset::media::internal
