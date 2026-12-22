/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "MaterialCommands.h"

#include <api/material/Constant.h>
#include <api/material/Material.h>
#include <api/material/OpenPbr.h>
#include <api/material/Type.h>
#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/Subjects.h>
#include <vertical3d/src/control/shading/InputRows.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/script/Arguments.h>
#include <vertical3d/src/script/Parameter.h>

#include <string>

#include <boost/shared_ptr.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::app {

namespace {

/**
 * What an input of a type takes, as the end of the sentence that refuses any other value.
 **/
std::string taken(v3d::material::Type type) {
    if (v3d::material::isColour(type)) {
        return " takes a color";
    }
    return type == v3d::material::Type::Float ? " takes a value" : " is neither a number nor a color";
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
        { "color", script::Type::Vector } }, [this](script::Arguments* arguments) { return set(arguments); });
    table->script("material::assign", { { "items", script::Type::Items }, { "material", script::Type::Text } },
        [this](script::Arguments* arguments) { return assign(arguments); });
}

/**
 **/
Ran MaterialCommands::set(script::Arguments* arguments) const {
    const auto empty = []() { return std::string(); };
    if (!arguments->has("material") || !arguments->has("input")) {
        return parts_.reporter.refuse("set: a material and an input, such as base_color, are given");
    }
    const std::string name = arguments->text("material", empty);
    const boost::shared_ptr<const v3d::material::Material> material = parts_.document->scene()->materialNamed(name);
    if (!material) {
        return parts_.reporter.refuse("set: there is no material called " + name);
    }
    const std::string input = arguments->text("input", empty);
    const v3d::material::Parameter* const parameter = v3d::material::openPbrInput(input);
    if (parameter == nullptr) {
        return parts_.reporter.refuse("set: a surface has no input called " + input);
    }
    v3d::material::Constant constant{ .type = parameter->type };
    if (v3d::material::isColour(parameter->type) && arguments->has("color")) {
        constant.value = arguments->vector("color", []() { return glm::vec3(0.0F); });
        constant.colourSpace = control::shading::InputRows::COLOUR_SPACE;
    } else if (parameter->type == v3d::material::Type::Float && arguments->has("value")) {
        constant.value = static_cast<float>(arguments->number("value", []() { return 0.0; }));
    } else {
        return parts_.reporter.refuse("set: " + input + taken(parameter->type));
    }
    return parts_.reporter.report(parts_.document->setMaterialInput(material->id, { .input = input }, constant));
}

/**
 **/
Ran MaterialCommands::assign(script::Arguments* arguments) const {
    if (!arguments->has("material")) {
        return parts_.reporter.refuse("assign: a material is given");
    }
    const std::string name = arguments->text("material", []() { return std::string(); });
    const boost::shared_ptr<const v3d::material::Material> material = parts_.document->scene()->materialNamed(name);
    if (!material) {
        return parts_.reporter.refuse("assign: there is no material called " + name);
    }
    return parts_.reporter.report(items(*parts_.document->scene(), arguments, "items", "assign").and_then(
        [this, &material](const scene::Items& items) { return parts_.document->assignMaterial(items, material->id); }));
}

};  // namespace v3d::editor::app
