/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Buffer.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <boost/json.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec4.hpp>

namespace v3d::interchange::rig::write {

namespace {

constexpr std::int64_t ELEMENT_ARRAY_BUFFER = 34963;

/**
 * The numbers glTF gives an accessor's component types.
 **/
constexpr std::int64_t FLOAT = 5126;
constexpr std::int64_t UNSIGNED_BYTE = 5121;
constexpr std::int64_t UNSIGNED_SHORT = 5123;
constexpr std::int64_t UNSIGNED_INT = 5125;

std::string_view typeOf(std::size_t width) {
    switch (width) {
        case 2:
            return "VEC2";
        case 3:
            return "VEC3";
        case 4:
            return "VEC4";
        default:
            return "SCALAR";
    }
}

template <typename T>
std::string_view bytesOf(const std::vector<T>& values) {
    return { reinterpret_cast<const char*>(values.data()), values.size() * sizeof(T) };
}

};  // namespace

Buffer::Buffer(boost::json::object* document) : document_(document) {
}

std::size_t Buffer::add(std::string_view list, boost::json::object made) {
    boost::json::value& value = (*document_)[list];
    boost::json::array& all = value.is_array() ? value.as_array() : value.emplace_array();
    all.push_back(std::move(made));
    return all.size() - 1;
}

std::size_t Buffer::addView(std::string_view data, std::optional<std::int64_t> target) {
    bytes_.append((4 - (bytes_.size() % 4)) % 4, '\0');
    boost::json::object view{ { "buffer", 0 }, { "byteOffset", bytes_.size() }, { "byteLength", data.size() } };
    if (target) {
        view["target"] = *target;
    }
    bytes_.append(data);
    return add("bufferViews", std::move(view));
}

std::size_t Buffer::addFloats(const std::vector<float>& values, std::size_t width, std::optional<std::int64_t> target, bool bounds) {
    const std::size_t view = addView(bytesOf(values), target);
    boost::json::object accessor{ { "bufferView", view }, { "componentType", FLOAT }, { "count", values.size() / width },
        { "type", typeOf(width) } };
    if (bounds) {
        std::vector<float> least(width, std::numeric_limits<float>::max());
        std::vector<float> most(width, std::numeric_limits<float>::lowest());
        for (std::size_t index = 0; index < values.size(); index++) {
            least[index % width] = std::min(least[index % width], values[index]);
            most[index % width] = std::max(most[index % width], values[index]);
        }
        accessor["min"] = boost::json::array(least.begin(), least.end());
        accessor["max"] = boost::json::array(most.begin(), most.end());
    }
    return add("accessors", std::move(accessor));
}

std::size_t Buffer::addIndices(const std::vector<std::uint32_t>& indices) {
    const std::size_t view = addView(bytesOf(indices), ELEMENT_ARRAY_BUFFER);
    return add("accessors", { { "bufferView", view }, { "componentType", UNSIGNED_INT }, { "count", indices.size() }, { "type", "SCALAR" } });
}

std::size_t Buffer::addJoints(const std::vector<float>& joints) {
    std::vector<std::uint16_t> shorts;
    shorts.reserve(joints.size());
    for (const float joint : joints) {
        shorts.push_back(static_cast<std::uint16_t>(joint));
    }
    const std::size_t view = addView(bytesOf(shorts), ARRAY_BUFFER);
    return add("accessors", { { "bufferView", view }, { "componentType", UNSIGNED_SHORT }, { "count", shorts.size() / 4 }, { "type", "VEC4" } });
}

std::size_t Buffer::addWholes(const std::vector<std::uint16_t>& values) {
    const bool small = std::ranges::all_of(values, [](std::uint16_t value) { return value <= std::numeric_limits<std::uint8_t>::max(); });
    std::vector<std::uint8_t> bytes;
    if (small) {
        std::ranges::transform(values, std::back_inserter(bytes), [](std::uint16_t value) { return static_cast<std::uint8_t>(value); });
    }
    const std::size_t view = addView(small ? bytesOf(bytes) : bytesOf(values), std::nullopt);
    return add("accessors", { { "bufferView", view }, { "componentType", small ? UNSIGNED_BYTE : UNSIGNED_SHORT }, { "count", values.size() }, { "type", "SCALAR" } });
}

std::size_t Buffer::addMatrices(const std::vector<glm::mat4>& matrices) {
    std::vector<float> numbers;
    numbers.reserve(matrices.size() * 16);
    for (glm::mat4 matrix : matrices) {
        // the last row has to be exactly this, and an inverse can leave it a rounding away
        for (glm::length_t column = 0; column < 4; column++) {
            matrix[column].w = column == 3 ? 1.0F : 0.0F;
        }
        const float* const first = glm::value_ptr(matrix);
        numbers.insert(numbers.end(), first, first + 16);
    }
    const std::size_t view = addView(bytesOf(numbers), std::nullopt);
    return add("accessors", { { "bufferView", view }, { "componentType", FLOAT }, { "count", matrices.size() }, { "type", "MAT4" } });
}

void Buffer::finish() {
    if (bytes_.empty()) {
        return;
    }
    bytes_.append((4 - (bytes_.size() % 4)) % 4, '\0');
    (*document_)["buffers"] = boost::json::array{ boost::json::object{ { "byteLength", bytes_.size() } } };
}

const std::string& Buffer::bytes() const {
    return bytes_;
}

};  // namespace v3d::interchange::rig::write
