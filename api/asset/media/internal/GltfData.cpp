/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "GltfData.h"

#include <api/type/Failure.h>

#include <expected>
#include <optional>
#include <string>
#include <string_view>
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

std::vector<float> floats(const cgltf_accessor& accessor) {
    std::vector<float> found(cgltf_accessor_unpack_floats(&accessor, nullptr, 0));
    cgltf_accessor_unpack_floats(&accessor, found.data(), found.size());
    return found;
}

};  // namespace v3d::asset::media::internal
