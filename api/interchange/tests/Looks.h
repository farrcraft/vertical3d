/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/interchange/Imported.h>
#include <api/material/Attribute.h>
#include <api/material/Constant.h>
#include <api/material/Input.h>
#include <api/material/Material.h>
#include <api/material/Node.h>
#include <api/material/OpenPbr.h>
#include <api/material/Output.h>
#include <api/material/Shader.h>
#include <api/material/Texture.h>
#include <api/material/tests/Required.h>
#include <api/material/Type.h>

#include <algorithm>
#include <map>
#include <string>
#include <string_view>
#include <variant>

#include <boost/filesystem/path.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/common.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>
#include <glm/vector_relational.hpp>

/**
 * What the glTF and USD suites hold a read material to: every input of its surface, compared with
 * the inputs a case expects.
 **/
namespace v3d::interchange::test {

using Inputs = std::map<std::string, v3d::material::Input>;

/**
 * What a channel's samples are multiplied by, and what is then added to them.
 **/
struct Adjustment {
    float scale = 1.0F;
    float bias = 0.0F;
};

inline v3d::material::Input number(float value) {
    return v3d::material::Constant { .type = v3d::material::Type::Float, .value = value, .colourSpace = {} };
}

inline v3d::material::Input whole(int value) {
    return v3d::material::Constant { .type = v3d::material::Type::Integer, .value = value, .colourSpace = {} };
}

inline v3d::material::Input flag(bool value) {
    return v3d::material::Constant { .type = v3d::material::Type::Boolean, .value = value, .colourSpace = {} };
}

inline v3d::material::Input colour(float red, float green, float blue, const std::string& space = "lin_rec709_scene") {
    return v3d::material::Constant { .type = v3d::material::Type::Color3, .value = glm::vec3(red, green, blue), .colourSpace = space };
}

/**
 * A texture of a file in the fixtures' textures directory, whose other values a case sets.
 **/
inline v3d::material::Texture image(const std::string& file, const std::string& space) {
    v3d::material::Texture texture;
    texture.file = file;
    texture.colourSpace = space;
    return texture;
}

/**
 * The output of a node of the material's patterns.
 **/
inline v3d::material::Output from(const std::string& node, const std::string& output = {}) {
    return { .node = node, .output = output };
}

/**
 * One channel of an image of data, scaled and biased.
 **/
inline v3d::material::Texture channel(const std::string& file, v3d::material::Texture::Channel read, const Adjustment& adjustment = {}) {
    v3d::material::Texture texture = image(file, "data");
    texture.channel = read;
    texture.scale.x = adjustment.scale;
    texture.bias.x = adjustment.bias;
    return texture;
}

/**
 * An input as text, for what a failed check says.
 **/
inline std::string described(const v3d::material::Input& input) {
    const auto joined = [](const glm::vec4& value) {
        return "(" + std::to_string(value.x) + ", " + std::to_string(value.y) + ", " + std::to_string(value.z) + ", " + std::to_string(value.w) + ")";
    };
    if (const auto* constant = std::get_if<v3d::material::Constant>(&input)) {
        std::string value = "a value";
        if (const auto* one = std::get_if<float>(&constant->value)) {
            value = std::to_string(*one);
        } else if (const auto* three = std::get_if<glm::vec3>(&constant->value)) {
            value = joined(glm::vec4(*three, 0.0F));
        } else if (const auto* held = std::get_if<bool>(&constant->value)) {
            value = *held ? "true" : "false";
        }
        return value + " in " + constant->colourSpace;
    }
    if (const auto* texture = std::get_if<v3d::material::Texture>(&input)) {
        return texture->file + " in " + texture->colourSpace + " uvs " + texture->uvs + " channel " + std::to_string(static_cast<int>(texture->channel)) + " scale " +
            joined(texture->scale) + " bias " + joined(texture->bias) + " placed " + joined(glm::vec4(texture->offset, texture->uvScale)) + " turned " +
            std::to_string(texture->rotation) + " normal " + std::to_string(texture->normalScale) + " green " +
            std::to_string(static_cast<int>(texture->green)) + " wraps " + std::to_string(static_cast<int>(texture->wrapU)) +
            std::to_string(static_cast<int>(texture->wrapV)) + " filter " + std::to_string(static_cast<int>(texture->filter));
    }
    if (const auto* attribute = std::get_if<v3d::material::Attribute>(&input)) {
        return "attribute " + attribute->name;
    }
    const auto& output = std::get<v3d::material::Output>(input);
    return "node " + output.node + "." + output.output;
}

inline bool close(const glm::vec4& one, const glm::vec4& other) {
    constexpr float TOLERANCE = 0.0002F;
    return glm::all(glm::lessThanEqual(glm::abs(one - other), glm::vec4(TOLERANCE)));
}

/**
 * Whether an input read is the one a case expects, its numbers within the rounding of a file's. An
 * expected texture names its file by the end of its path, and the one read by the whole of it.
 **/
inline bool same(const v3d::material::Input& read, const v3d::material::Input& expected) {
    if (read.index() != expected.index()) {
        return false;
    }
    if (const auto* constant = std::get_if<v3d::material::Constant>(&read)) {
        const auto& other = std::get<v3d::material::Constant>(expected);
        if (constant->type != other.type || constant->colourSpace != other.colourSpace || constant->value.index() != other.value.index()) {
            return false;
        }
        if (const auto* one = std::get_if<float>(&constant->value)) {
            return close(glm::vec4(*one), glm::vec4(std::get<float>(other.value)));
        }
        if (const auto* three = std::get_if<glm::vec3>(&constant->value)) {
            return close(glm::vec4(*three, 0.0F), glm::vec4(std::get<glm::vec3>(other.value), 0.0F));
        }
        return constant->value == other.value;
    }
    if (const auto* texture = std::get_if<v3d::material::Texture>(&read)) {
        const auto& other = std::get<v3d::material::Texture>(expected);
        v3d::material::Texture matched = *texture;
        const bool numbers = close(matched.scale, other.scale) && close(matched.bias, other.bias) &&
            close(glm::vec4(matched.offset, matched.uvScale), glm::vec4(other.offset, other.uvScale)) &&
            close(glm::vec4(matched.rotation, matched.normalScale, 0.0F, 0.0F), glm::vec4(other.rotation, other.normalScale, 0.0F, 0.0F));
        // an image within the file has no directory, and any other is named by its whole path
        const bool file = matched.file == other.file || (boost::filesystem::path(matched.file).is_absolute() && matched.file.ends_with("/" + other.file));
        matched.scale = other.scale;
        matched.bias = other.bias;
        matched.offset = other.offset;
        matched.uvScale = other.uvScale;
        matched.rotation = other.rotation;
        matched.normalScale = other.normalScale;
        matched.file = other.file;
        return numbers && file && matched == other;
    }
    return read == expected;
}

inline const v3d::material::Material& materialNamed(const Imported& imported, std::string_view name) {
    const auto found = std::ranges::find(imported.scene.materials, name, &v3d::material::Material::name);
    BOOST_REQUIRE_MESSAGE(found != imported.scene.materials.end(), "no material is named " + std::string(name));
    return *found;
}

/**
 * Check that a material's surface is OpenPBR Surface with the inputs expected and no other.
 **/
inline void checkSurface(const Imported& imported, const std::string& name, const Inputs& expected) {
    const v3d::material::Material& material = materialNamed(imported, name);
    BOOST_REQUIRE_MESSAGE(material.surface.has_value(), name + " has no surface");
    const v3d::material::Shader& surface = v3d::material::test::required(material.surface);
    BOOST_CHECK_EQUAL(surface.definition, std::string(v3d::material::kOpenPbrSurface));
    for (const auto& [input, value] : expected) {
        const auto read = surface.inputs.find(input);
        BOOST_CHECK_MESSAGE(read != surface.inputs.end(), name << " has no " << input);
        if (read != surface.inputs.end()) {
            BOOST_CHECK_MESSAGE(same(read->second, value), name << "'s " << input << " is " << described(read->second) << ", not " << described(value));
        }
    }
    for (const auto& [input, value] : surface.inputs) {
        BOOST_CHECK_MESSAGE(expected.contains(input), name << " has " << input << " as " << described(value) << ", which was not expected");
    }
}

/**
 * Check that a node of a material's patterns is of the definition expected, with the inputs
 * expected and no other.
 **/
inline void checkNode(const Imported& imported, const std::string& name, const std::string& node, const v3d::material::Node& expected) {
    const v3d::material::Material& material = materialNamed(imported, name);
    const auto found = material.nodes.find(node);
    BOOST_REQUIRE_MESSAGE(found != material.nodes.end(), name + " has no node " + node);
    BOOST_CHECK_EQUAL(found->second.definition, expected.definition);
    BOOST_CHECK_EQUAL(found->second.inputs.size(), expected.inputs.size());
    for (const auto& [input, value] : expected.inputs) {
        const auto read = found->second.inputs.find(input);
        BOOST_CHECK_MESSAGE(read != found->second.inputs.end() && same(read->second, value), name << "'s " << node << " does not have the " << input << " expected");
    }
}

inline bool hasNote(const Imported& imported, std::string_view text) {
    return std::ranges::any_of(imported.notes, [text](const std::string& note) { return note.find(text) != std::string::npos; });
}

};  // namespace v3d::interchange::test
