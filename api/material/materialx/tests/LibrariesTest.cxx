/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/material/Constant.h>
#include <api/material/Material.h>
#include <api/material/materialx/Libraries.h>
#include <api/material/materialx/tests/Libraries.h>
#include <api/material/materialx/Translate.h>
#include <api/material/Node.h>
#include <api/material/OpenPbr.h>
#include <api/material/Output.h>
#include <api/material/Shader.h>
#include <api/material/Texture.h>
#include <api/material/Type.h>
#include <api/material/tests/Required.h>
#include <api/type/Failure.h>
#include <MaterialXCore/Definition.h>
#include <MaterialXCore/Document.h>
#include <MaterialXCore/Interface.h>
#include <MaterialXCore/Value.h>

#include <algorithm>
#include <cstddef>
#include <expected>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <boost/test/unit_test.hpp>
#include <glm/vec3.hpp>

namespace {

namespace mx = MaterialX;

using v3d::material::Constant;
using v3d::material::Material;
using v3d::material::Node;
using v3d::material::Output;
using v3d::material::Shader;
using v3d::material::Texture;
using v3d::material::Type;
using v3d::material::test::required;
using v3d::material::materialx::test::libraries;

bool reports(const std::vector<std::string>& found, std::string_view text) {
    return std::ranges::any_of(found, [text](const std::string& each) {
        return each.find(text) != std::string::npos;
    });
}

/** The first number of an attribute such as uimin="0,0,0", or none when it is not set. **/
std::optional<float> boundOf(const mx::InputPtr& input, const std::string& attribute) {
    const std::string& text = input->getAttribute(attribute);
    if (text.empty()) {
        return std::nullopt;
    }
    return std::stof(text.substr(0, text.find(',')));
}

Constant number(float value) {
    return Constant { .type = Type::Float, .value = value, .colourSpace = {} };
}

BOOST_AUTO_TEST_SUITE(materialx_libraries_test)

// a directory that is not there gives a failure that names it
BOOST_AUTO_TEST_CASE(a_missing_directory_is_a_failure) {
    const std::expected<mx::DocumentPtr, v3d::type::Failure> read = v3d::material::materialx::readLibraries("no/such/libraries");
    BOOST_TEST_REQUIRE(!read.has_value());
    BOOST_TEST(read.error().reason.find("no/such/libraries") != std::string::npos);
}

// the core's table of OpenPBR's inputs is MaterialX's definition of it, input by input: each name,
// type, default, bound, label and lobe, in the definition's order, at the definition's version
BOOST_AUTO_TEST_CASE(openpbrs_table_is_materialxs_definition) {
    const mx::NodeDefPtr def = libraries()->getNodeDef(std::string(v3d::material::kOpenPbrSurface));
    BOOST_TEST_REQUIRE(def != nullptr);
    BOOST_TEST(def->getVersionString() == v3d::material::kOpenPbrVersion);
    const std::vector<mx::InputPtr> inputs = def->getActiveInputs();
    const std::span<const v3d::material::Parameter> table = v3d::material::openPbr();
    BOOST_TEST_REQUIRE(inputs.size() == table.size());
    for (std::size_t i = 0; i < inputs.size(); ++i) {
        const mx::InputPtr& input = inputs[i];
        const v3d::material::Parameter& parameter = table[i];
        BOOST_TEST_CONTEXT(input->getName()) {
            BOOST_TEST(parameter.name == input->getName());
            BOOST_TEST(v3d::material::nameOf(parameter.type) == input->getType());
            if (input->hasValueString()) {
                const mx::ValuePtr value = input->getValue();
                if (parameter.type == Type::Float) {
                    BOOST_TEST(std::get<float>(parameter.value) == value->asA<float>());
                } else if (parameter.type == Type::Color3) {
                    const mx::Color3& colour = value->asA<mx::Color3>();
                    BOOST_TEST((std::get<glm::vec3>(parameter.value) == glm::vec3(colour[0], colour[1], colour[2])));
                } else if (parameter.type == Type::Boolean) {
                    BOOST_TEST(std::get<bool>(parameter.value) == value->asA<bool>());
                }
            }
            BOOST_TEST(parameter.geometry == input->getDefaultGeomPropString());
            BOOST_TEST((parameter.minimum == boundOf(input, "uimin")));
            BOOST_TEST((parameter.maximum == boundOf(input, "uimax")));
            BOOST_TEST((parameter.softMinimum == boundOf(input, "uisoftmin")));
            BOOST_TEST((parameter.softMaximum == boundOf(input, "uisoftmax")));
            BOOST_TEST(parameter.uniform == input->getIsUniform());
            BOOST_TEST(parameter.label == input->getAttribute("uiname"));
            BOOST_TEST(parameter.lobe == input->getAttribute("uifolder"));
        }
    }
}

// the libraries hold each translation onto OpenPBR that translatorOf() names, and nothing else is
// translated
BOOST_AUTO_TEST_CASE(the_libraries_hold_each_translation) {
    for (const char* surface : { "ND_standard_surface_surfaceshader", "ND_UsdPreviewSurface_surfaceshader", "ND_gltf_pbr_surfaceshader" }) {
        const std::string translator = v3d::material::materialx::translatorOf(surface);
        BOOST_TEST_CONTEXT(surface) {
            BOOST_TEST(!translator.empty());
            BOOST_TEST(libraries()->getNodeDef(translator) != nullptr);
            BOOST_TEST(libraries()->getNodeDef(surface) != nullptr);
        }
    }
    BOOST_TEST(v3d::material::materialx::translatorOf(std::string(v3d::material::kOpenPbrSurface)).empty());
}

// a material of MaterialX's own definitions, with a pattern, is sound
BOOST_AUTO_TEST_CASE(a_sound_material_has_nothing_reported) {
    Material made = Material::make("sound");
    Shader& surface = required(made.surface);
    surface.inputs["base_color"] = Output { .node = "noise", .output = {} };
    surface.inputs["specular_roughness"] = Texture { .file = "rough.png" };
    const Constant amplitude { .type = Type::Vector3, .value = glm::vec3(0.5F), .colourSpace = {} };
    made.nodes["noise"] = Node { .definition = "ND_noise3d_color3", .inputs = { { "amplitude", amplitude } } };
    made.displacement = v3d::material::Shader { .definition = "ND_displacement_float", .version = {}, .inputs = { { "scale", number(0.25F) } } };
    BOOST_TEST(v3d::material::materialx::check(made, libraries()).empty());
}

// what MaterialX's definitions find wrong is each reported
BOOST_AUTO_TEST_CASE(what_the_definitions_refuse_is_reported) {
    Material made = Material::make("odd");
    Shader& surface = required(made.surface);
    surface.inputs["base_color"] = Output { .node = "noise", .output = "nothing" };
    surface.inputs["specular_roughness"] = Output { .node = "colour", .output = {} };
    made.nodes["noise"] = Node { .definition = "ND_noise3d_color3", .inputs = { { "amplitude", number(0.5F) }, { "loudness", number(1.0F) } } };
    made.nodes["colour"] = Node { .definition = "ND_constant_color3", .inputs = {} };
    made.nodes["none"] = Node { .definition = "ND_no_such_node", .inputs = {} };
    made.nodes["name"] = Node { .definition = "ND_geompropvalue_float", .inputs = { { "geomprop", Texture { .file = "name.png" } } } };
    made.displacement = v3d::material::Shader { .definition = "ND_noise3d_float", .version = {}, .inputs = {} };
    const std::vector<std::string> found = v3d::material::materialx::check(made, libraries());
    BOOST_TEST(reports(found, "surface input base_color reads an output node noise's definition does not have"));
    BOOST_TEST(reports(found, "surface input specular_roughness is a float, and reads a color3 from node colour"));
    BOOST_TEST(reports(found, "node noise's input amplitude is a float, and ND_noise3d_color3's is a vector3"));
    BOOST_TEST(reports(found, "node noise's input loudness is not an input of ND_noise3d_color3"));
    BOOST_TEST(reports(found, "node none's definition ND_no_such_node is not in MaterialX's libraries"));
    BOOST_TEST(reports(found, "node name's input geomprop is a string, which no texture or attribute gives"));
    BOOST_TEST(reports(found, "displacement's definition ND_noise3d_float gives a float, not a displacementshader"));
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
