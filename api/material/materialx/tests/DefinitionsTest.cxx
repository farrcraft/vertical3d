/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/material/Constant.h>
#include <api/material/Material.h>
#include <api/material/materialx/Definition.h>
#include <api/material/materialx/Definitions.h>
#include <api/material/materialx/Port.h>
#include <api/material/materialx/tests/Libraries.h>
#include <api/material/Node.h>
#include <api/material/Type.h>

#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

#include <boost/test/unit_test.hpp>
#include <glm/vec3.hpp>

namespace {

using v3d::material::Material;
using v3d::material::Node;
using v3d::material::Type;
using v3d::material::Value;
using v3d::material::materialx::Definition;
using v3d::material::materialx::Definitions;
using v3d::material::materialx::Port;

/** The definitions of MaterialX's standard libraries, read once for the suite. **/
const Definitions& definitions() {
    static const Definitions read(v3d::material::materialx::test::libraries());
    return read;
}

/** A definition the libraries must hold. **/
const Definition& definition(std::string_view name) {
    const Definition* const found = definitions().find(name);
    BOOST_TEST_REQUIRE((found != nullptr), name);
    return *found;
}

/** An input a definition must have. **/
const Port& input(const Definition& of, std::string_view name) {
    const Port* const found = of.input(name);
    BOOST_TEST_REQUIRE((found != nullptr), name);
    return *found;
}

bool lists(const std::vector<const Definition*>& found, const std::string& name) {
    return std::ranges::find(found, name, &Definition::name) != found.end();
}

BOOST_AUTO_TEST_SUITE(materialx_definitions_test)

// a definition gives its category, its group, what tells it from its category's others, and its
// inputs and outputs in order
BOOST_AUTO_TEST_CASE(a_definition_is_plain_data) {
    const Definition& noise = definition("ND_noise3d_vector3");
    BOOST_TEST(noise.category == "noise3d");
    BOOST_TEST(noise.group == "procedural3d");
    BOOST_TEST(noise.signature() == "vector3");
    BOOST_TEST(noise.terminal.empty());
    BOOST_TEST((noise.completeInputs && noise.completeOutputs));
    BOOST_TEST_REQUIRE(noise.inputs.size() == 3U);
    BOOST_TEST(noise.inputs[0].name == "amplitude");
    BOOST_TEST((noise.inputs[0].type == Type::Vector3));
    BOOST_TEST((noise.inputs[0].value == Value(glm::vec3(1.0F))));
    BOOST_TEST(input(noise, "position").geometry == "Pobject");
    BOOST_TEST(!input(noise, "position").value.has_value());
    // an empty name is the only output
    BOOST_TEST_REQUIRE((noise.output("") != nullptr));
    BOOST_TEST((noise.output("") == noise.output("out")));
    BOOST_TEST((noise.output("in") == nullptr));
    BOOST_TEST(definition("ND_multiply_vector3FA").signature() == "vector3FA");
    // with several outputs an empty name is none of them
    BOOST_TEST((definition("ND_separate3_vector3").output("") == nullptr));
    BOOST_TEST((definitions().find("ND_no_such_node") == nullptr));
}

// an input's bounds, its choices and whether it is one value over the surface are read
BOOST_AUTO_TEST_CASE(an_input_says_what_it_takes) {
    const Definition& image = definition("ND_image_color3");
    const Port& wrap = input(image, "uaddressmode");
    BOOST_TEST(wrap.uniform);
    BOOST_TEST(wrap.choiceNames == (std::vector<std::string>{ "constant", "clamp", "periodic", "mirror" }), boost::test_tools::per_element());
    BOOST_TEST_REQUIRE(wrap.choices.size() == 4U);
    BOOST_TEST((wrap.choices[1] == Value(std::string("clamp"))));
    BOOST_TEST(!input(image, "texcoord").uniform);
    const Port& turn = input(definition("ND_place2d_vector2"), "rotate");
    BOOST_TEST((turn.type == Type::Float));
    // integers are chosen by the names beside them
    const Port& mode = input(definition("ND_gltf_pbr_surfaceshader"), "alpha_mode");
    BOOST_TEST(mode.choiceNames == (std::vector<std::string>{ "OPAQUE", "MASK", "BLEND" }), boost::test_tools::per_element());
    BOOST_TEST_REQUIRE(mode.choices.size() == 3U);
    BOOST_TEST((mode.choices[2] == Value(2)));
    const Port& weight = input(definition("ND_open_pbr_surface_surfaceshader"), "base_weight");
    BOOST_TEST((weight.minimum == 0.0F));
    BOOST_TEST((weight.maximum == 1.0F));
}

// patterns are the nodes whose every output a material holds, in order of their groups. A shader,
// a closure and a translation of a surface are not among them
BOOST_AUTO_TEST_CASE(patterns_are_the_nodes_a_material_holds) {
    const std::vector<const Definition*> patterns = definitions().patterns();
    for (const char* name : { "ND_noise3d_color3", "ND_image_float", "ND_normalmap_float", "ND_separate3_color3", "ND_position_vector3" }) {
        BOOST_TEST(lists(patterns, name), name);
    }
    for (const char* name : { "ND_open_pbr_surface_surfaceshader", "ND_displacement_float", "ND_oren_nayar_diffuse_bsdf", "ND_surfacematerial",
             "ND_gltf_pbr_to_open_pbr_surface" }) {
        BOOST_TEST(!lists(patterns, name), name);
    }
    BOOST_TEST(std::ranges::is_sorted(patterns, {}, [](const Definition* each) { return each->group; }));
}

// the shaders of a terminal are those whose output is one, but for those that take another shader
BOOST_AUTO_TEST_CASE(shaders_are_listed_by_their_terminal) {
    const std::vector<const Definition*> raising = definitions().shaders("displacement");
    BOOST_TEST_REQUIRE(raising.size() == 2U);
    BOOST_TEST(raising[0]->name == "ND_displacement_float");
    BOOST_TEST(raising[1]->name == "ND_displacement_vector3");
    BOOST_TEST(lists(definitions().shaders("surface"), "ND_open_pbr_surface_surfaceshader"));
    BOOST_TEST(!lists(definitions().shaders("surface"), "ND_mix_surfaceshader"));
    BOOST_TEST(definitions().shaders("").empty());
}

// the output a material's input reads is found through the node it names
BOOST_AUTO_TEST_CASE(an_output_is_found_through_its_node) {
    Material made = Material::make("reads");
    made.nodes["noise"] = Node { .definition = "ND_noise3d_float" };
    made.nodes["lost"] = Node { .definition = "ND_no_such_node" };
    const Port* const found = definitions().outputOf(made, { .node = "noise" });
    BOOST_TEST_REQUIRE((found != nullptr));
    BOOST_TEST((found->type == Type::Float));
    BOOST_TEST((definitions().outputOf(made, { .node = "noise", .output = "other" }) == nullptr));
    BOOST_TEST((definitions().outputOf(made, { .node = "lost" }) == nullptr));
    BOOST_TEST((definitions().outputOf(made, { .node = "gone" }) == nullptr));
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
