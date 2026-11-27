/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Bytes.h"

#include <api/brep/Index.h>
#include <api/type/Failure.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <string>
#include <vector>

#include "Blob.h"

#include <glm/vec3.hpp>

namespace v3d::editor::store {

/**
 **/
void put(std::vector<std::byte>* bytes, const glm::vec3& value) {
    put(bytes, value.x);
    put(bytes, value.y);
    put(bytes, value.z);
}

/**
 **/
std::expected<void, v3d::type::Failure> sized(const Blob& blob, std::size_t size, const char* role) {
    if (blob.count < 0 || blob.count >= static_cast<std::int64_t>(v3d::brep::INVALID_ID) ||
        static_cast<std::size_t>(blob.count) * size != blob.data.size()) {
        return v3d::type::fail(std::string("its ") + role + " do not fill their blob exactly");
    }
    return {};
}

/**
 **/
bool finite(const glm::vec3& value) {
    return std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.z);
}

};  // namespace v3d::editor::store
