/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "MaterialInputs.h"

#include <api/material/Attribute.h>
#include <api/material/Constant.h>
#include <api/material/Input.h>
#include <api/material/Material.h>
#include <api/material/materialx/Definition.h>
#include <api/material/materialx/Port.h>
#include <api/material/OpenPbr.h>
#include <api/material/Texture.h>
#include <api/material/Type.h>
#include <api/type/Failure.h>
#include <vertical3d/src/command/Material.h>
#include <vertical3d/src/control/shading/InputWidgets.h>
#include <vertical3d/src/control/shading/PatternGraph.h>
#include <vertical3d/src/scene/look/Choices.h>
#include <vertical3d/src/scene/look/Libraries.h>
#include <vertical3d/src/script/Arguments.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <expected>
#include <limits>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::app {

namespace {

using Address = MaterialInputs::Address;

/**
 * The arguments that feed an input, of which a script gives one.
 **/
constexpr std::array<const char*, 7> FEEDS{ "value", "color", "vector", "text", "file", "on", "attribute" };

/**
 * The argument that gives a constant of a type, and what it is, as a refusal says it.
 **/
std::pair<const char*, const char*> feedOf(v3d::material::Type type) {
    switch (type) {
        case v3d::material::Type::Boolean: return { "on", "true or false" };
        case v3d::material::Type::Integer: return { "value", "a whole number" };
        case v3d::material::Type::Float: return { "value", "a number" };
        case v3d::material::Type::Color3: return { "color", "a color of three numbers" };
        case v3d::material::Type::Color4: return { "color", "a color of four numbers" };
        case v3d::material::Type::Vector2: return { "vector", "a vector of two numbers" };
        case v3d::material::Type::Vector3: return { "vector", "a vector of three numbers" };
        case v3d::material::Type::Vector4: return { "vector", "a vector of four numbers" };
        case v3d::material::Type::String: return { "text", "text" };
        case v3d::material::Type::Filename: return { "file", "a file" };
    }
    return { "", "" };
}

/**
 * What feeds an input of a material now, or none when it is not set.
 **/
std::optional<v3d::material::Input> feeding(const v3d::material::Material& material, const Address& address) {
    v3d::material::Material held = material;
    const std::map<std::string, v3d::material::Input>* const inputs = command::Material::inputsOf(&held, address);
    if (inputs == nullptr) {
        return std::nullopt;
    }
    const auto found = inputs->find(address.input);
    return found == inputs->end() ? std::nullopt : std::optional(found->second);
}

/**
 * Two, three or four numbers as a value.
 **/
v3d::material::Value valueOf(const std::vector<float>& numbers) {
    switch (numbers.size()) {
        case 2: return glm::vec2(numbers[0], numbers[1]);
        case 3: return glm::vec3(numbers[0], numbers[1], numbers[2]);
        default: return glm::vec4(numbers[0], numbers[1], numbers[2], numbers[3]);
    }
}

/**
 * Up to four numbers, each one left out as it is in others.
 **/
glm::vec4 filled(const std::vector<float>& numbers, const glm::vec4& others) {
    glm::vec4 made = others;
    for (std::size_t index = 0; index < std::min<std::size_t>(numbers.size(), 4); index++) {
        made[static_cast<glm::vec4::length_type>(index)] = numbers[index];
    }
    return made;
}

/**
 * Read a choice when it is given.
 **/
template <typename E, std::size_t N>
MaterialInputs::Read<void> chosen(const script::Arguments& arguments, const char* name, const std::array<std::string_view, N>& names, E* choice) {
    const std::optional<std::string> given = arguments.has(name) ? std::optional(std::string(arguments.values().at(name).as_string())) : std::nullopt;
    if (!given || scene::look::choose(names, *given, choice)) {
        return {};
    }
    std::string listed;
    for (std::size_t index = 0; index < N; index++) {
        const std::string between = index + 1 == N ? " or " : ", ";
        listed += (index == 0 ? std::string() : between) + std::string(names.at(index));
    }
    return v3d::type::fail(std::string(name) + " is " + listed);
}

};  // namespace

/**
 **/
MaterialInputs::MaterialInputs(script::Arguments* arguments, const boost::filesystem::path& directory) :
    arguments_(arguments),
    directory_(directory) {
}

/**
 **/
std::string MaterialInputs::text(const char* name) const {
    return arguments_->has(name) ? arguments_->text(name, []() { return std::string(); }) : std::string();
}

/**
 **/
std::string MaterialInputs::file(const char* name) const {
    const boost::filesystem::path named(text(name));
    return named.empty() ? std::string() : boost::filesystem::absolute(directory_ / named).generic_string();
}

/**
 **/
MaterialInputs::Read<Address> MaterialInputs::address() const {
    Address made{ .input = text("input") };
    if (arguments_->has("node")) {
        made.owner = Address::Owner::Node;
        made.node = text("node");
        return made;
    }
    const std::string terminal = text("terminal");
    if (terminal.empty() || terminal == "surface") {
        return made;
    }
    if (terminal != "displacement" && terminal != "volume") {
        return v3d::type::fail("a terminal is surface, displacement or volume");
    }
    made.owner = terminal == "displacement" ? Address::Owner::Displacement : Address::Owner::Volume;
    return made;
}

/**
 **/
MaterialInputs::Read<MaterialInputs::Taken> MaterialInputs::takenBy(const v3d::material::Material& material, const Address& address) {
    v3d::material::Material held = material;
    if (command::Material::inputsOf(&held, address) == nullptr) {
        return v3d::type::fail("material " + material.name + " has no " + command::Material::ownerOf(address));
    }
    const std::string name = control::shading::PatternGraph::definitionOf(material, address);
    if (name == v3d::material::kOpenPbrSurface) {
        if (const v3d::material::Parameter* const parameter = v3d::material::openPbrInput(address.input)) {
            return Taken{ .type = parameter->type, .uniform = parameter->uniform };
        }
    } else if (const v3d::material::materialx::Definition* const definition = scene::look::definitions().find(name)) {
        if (const v3d::material::materialx::Port* const port = definition->input(address.input)) {
            return Taken{ .type = port->type, .uniform = port->uniform };
        }
    }
    return v3d::type::fail("the " + command::Material::ownerOf(address) + " has no input called " + address.input);
}

/**
 **/
bool MaterialInputs::Taken::varies() const {
    return !uniform && type != v3d::material::Type::Boolean && type != v3d::material::Type::Integer && type != v3d::material::Type::String &&
        type != v3d::material::Type::Filename;
}

/**
 **/
MaterialInputs::Read<void> MaterialInputs::has(const v3d::material::Material& material, const Address& address) {
    if (feeding(material, address)) {
        return {};
    }
    return takenBy(material, address).transform([](const Taken& /*taken*/) {});
}

/**
 **/
MaterialInputs::Read<v3d::material::Input> MaterialInputs::value(const v3d::material::Material& material, const Address& address) const {
    const Read<Taken> taken = takenBy(material, address);
    if (!taken) {
        return std::unexpected(taken.error());
    }
    const auto feeds = std::ranges::count_if(FEEDS, [this](const char* name) { return arguments_->has(name); });
    if (feeds > 1) {
        return v3d::type::fail("one of value, color, vector, text, file, on and attribute is given");
    }
    if (arguments_->has("attribute")) {
        if (!taken->varies()) {
            return v3d::type::fail(address.input + " takes no attribute");
        }
        const std::string name = text("attribute");
        return name.empty() ? Read<v3d::material::Input>(v3d::type::fail("an attribute is named")) : v3d::material::Attribute{ .name = name };
    }
    const auto [argument, described] = feedOf(taken->type);
    const std::string refused = address.input + " takes " + described + ", given as " + argument;
    if (!arguments_->has(argument)) {
        return v3d::type::fail(refused);
    }
    v3d::material::Constant constant{ .type = taken->type };
    switch (taken->type) {
        case v3d::material::Type::Boolean:
            constant.value = arguments_->boolean("on", []() { return false; });
            break;
        case v3d::material::Type::Integer: {
            const double number = arguments_->number("value", []() { return 0.0; });
            if (number != std::floor(number) || std::abs(number) > static_cast<double>(std::numeric_limits<int>::max())) {
                return v3d::type::fail(refused);
            }
            constant.value = static_cast<int>(number);
            break;
        }
        case v3d::material::Type::Float:
            constant.value = static_cast<float>(arguments_->number("value", []() { return 0.0; }));
            break;
        case v3d::material::Type::String:
            constant.value = text("text");
            break;
        case v3d::material::Type::Filename:
            constant.value = file("file");
            constant.colourSpace = text("space");
            break;
        case v3d::material::Type::Color3:
        case v3d::material::Type::Color4:
        case v3d::material::Type::Vector2:
        case v3d::material::Type::Vector3:
        case v3d::material::Type::Vector4: {
            const std::vector<float> numbers = arguments_->numbers(argument);
            if (numbers.size() != static_cast<std::size_t>(v3d::material::widthOf(taken->type))) {
                return v3d::type::fail(refused);
            }
            constant.value = valueOf(numbers);
            if (v3d::material::isColour(taken->type)) {
                constant.colourSpace = arguments_->has("space") ? text("space") : std::string(control::shading::InputWidgets::COLOUR_SPACE);
            }
            break;
        }
    }
    return constant;
}

/**
 **/
MaterialInputs::Read<v3d::material::Input> MaterialInputs::texture(const v3d::material::Material& material, const Address& address) const {
    const Read<Taken> taken = takenBy(material, address);
    if (!taken) {
        return std::unexpected(taken.error());
    }
    if (!taken->varies()) {
        return v3d::type::fail(address.input + " takes no texture");
    }
    const std::optional<v3d::material::Input> held = feeding(material, address);
    v3d::material::Texture made = held && std::holds_alternative<v3d::material::Texture>(*held) ? std::get<v3d::material::Texture>(*held) :
        v3d::material::Texture();
    if (arguments_->has("file")) {
        made.file = file("file");
    }
    if (made.file.empty()) {
        return v3d::type::fail("a file is given, since " + address.input + " has no texture");
    }
    const auto given = [this](const char* name) { return arguments_->has(name); };
    if (v3d::material::isNormal(address.input)) {
        if (given("channel") || given("scale") || given("bias")) {
            return v3d::type::fail("a normal map takes no channel, scale or bias");
        }
    } else if (given("normal_scale") || given("green")) {
        return v3d::type::fail("only a normal map takes a normal_scale or a green, and " + address.input + " is not a normal");
    }
    if (given("space")) {
        made.colourSpace = text("space");
    }
    if (given("uvs")) {
        made.uvs = text("uvs");
    }
    return choices(&made).transform([this, &made]() {
        mapping(&made);
        return v3d::material::Input(made);
    });
}

/**
 **/
MaterialInputs::Read<void> MaterialInputs::choices(v3d::material::Texture* texture) const {
    return chosen(*arguments_, "wrap_u", scene::look::WRAPS, &texture->wrapU)
        .and_then([this, texture]() { return chosen(*arguments_, "wrap_v", scene::look::WRAPS, &texture->wrapV); })
        .and_then([this, texture]() { return chosen(*arguments_, "filter", scene::look::FILTERS, &texture->filter); })
        .and_then([this, texture]() { return chosen(*arguments_, "channel", scene::look::CHANNELS, &texture->channel); })
        .and_then([this, texture]() { return chosen(*arguments_, "green", scene::look::GREENS, &texture->green); });
}

/**
 **/
void MaterialInputs::mapping(v3d::material::Texture* texture) const {
    if (arguments_->has("offset")) {
        texture->offset = glm::vec2(filled(arguments_->numbers("offset"), glm::vec4(0.0F)));
    }
    if (arguments_->has("uv_scale")) {
        texture->uvScale = glm::vec2(filled(arguments_->numbers("uv_scale"), glm::vec4(1.0F)));
    }
    if (arguments_->has("rotation")) {
        texture->rotation = glm::radians(static_cast<float>(arguments_->number("rotation", []() { return 0.0; })));
    }
    if (arguments_->has("scale")) {
        texture->scale = filled(arguments_->numbers("scale"), glm::vec4(1.0F));
    }
    if (arguments_->has("bias")) {
        texture->bias = filled(arguments_->numbers("bias"), glm::vec4(0.0F));
    }
    if (arguments_->has("normal_scale")) {
        texture->normalScale = static_cast<float>(arguments_->number("normal_scale", []() { return 1.0; }));
    }
}

};  // namespace v3d::editor::app
