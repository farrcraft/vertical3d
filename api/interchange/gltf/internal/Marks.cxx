/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Marks.h"

#include <cstddef>
#include <optional>
#include <string_view>

#include "Looks.h"

#include <boost/json.hpp>
#include <boost/system/error_code.hpp>
#include <cgltf.h>  // NOLINT(build/include_order)

namespace v3d::interchange::gltf::internal {

namespace {

boost::json::value memberOf(const cgltf_extras& extras, std::string_view name) {
    if (extras.data == nullptr) {
        return nullptr;
    }
    boost::system::error_code error;
    const boost::json::value parsed = boost::json::parse(extras.data, error);
    if (error || !parsed.is_object()) {
        return nullptr;
    }
    const boost::json::value* const found = parsed.as_object().if_contains(name);
    return found != nullptr ? *found : boost::json::value(nullptr);
}

};  // namespace

bool madeByWriter(const cgltf_data& data) {
    return data.asset.generator != nullptr && std::string_view(data.asset.generator) == GENERATOR;
}

std::optional<std::size_t> markedIndex(const cgltf_extras& extras, std::string_view name) {
    const boost::json::value found = memberOf(extras, name);
    if (!found.is_int64() || found.as_int64() < 0) {
        return std::nullopt;
    }
    return static_cast<std::size_t>(found.as_int64());
}

bool marked(const cgltf_extras& extras, std::string_view name) {
    const boost::json::value found = memberOf(extras, name);
    return found.is_bool() && found.as_bool();
}

};  // namespace v3d::interchange::gltf::internal
