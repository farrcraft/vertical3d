/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Exports.h"

#include <api/interchange/Mesh.h>
#include <api/interchange/mesh/PointKey.h>
#include <api/interchange/Scene.h>
#include <api/interchange/WeightKeys.h>

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <ios>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include <boost/json/parse.hpp>
#include <boost/json/value.hpp>
#include <boost/system/error_code.hpp>
#include <boost/test/unit_test.hpp>

namespace v3d::editor::exports {

namespace {

/** How far a keyed time may be from the one asked for, in seconds. **/
constexpr float SAME_TIME = 1e-5F;

/** glTF's componentType for a 32-bit float. **/
constexpr std::int64_t FLOAT = 5126;

/**
 * The two chunks of a .glb file.
 **/
struct Glb {
    boost::json::value document;
    std::string data;
};

/**
 * The contents of a file, as bytes.
 **/
std::string bytesOf(const boost::filesystem::path& file) {
    std::ifstream stream(file.string(), std::ios::binary);
    return { std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>() };
}

/**
 * Whether two numbers are the same but for rounding: within a millionth of each other, or a
 * hundred-thousandth of the larger.
 **/
bool sameButRounding(double ours, double theirs) {
    return std::abs(ours - theirs) <= 1e-6 + (1e-5 * std::max(std::abs(ours), std::abs(theirs)));
}

std::string text(double value) {
    std::string written(32, '\0');
    const std::to_chars_result result = std::to_chars(written.data(), written.data() + written.size(), value);
    written.resize(static_cast<std::size_t>(result.ptr - written.data()));
    return written;
}

/**
 * Whether a number starts at a position of a .usda file's text, rather than a digit inside a name
 * such as uv0, or the rest of a number already read.
 **/
bool numberAt(std::string_view source, std::size_t at) {
    const char first = source[at];
    const bool digit = std::isdigit(static_cast<unsigned char>(first)) != 0;
    const bool sign = first == '-' && at + 1 < source.size() && std::isdigit(static_cast<unsigned char>(source[at + 1])) != 0;
    if (!digit && !sign) {
        return false;
    }
    if (at == 0) {
        return true;
    }
    const char before = source[at - 1];
    return std::isalnum(static_cast<unsigned char>(before)) == 0 && before != '_' && before != '.';
}

std::size_t lineOf(std::string_view source, std::size_t at) {
    return static_cast<std::size_t>(std::count(source.begin(), source.begin() + static_cast<std::ptrdiff_t>(at), '\n')) + 1;
}

std::uint32_t wordAt(const std::string& bytes, std::size_t at) {
    std::uint32_t word = 0;
    std::memcpy(&word, bytes.data() + at, sizeof(word));
    return word;
}

std::optional<Glb> glbOf(const std::string& bytes) {
    // the header is 12 bytes, and each chunk starts with its length and its type
    if (bytes.size() < 20) {
        return std::nullopt;
    }
    const std::size_t length = wordAt(bytes, 12);
    if (20 + length > bytes.size()) {
        return std::nullopt;
    }
    boost::system::error_code error;
    Glb glb{ .document = boost::json::parse(std::string_view(bytes).substr(20, length), error), .data = {} };
    if (error) {
        return std::nullopt;
    }
    const std::size_t next = 20 + length;
    if (next + 8 <= bytes.size()) {
        const std::size_t size = wordAt(bytes, next);
        glb.data = bytes.substr(next + 8, size);
    }
    return glb;
}

/**
 * @return where two parts of a glTF document first differ, by the path to them
 **/
std::optional<std::string> valuesDiffer(const boost::json::value& ours, const boost::json::value& theirs, const std::string& path) {
    if (ours.is_number() && theirs.is_number()) {
        const double x = ours.to_number<double>();
        const double y = theirs.to_number<double>();
        if (!sameButRounding(x, y)) {
            return path + " is " + text(x) + " where the committed file has " + text(y);
        }
        return std::nullopt;
    }
    if (ours.kind() != theirs.kind()) {
        return path + " is of another kind";
    }
    if (ours.is_object()) {
        const boost::json::object& x = ours.as_object();
        const boost::json::object& y = theirs.as_object();
        if (x.size() != y.size()) {
            return path + " has " + std::to_string(x.size()) + " members where the committed file has " + std::to_string(y.size());
        }
        for (const boost::json::key_value_pair& member : x) {
            const boost::json::value* const other = y.if_contains(member.key());
            if (other == nullptr) {
                return path + "." + std::string(member.key()) + " is not in the committed file";
            }
            if (std::optional<std::string> differs = valuesDiffer(member.value(), *other, path + "." + std::string(member.key()))) {
                return differs;
            }
        }
        return std::nullopt;
    }
    if (ours.is_array()) {
        const boost::json::array& x = ours.as_array();
        const boost::json::array& y = theirs.as_array();
        if (x.size() != y.size()) {
            return path + " has " + std::to_string(x.size()) + " items where the committed file has " + std::to_string(y.size());
        }
        for (std::size_t index = 0; index < x.size(); index++) {
            if (std::optional<std::string> differs = valuesDiffer(x[index], y[index], path + "[" + std::to_string(index) + "]")) {
                return differs;
            }
        }
        return std::nullopt;
    }
    if (ours != theirs) {
        return path + " differs";
    }
    return std::nullopt;
}

std::size_t componentsOf(std::string_view type) {
    if (type == "VEC2") {
        return 2;
    }
    if (type == "VEC3") {
        return 3;
    }
    if (type == "VEC4" || type == "MAT2") {
        return 4;
    }
    if (type == "MAT3") {
        return 9;
    }
    if (type == "MAT4") {
        return 16;
    }
    return 1;
}

std::size_t sizeOf(const boost::json::object& object, std::string_view key) {
    const boost::json::value* const value = object.if_contains(key);
    return value != nullptr ? static_cast<std::size_t>(value->to_number<std::int64_t>()) : 0;
}

/**
 * @return for each byte of the binary data, whether it is part of a float an accessor names
 **/
std::vector<bool> floatsOf(const boost::json::value& document, std::size_t size) {
    std::vector<bool> floats(size, false);
    const boost::json::value* const accessors = document.as_object().if_contains("accessors");
    const boost::json::value* const views = document.as_object().if_contains("bufferViews");
    if (accessors == nullptr || views == nullptr) {
        return floats;
    }
    for (const boost::json::value& each : accessors->as_array()) {
        const boost::json::object& accessor = each.as_object();
        if (sizeOf(accessor, "componentType") != FLOAT || !accessor.contains("bufferView")) {
            continue;
        }
        const boost::json::object& view = views->as_array().at(sizeOf(accessor, "bufferView")).as_object();
        const std::size_t start = sizeOf(view, "byteOffset") + sizeOf(accessor, "byteOffset");
        const std::size_t length = sizeOf(accessor, "count") * componentsOf(accessor.at("type").as_string()) * sizeof(float);
        std::fill(floats.begin() + static_cast<std::ptrdiff_t>(std::min(start, size)),
            floats.begin() + static_cast<std::ptrdiff_t>(std::min(start + length, size)), true);
    }
    return floats;
}

float floatAt(const std::string& bytes, std::size_t at) {
    float value = 0.0F;
    std::memcpy(&value, bytes.data() + at, sizeof(value));
    return value;
}

};  // namespace

std::optional<std::string> glbDiffers(const boost::filesystem::path& exported, const boost::filesystem::path& committed) {
    const std::optional<Glb> ours = glbOf(bytesOf(exported));
    const std::optional<Glb> theirs = glbOf(bytesOf(committed));
    if (!ours || !theirs) {
        return std::string(ours ? "the committed file" : "the export") + " is not a .glb file";
    }
    if (std::optional<std::string> differs = valuesDiffer(ours->document, theirs->document, "the document")) {
        return differs;
    }
    if (ours->data.size() != theirs->data.size()) {
        return "the binary data is " + std::to_string(ours->data.size()) + " bytes where the committed file's is " + std::to_string(theirs->data.size());
    }
    const std::vector<bool> floats = floatsOf(ours->document, ours->data.size());
    for (std::size_t at = 0; at < ours->data.size();) {
        if (floats[at] && at + sizeof(float) <= ours->data.size()) {
            const float x = floatAt(ours->data, at);
            const float y = floatAt(theirs->data, at);
            if (!sameButRounding(x, y)) {
                return "the float at byte " + std::to_string(at) + " of the binary data is " + text(x) + " where the committed file has " + text(y);
            }
            at += sizeof(float);
        } else {
            if (ours->data[at] != theirs->data[at]) {
                return "byte " + std::to_string(at) + " of the binary data differs, outside any float";
            }
            at++;
        }
    }
    return std::nullopt;
}

std::optional<std::string> usdaDiffers(const boost::filesystem::path& exported, const boost::filesystem::path& committed) {
    const std::string ours = bytesOf(exported);
    const std::string theirs = bytesOf(committed);
    std::size_t here = 0;
    std::size_t there = 0;
    while (here < ours.size() && there < theirs.size()) {
        if (numberAt(ours, here) && numberAt(theirs, there)) {
            double x = 0.0;
            double y = 0.0;
            const std::from_chars_result readOurs = std::from_chars(ours.data() + here, ours.data() + ours.size(), x);
            const std::from_chars_result readTheirs = std::from_chars(theirs.data() + there, theirs.data() + theirs.size(), y);
            if (readOurs.ec != std::errc() || readTheirs.ec != std::errc()) {
                return "line " + std::to_string(lineOf(ours, here)) + " holds a number that does not read";
            }
            if (!sameButRounding(x, y)) {
                return "line " + std::to_string(lineOf(ours, here)) + " has " + text(x) + " where the committed file has " + text(y);
            }
            here = static_cast<std::size_t>(readOurs.ptr - ours.data());
            there = static_cast<std::size_t>(readTheirs.ptr - theirs.data());
            continue;
        }
        if (ours[here] != theirs[there]) {
            return "line " + std::to_string(lineOf(ours, here)) + " differs";
        }
        here++;
        there++;
    }
    if (here != ours.size() || there != theirs.size()) {
        return std::string(here != ours.size() ? "the export" : "the committed file") + " is longer";
    }
    return std::nullopt;
}

std::pair<std::vector<glm::vec3>, std::vector<glm::vec3>> play(const v3d::interchange::Scene& scene, const Moment& moment) {
    using Points = std::vector<glm::vec3>;
    const auto [node, time] = moment;
    const v3d::interchange::Mesh& mesh = scene.meshes[scene.nodes[node].mesh.value_or(0)];
    if (!mesh.pointKeys.empty()) {
        const auto key = std::ranges::find_if(mesh.pointKeys, [time](const v3d::interchange::mesh::PointKey& each) { return std::fabs(each.time - time) < SAME_TIME; });
        return key == mesh.pointKeys.end() ? std::pair<Points, Points>() : std::pair(key->points, key->normals);
    }
    std::vector<float> weights = scene.nodes[node].weights;
    weights.resize(mesh.targets.size(), 0.0F);
    if (const auto keys = std::ranges::find(scene.weightKeys, node, &v3d::interchange::WeightKeys::node); keys != scene.weightKeys.end()) {
        BOOST_REQUIRE(v3d::interchange::fits(*keys, mesh.targets.size()));
        weights = v3d::interchange::sample(*keys, time);
    }
    Points points = mesh.points;
    Points normals = mesh.normals ? mesh.normals->values : Points();
    for (std::size_t target = 0; target < mesh.targets.size(); target++) {
        for (std::size_t each = 0; each < points.size(); each++) {
            points[each] += mesh.targets[target].points[each] * weights[target];
        }
        // a target that turns no normal holds none
        for (std::size_t each = 0; each < std::min(normals.size(), mesh.targets[target].normals.size()); each++) {
            normals[each] += mesh.targets[target].normals[each] * weights[target];
        }
    }
    return { points, normals };
}

};  // namespace v3d::editor::exports
