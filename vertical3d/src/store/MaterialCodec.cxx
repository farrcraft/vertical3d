/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "MaterialCodec.h"

#include <api/material/Attribute.h>
#include <api/material/Constant.h>
#include <api/material/Input.h>
#include <api/material/Material.h>
#include <api/material/Node.h>
#include <api/material/Output.h>
#include <api/material/Shader.h>
#include <api/material/Texture.h>
#include <api/material/Type.h>
#include <api/type/Failure.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <limits>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "Payload.h"

#include <boost/json.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::store {

namespace {

template <typename T>
using Read = std::expected<T, v3d::type::Failure>;

using Inputs = std::map<std::string, v3d::material::Input>;

/**
 * The first version with the positions of a material's shaders and nodes.
 **/
constexpr std::int64_t POSITIONS = 2;

/**
 * The names of a texture's choices, each in the order of its enum.
 **/
constexpr std::array<std::string_view, 3> WRAPS{ "repeat", "clamp", "mirror" };
constexpr std::array<std::string_view, 3> FILTERS{ "linear", "closest", "cubic" };
constexpr std::array<std::string_view, 5> CHANNELS{ "all", "red", "green", "blue", "alpha" };
constexpr std::array<std::string_view, 2> GREENS{ "up", "down" };

/**
 * The name of a choice.
 **/
template <typename E, std::size_t N>
std::string nameOf(const std::array<std::string_view, N>& names, E choice) {
    return std::string(names.at(static_cast<std::size_t>(choice)));
}

/**
 * Read a choice by its name.
 * @return false for a value that is not one of the names
 **/
template <typename E, std::size_t N>
bool choose(const std::array<std::string_view, N>& names, const boost::json::value& value, E* choice) {
    const std::string_view named = word(value);
    for (std::size_t index = 0; index < N; index++) {
        if (names.at(index) == named) {
            *choice = static_cast<E>(index);
            return true;
        }
    }
    return false;
}

/**
 * Read a string.
 * @return false for a value that is not one
 **/
bool text(const boost::json::value& value, std::string* out) {
    if (!value.is_string()) {
        return false;
    }
    *out = std::string(word(value));
    return true;
}

boost::json::value json(const glm::vec2& value) {
    return boost::json::array{ value.x, value.y };
}

/**
 * Where a graph shows a shader or a node, or null for none.
 **/
boost::json::value json(const std::optional<glm::vec2>& position) {
    return position ? json(*position) : boost::json::value(nullptr);
}

boost::json::value json(const glm::vec4& value) {
    return boost::json::array{ value.x, value.y, value.z, value.w };
}

/**
 * A constant's value: a boolean, a number, an array of numbers or a string.
 **/
boost::json::value json(const v3d::material::Value& value) {
    if (const bool* flag = std::get_if<bool>(&value)) {
        return *flag;
    }
    if (const int* whole = std::get_if<int>(&value)) {
        return *whole;
    }
    if (const float* number = std::get_if<float>(&value)) {
        return *number;
    }
    if (const glm::vec2* pair = std::get_if<glm::vec2>(&value)) {
        return json(*pair);
    }
    if (const glm::vec3* triple = std::get_if<glm::vec3>(&value)) {
        return vector(*triple);
    }
    if (const glm::vec4* quad = std::get_if<glm::vec4>(&value)) {
        return json(*quad);
    }
    return boost::json::string(std::get<std::string>(value));
}

boost::json::object writeInput(const v3d::material::Input& input) {
    if (const v3d::material::Constant* constant = std::get_if<v3d::material::Constant>(&input)) {
        return { { "constant", boost::json::object{ { "type", std::string(v3d::material::nameOf(constant->type)) }, { "value", json(constant->value) },
            { "colour_space", constant->colourSpace } } } };
    }
    if (const v3d::material::Attribute* attribute = std::get_if<v3d::material::Attribute>(&input)) {
        return { { "attribute", boost::json::object{ { "name", attribute->name } } } };
    }
    if (const v3d::material::Output* output = std::get_if<v3d::material::Output>(&input)) {
        return { { "output", boost::json::object{ { "node", output->node }, { "output", output->output } } } };
    }
    const v3d::material::Texture& texture = std::get<v3d::material::Texture>(input);
    boost::json::object fields;
    fields["file"] = texture.file;
    fields["colour_space"] = texture.colourSpace;
    fields["uvs"] = texture.uvs;
    fields["wrap_u"] = nameOf(WRAPS, texture.wrapU);
    fields["wrap_v"] = nameOf(WRAPS, texture.wrapV);
    fields["filter"] = nameOf(FILTERS, texture.filter);
    fields["offset"] = json(texture.offset);
    fields["rotation"] = texture.rotation;
    fields["uv_scale"] = json(texture.uvScale);
    fields["channel"] = nameOf(CHANNELS, texture.channel);
    fields["scale"] = json(texture.scale);
    fields["bias"] = json(texture.bias);
    fields["normal_scale"] = texture.normalScale;
    fields["green"] = nameOf(GREENS, texture.green);
    return { { "texture", std::move(fields) } };
}

boost::json::object writeInputs(const Inputs& inputs) {
    boost::json::object fields;
    for (const auto& [name, input] : inputs) {
        fields[name] = writeInput(input);
    }
    return fields;
}

boost::json::value writeShader(const std::optional<v3d::material::Shader>& shader) {
    if (!shader) {
        return nullptr;
    }
    return boost::json::object{ { "definition", shader->definition }, { "version", shader->version }, { "inputs", writeInputs(shader->inputs) },
        { "position", json(shader->position) } };
}

/**
 * A constant's value, of the type the constant names, or none when it is not one.
 **/
std::optional<v3d::material::Value> readValue(v3d::material::Type type, const boost::json::value& value) {
    std::array<float, 4> read{};
    switch (type) {
        case v3d::material::Type::Boolean:
            return value.is_bool() ? std::optional<v3d::material::Value>(value.as_bool()) : std::nullopt;
        case v3d::material::Type::Integer:
            if (value.is_int64() && value.as_int64() >= std::numeric_limits<int>::min() && value.as_int64() <= std::numeric_limits<int>::max()) {
                return static_cast<int>(value.as_int64());
            }
            return std::nullopt;
        case v3d::material::Type::String:
        case v3d::material::Type::Filename:
            return value.is_string() ? std::optional<v3d::material::Value>(std::string(word(value))) : std::nullopt;
        case v3d::material::Type::Float:
        case v3d::material::Type::Vector2:
        case v3d::material::Type::Color3:
        case v3d::material::Type::Vector3:
        case v3d::material::Type::Color4:
        case v3d::material::Type::Vector4:
            break;
    }
    const int width = v3d::material::widthOf(type);
    if (!numbers(value, static_cast<std::size_t>(width), read.data())) {
        return std::nullopt;
    }
    switch (width) {
        case 1: return read[0];
        case 2: return glm::vec2(read[0], read[1]);
        case 3: return glm::vec3(read[0], read[1], read[2]);
        default: return glm::vec4(read[0], read[1], read[2], read[3]);
    }
}

Read<v3d::material::Input> readConstant(const boost::json::object& fields) {
    if (auto known = exactly(fields, { "type", "value", "colour_space" }); !known) {
        return std::unexpected(std::move(known.error()));
    }
    const std::optional<v3d::material::Type> type = v3d::material::typeNamed(word(fields.at("type")));
    if (!type) {
        return v3d::type::fail("its type is not one of a material's");
    }
    const std::optional<v3d::material::Value> value = readValue(*type, fields.at("value"));
    if (!value) {
        return v3d::type::fail("its value is not of type " + std::string(v3d::material::nameOf(*type)));
    }
    v3d::material::Constant constant{ .type = *type, .value = *value };
    if (!text(fields.at("colour_space"), &constant.colourSpace)) {
        return v3d::type::fail("its colour space is not a name");
    }
    return constant;
}

Read<v3d::material::Input> readTexture(const boost::json::object& fields) {
    if (auto known = exactly(fields, { "file", "colour_space", "uvs", "wrap_u", "wrap_v", "filter", "offset", "rotation", "uv_scale", "channel",
        "scale", "bias", "normal_scale", "green" }); !known) {
        return std::unexpected(std::move(known.error()));
    }
    v3d::material::Texture texture;
    if (!text(fields.at("file"), &texture.file) || !text(fields.at("colour_space"), &texture.colourSpace) || !text(fields.at("uvs"), &texture.uvs)) {
        return v3d::type::fail("its texture's file, colour space or UV layer is not a string");
    }
    if (!choose(WRAPS, fields.at("wrap_u"), &texture.wrapU) || !choose(WRAPS, fields.at("wrap_v"), &texture.wrapV) ||
        !choose(FILTERS, fields.at("filter"), &texture.filter) || !choose(CHANNELS, fields.at("channel"), &texture.channel) ||
        !choose(GREENS, fields.at("green"), &texture.green)) {
        return v3d::type::fail("its texture's wrap, filter, channel or green is not one there is");
    }
    if (!numbers(fields.at("offset"), 2, &texture.offset.x) || !numbers(fields.at("rotation"), 1, &texture.rotation) ||
        !numbers(fields.at("uv_scale"), 2, &texture.uvScale.x) || !numbers(fields.at("scale"), 4, &texture.scale.x) ||
        !numbers(fields.at("bias"), 4, &texture.bias.x) || !numbers(fields.at("normal_scale"), 1, &texture.normalScale)) {
        return v3d::type::fail("a number of its texture is not finite, or is missing");
    }
    return texture;
}

Read<v3d::material::Input> readInput(const boost::json::value& value) {
    if (!value.is_object() || value.as_object().size() != 1 || !value.as_object().begin()->value().is_object()) {
        return v3d::type::fail("it is not fed by one thing");
    }
    const std::string_view kind = value.as_object().begin()->key();
    const boost::json::object& fields = value.as_object().begin()->value().as_object();
    if (kind == "constant") {
        return readConstant(fields);
    }
    if (kind == "texture") {
        return readTexture(fields);
    }
    if (kind == "attribute") {
        v3d::material::Attribute attribute;
        if (fields.size() != 1 || !fields.contains("name") || !text(fields.at("name"), &attribute.name)) {
            return v3d::type::fail("its attribute has no name, or a field its version does not define");
        }
        return attribute;
    }
    if (kind == "output") {
        v3d::material::Output output;
        if (fields.size() != 2 || !fields.contains("node") || !fields.contains("output") || !text(fields.at("node"), &output.node) ||
            !text(fields.at("output"), &output.output)) {
            return v3d::type::fail("its output does not name a node and an output");
        }
        return output;
    }
    return v3d::type::fail("it is fed by " + std::string(kind) + ", which this build does not read");
}

/**
 * The definition and the inputs a shader and a node share, into either.
 * @param where what the inputs are on, which a failure names
 **/
template <typename T>
std::expected<void, v3d::type::Failure> readInputs(const std::string& where, const boost::json::object& fields, T* into) {
    if (!text(fields.at("definition"), &into->definition)) {
        return v3d::type::fail(where + ": its definition is not a name");
    }
    if (!fields.at("inputs").is_object()) {
        return v3d::type::fail(where + ": its inputs are not an object");
    }
    for (const boost::json::key_value_pair& each : fields.at("inputs").as_object()) {
        const std::string name(each.key());
        Read<v3d::material::Input> input = readInput(each.value());
        if (!input) {
            return v3d::type::fail(std::format("{} input {}: {}", where, name, input.error().reason));
        }
        into->inputs[name] = std::move(*input);
    }
    return {};
}

/**
 * The fields of a shader or a node at a version: those it had at the first, and its position after.
 **/
std::vector<std::string> fieldsAt(std::int64_t version, std::vector<std::string> first) {
    if (version >= POSITIONS) {
        first.emplace_back("position");
    }
    return first;
}

/**
 * The position of a shader or a node, whose fields have been checked, into either.
 * @param where what it is the position of, which a failure names
 **/
template <typename T>
std::expected<void, v3d::type::Failure> readPosition(const std::string& where, const boost::json::object& fields, T* into) {
    if (!fields.contains("position") || fields.at("position").is_null()) {
        return {};
    }
    if (!numbers(fields.at("position"), 2, &into->position.emplace().x)) {
        return v3d::type::fail(where + ": its position is not two finite numbers");
    }
    return {};
}

/**
 * Read a terminal's shader, or none for null.
 **/
std::expected<void, v3d::type::Failure> readShader(std::int64_t version, const std::string& terminal, const boost::json::value& value,
    std::optional<v3d::material::Shader>* into) {
    if (value.is_null()) {
        return {};
    }
    if (!value.is_object()) {
        return v3d::type::fail("its " + terminal + " is not a shader");
    }
    const boost::json::object& fields = value.as_object();
    if (auto known = exactly(fields, fieldsAt(version, { "definition", "version", "inputs" })); !known) {
        return v3d::type::fail(terminal + ": " + known.error().reason);
    }
    v3d::material::Shader& shader = into->emplace();
    if (!text(fields.at("version"), &shader.version)) {
        return v3d::type::fail(terminal + ": its version is not a string");
    }
    return readInputs(terminal, fields, &shader).and_then([&]() { return readPosition(terminal, fields, &shader); });
}

};  // namespace

/**
 **/
boost::json::object MaterialCodec::encode(const v3d::material::Material& material) {
    boost::json::object nodes;
    for (const auto& [name, node] : material.nodes) {
        nodes[name] = boost::json::object{ { "definition", node.definition }, { "inputs", writeInputs(node.inputs) }, { "position", json(node.position) } };
    }
    return { { "surface", writeShader(material.surface) }, { "displacement", writeShader(material.displacement) },
        { "volume", writeShader(material.volume) }, { "nodes", std::move(nodes) } };
}

/**
 **/
std::expected<v3d::material::Material, v3d::type::Failure> MaterialCodec::decode(std::int64_t version, const boost::json::object& payload) {
    if (version > VERSION) {
        return v3d::type::fail("it was written by a later build");
    }
    if (version < 1) {
        return v3d::type::fail("it has no version this build can read");
    }
    v3d::material::Material material;
    auto read = exactly(payload, { "surface", "displacement", "volume", "nodes" })
        .and_then([&]() { return readShader(version, "surface", payload.at("surface"), &material.surface); })
        .and_then([&]() { return readShader(version, "displacement", payload.at("displacement"), &material.displacement); })
        .and_then([&]() { return readShader(version, "volume", payload.at("volume"), &material.volume); });
    if (!read) {
        return std::unexpected(std::move(read.error()));
    }
    if (!payload.at("nodes").is_object()) {
        return v3d::type::fail("its nodes are not an object");
    }
    for (const boost::json::key_value_pair& each : payload.at("nodes").as_object()) {
        const std::string name(each.key());
        if (!each.value().is_object()) {
            return v3d::type::fail("node " + name + " is not an object");
        }
        const boost::json::object& fields = each.value().as_object();
        if (auto known = exactly(fields, fieldsAt(version, { "definition", "inputs" })); !known) {
            return v3d::type::fail("node " + name + ": " + known.error().reason);
        }
        v3d::material::Node& node = material.nodes[name];
        auto filled = readInputs("node " + name, fields, &node).and_then([&]() { return readPosition("node " + name, fields, &node); });
        if (!filled) {
            return std::unexpected(std::move(filled.error()));
        }
    }
    return material;
}

};  // namespace v3d::editor::store
