/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "MaterialCommands.h"

#include <api/material/Constant.h>
#include <api/material/Material.h>
#include <api/material/materialx/Definition.h>
#include <api/material/materialx/Port.h>
#include <api/material/OpenPbr.h>
#include <api/material/Type.h>
#include <api/type/Failure.h>
#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/Subjects.h>
#include <vertical3d/src/command/Material.h>
#include <vertical3d/src/control/shading/InputWidgets.h>
#include <vertical3d/src/control/shading/PatternGraph.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/scene/look/Libraries.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/script/Arguments.h>
#include <vertical3d/src/script/Parameter.h>

#include <cmath>
#include <expected>
#include <limits>
#include <optional>
#include <string>

#include <boost/shared_ptr.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::app {

namespace {

using Address = command::Material::Address;

/**
 * Why a terminal that is none of a material's is refused.
 **/
const char* const NO_TERMINAL = "a terminal is surface, displacement or volume";

/**
 * What an input of a type takes, as the end of the sentence that refuses any other value.
 **/
std::string taken(v3d::material::Type type) {
    if (v3d::material::isColour(type)) {
        return " takes a color";
    }
    if (type == v3d::material::Type::Vector3) {
        return " takes a vector";
    }
    return type == v3d::material::Type::Float || type == v3d::material::Type::Integer ? " takes a value" : " is not a number, a color or a vector";
}

/**
 * A text a script gave, or an empty one, which is not listed as given.
 **/
std::string given(script::Arguments* arguments, const char* name) {
    return arguments->has(name) ? arguments->text(name, []() { return std::string(); }) : std::string();
}

/**
 * The input a script names: one of a pattern node, or of a terminal, which is the surface unless
 * it says another. There is none for a terminal that is not one.
 **/
std::optional<Address> addressed(script::Arguments* arguments) {
    Address made{ .input = given(arguments, "input") };
    if (arguments->has("node")) {
        made.owner = Address::Owner::Node;
        made.node = given(arguments, "node");
        return made;
    }
    const std::string terminal = given(arguments, "terminal");
    if (terminal.empty() || terminal == "surface") {
        return made;
    }
    if (terminal != "displacement" && terminal != "volume") {
        return std::nullopt;
    }
    made.owner = terminal == "displacement" ? Address::Owner::Displacement : Address::Owner::Volume;
    return made;
}

/**
 * The type of an input of a material, or none when the material or the definition has no such
 * input.
 **/
std::optional<v3d::material::Type> typeOf(const v3d::material::Material& material, const Address& address) {
    v3d::material::Material held = material;
    if (command::Material::inputsOf(&held, address) == nullptr) {
        return std::nullopt;
    }
    const std::string name = control::shading::PatternGraph::definitionOf(material, address);
    if (name == v3d::material::kOpenPbrSurface) {
        const v3d::material::Parameter* const parameter = v3d::material::openPbrInput(address.input);
        return parameter == nullptr ? std::nullopt : std::optional(parameter->type);
    }
    const v3d::material::materialx::Definition* const definition = scene::look::definitions().find(name);
    const v3d::material::materialx::Port* const port = definition == nullptr ? nullptr : definition->input(address.input);
    return port == nullptr ? std::nullopt : std::optional(port->type);
}

};  // namespace

/**
 **/
MaterialCommands::MaterialCommands(const Parts& parts) :
    parts_(parts) {
}

/**
 **/
void MaterialCommands::registerCommands(CommandTable* table) const {
    const Parts parts = parts_;
    table->script("material::create", { { "name", script::Type::Text } }, [parts](script::Arguments* arguments) {
        // a name left out is the one a new material is given
        const std::string name = arguments->has("name") ? arguments->text("name", []() { return std::string(); }) : std::string();
        return parts.reporter.report(parts.document->createMaterial(name));
    });
    table->script("material::set", { { "material", script::Type::Text }, { "input", script::Type::Text }, { "value", script::Type::Number },
        { "color", script::Type::Vector }, { "vector", script::Type::Vector }, { "space", script::Type::Text }, { "node", script::Type::Text },
        { "terminal", script::Type::Text } }, [this](script::Arguments* arguments) { return set(arguments); });
    table->script("material::add_node", { { "material", script::Type::Text }, { "definition", script::Type::Text }, { "name", script::Type::Text } },
        [this](script::Arguments* arguments) { return add(arguments); });
    table->script("material::link", { { "material", script::Type::Text }, { "from", script::Type::Text }, { "output", script::Type::Text },
        { "input", script::Type::Text }, { "node", script::Type::Text }, { "terminal", script::Type::Text } },
        [this](script::Arguments* arguments) { return link(arguments); });
    table->script("material::assign", { { "items", script::Type::Items }, { "material", script::Type::Text } },
        [this](script::Arguments* arguments) { return assign(arguments); });
}

/**
 **/
std::expected<boost::shared_ptr<const v3d::material::Material>, v3d::type::Failure> MaterialCommands::material(script::Arguments* arguments,
    const std::string& command) const {
    if (!arguments->has("material")) {
        return v3d::type::fail(command + ": a material is given");
    }
    const std::string name = given(arguments, "material");
    boost::shared_ptr<const v3d::material::Material> found = parts_.document->scene()->materialNamed(name);
    if (!found) {
        return v3d::type::fail(command + ": there is no material called " + name);
    }
    return found;
}

/**
 **/
Ran MaterialCommands::set(script::Arguments* arguments) const {
    const auto held = material(arguments, "set");
    if (!held) {
        return parts_.reporter.refuse(held.error().reason);
    }
    if (!arguments->has("input")) {
        return parts_.reporter.refuse("set: an input, such as base_color, is given");
    }
    const std::optional<Address> address = addressed(arguments);
    if (!address) {
        return parts_.reporter.refuse(NO_TERMINAL);
    }
    const std::optional<v3d::material::Type> type = typeOf(**held, *address);
    if (!type) {
        return parts_.reporter.refuse("set: the " + command::Material::ownerOf(*address) + " has no input called " + address->input);
    }
    v3d::material::Constant constant{ .type = *type };
    const auto number = [arguments]() { return arguments->number("value", []() { return 0.0; }); };
    const auto vector = [arguments](const char* name) { return arguments->vector(name, []() { return glm::vec3(0.0F); }); };
    if (v3d::material::isColour(*type) && arguments->has("color")) {
        constant.value = vector("color");
        constant.colourSpace = arguments->has("space") ? given(arguments, "space") : std::string(control::shading::InputWidgets::COLOUR_SPACE);
    } else if (*type == v3d::material::Type::Vector3 && arguments->has("vector")) {
        constant.value = vector("vector");
    } else if (*type == v3d::material::Type::Float && arguments->has("value")) {
        constant.value = static_cast<float>(number());
    } else if (*type == v3d::material::Type::Integer && arguments->has("value")) {
        const double value = number();
        if (value != std::floor(value) || std::abs(value) > static_cast<double>(std::numeric_limits<int>::max())) {
            return parts_.reporter.refuse("set: " + address->input + " takes a whole number");
        }
        constant.value = static_cast<int>(value);
    } else {
        return parts_.reporter.refuse("set: " + address->input + taken(*type));
    }
    return parts_.reporter.report(parts_.document->setMaterialInput((*held)->id, *address, constant));
}

/**
 **/
Ran MaterialCommands::add(script::Arguments* arguments) const {
    const auto held = material(arguments, "add_node");
    if (!held) {
        return parts_.reporter.refuse(held.error().reason);
    }
    if (!arguments->has("definition")) {
        return parts_.reporter.refuse("add_node: a MaterialX definition, such as ND_noise3d_color3, is given");
    }
    return parts_.reporter.report(parts_.document->addPatternNode((*held)->id,
        { .definition = given(arguments, "definition"), .name = given(arguments, "name") }));
}

/**
 **/
Ran MaterialCommands::link(script::Arguments* arguments) const {
    const auto held = material(arguments, "link");
    if (!held) {
        return parts_.reporter.refuse(held.error().reason);
    }
    if (!arguments->has("from") || !arguments->has("input")) {
        return parts_.reporter.refuse("link: the node to read from, and an input, are given");
    }
    const std::optional<Address> address = addressed(arguments);
    if (!address) {
        return parts_.reporter.refuse(NO_TERMINAL);
    }
    return parts_.reporter.report(parts_.document->linkPatterns((*held)->id,
        { .fed = address, .from = { .node = given(arguments, "from"), .output = given(arguments, "output") } }));
}

/**
 **/
Ran MaterialCommands::assign(script::Arguments* arguments) const {
    const auto held = material(arguments, "assign");
    if (!held) {
        return parts_.reporter.refuse(held.error().reason);
    }
    return parts_.reporter.report(items(*parts_.document->scene(), arguments, "items", "assign").and_then(
        [this, &held](const scene::Items& items) { return parts_.document->assignMaterial(items, (*held)->id); }));
}

};  // namespace v3d::editor::app
