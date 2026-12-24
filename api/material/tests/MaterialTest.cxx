/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/material/Attribute.h>
#include <api/material/Constant.h>
#include <api/material/Id.h>
#include <api/material/Material.h>
#include <api/material/Node.h>
#include <api/material/OpenPbr.h>
#include <api/material/Output.h>
#include <api/material/Shader.h>
#include <api/material/Texture.h>
#include <api/material/Type.h>
#include <api/material/tests/Required.h>

#include <algorithm>
#include <limits>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include <boost/test/unit_test.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace {

using v3d::material::Attribute;
using v3d::material::Constant;
using v3d::material::Id;
using v3d::material::Material;
using v3d::material::Node;
using v3d::material::Output;
using v3d::material::Shader;
using v3d::material::Texture;
using v3d::material::Type;
using v3d::material::test::required;

/** Whether one of a check's reports holds a piece of text. **/
bool reports(const std::vector<std::string>& found, std::string_view text) {
    return std::ranges::any_of(found, [text](const std::string& each) {
        return each.find(text) != std::string::npos;
    });
}

Constant number(float value) {
    return Constant { .type = Type::Float, .value = value, .colourSpace = {} };
}

Constant colour(const glm::vec3& value) {
    return Constant { .type = Type::Color3, .value = value, .colourSpace = "srgb_rec709_scene" };
}

BOOST_AUTO_TEST_SUITE(material_test)

// a new id is a version 4 UUID of RFC 9562's variant, its text reads back as itself, and two are
// not the same
BOOST_AUTO_TEST_CASE(an_id_is_a_random_uuid_that_reads_back) {
    const Id id = Id::make();
    BOOST_TEST(!id.nil());
    BOOST_TEST((id.bytes[6] >> 4U) == 4U);
    BOOST_TEST((id.bytes[8] >> 6U) == 2U);
    const std::string text = id.text();
    BOOST_TEST(text.size() == 36U);
    BOOST_TEST(text[8] == '-');
    BOOST_TEST(text[14] == '4');
    const std::optional<Id> read = Id::parse(text);
    BOOST_TEST_REQUIRE(read.has_value());
    BOOST_TEST((*read == id));
    BOOST_TEST((Id::make() != id));
}

// a UUID's text of either case reads, and text that is not one does not
BOOST_AUTO_TEST_CASE(an_id_reads_only_a_uuids_text) {
    const Id upper = required(Id::parse("0F8FAD5B-D9CB-469F-A165-70867728950E"));
    BOOST_TEST(upper.text() == "0f8fad5b-d9cb-469f-a165-70867728950e");
    BOOST_TEST(!Id::parse("0f8fad5b-d9cb-469f-a165-70867728950").has_value());
    BOOST_TEST(!Id::parse("0f8fad5bxd9cb-469f-a165-70867728950e").has_value());
    BOOST_TEST(!Id::parse("0f8fad5b-d9cb-469f-a165-70867728950g").has_value());
    BOOST_TEST(Id().nil());
    BOOST_TEST(required(Id::parse("00000000-0000-0000-0000-000000000000")).nil());
}

// a new material has a name, an id, OpenPBR Surface of the table's version with no input set, and
// no other terminal or node
BOOST_AUTO_TEST_CASE(a_new_material_is_openpbr_with_nothing_set) {
    const Material made = Material::make("paint");
    BOOST_TEST(made.name == "paint");
    BOOST_TEST(!made.id.nil());
    const Shader& surface = required(made.surface);
    BOOST_TEST(surface.definition == "ND_open_pbr_surface_surfaceshader");
    BOOST_TEST(surface.version == v3d::material::kOpenPbrVersion);
    BOOST_TEST(surface.inputs.empty());
    BOOST_TEST(!made.displacement.has_value());
    BOOST_TEST(!made.volume.has_value());
    BOOST_TEST(made.nodes.empty());
    BOOST_TEST(v3d::material::check(made).empty());
}

// OpenPBR's table names each input once, each default is of its input's type, and a lookup finds
// an input by its name and nothing by another
BOOST_AUTO_TEST_CASE(openpbrs_table_holds_each_input_once) {
    std::set<std::string_view> names;
    for (const v3d::material::Parameter& parameter : v3d::material::openPbr()) {
        BOOST_TEST(names.insert(parameter.name).second, parameter.name);
        BOOST_TEST(v3d::material::holds(parameter.value, parameter.type), parameter.name);
        BOOST_TEST(!parameter.lobe.empty(), parameter.name);
    }
    BOOST_TEST(names.size() == 41U);
    const v3d::material::Parameter* ior = v3d::material::openPbrInput("specular_ior");
    BOOST_TEST_REQUIRE(ior != nullptr);
    BOOST_TEST(std::get<float>(ior->value) == 1.5F);
    BOOST_TEST(!ior->maximum.has_value());
    BOOST_TEST(v3d::material::openPbrInput("diffuse_color") == nullptr);
}

// a material of every kind of input, with a pattern, is sound, and a copy is equal to it
BOOST_AUTO_TEST_CASE(a_material_of_every_input_kind_is_sound) {
    Material made = Material::make("every");
    Shader& surface = required(made.surface);
    Texture image;
    image.file = "textures/base.<UDIM>.png";
    image.colourSpace = "srgb_rec709_scene";
    image.uvs = "map1";
    image.wrapU = Texture::Wrap::Clamp;
    image.rotation = 0.25F;
    surface.inputs["base_color"] = image;
    surface.inputs["base_weight"] = number(0.75F);
    surface.inputs["specular_color"] = Attribute { .name = "tint" };
    surface.inputs["coat_color"] = colour(glm::vec3(0.5F, 0.25F, 1.0F));
    surface.inputs["specular_roughness"] = Output { .node = "noise", .output = {} };
    surface.inputs["geometry_thin_walled"] = Constant { .type = Type::Boolean, .value = true, .colourSpace = {} };
    made.nodes["noise"] = Node { .definition = "ND_noise3d_float", .inputs = { { "amplitude", number(0.5F) }, { "position", Output { .node = "where", .output = {} } } } };
    made.nodes["where"] = Node { .definition = "ND_position_vector3", .inputs = {} };
    BOOST_TEST(v3d::material::check(made).empty());
    const Material copy = made;
    BOOST_TEST((copy == made));
}

// a value outside OpenPBR's range is reported, on either side and on any component of a colour,
// and a value past only a soft bound is not
BOOST_AUTO_TEST_CASE(a_value_out_of_range_is_reported) {
    Material made = Material::make("bad");
    Shader& surface = required(made.surface);
    surface.inputs["base_weight"] = number(1.5F);
    surface.inputs["transmission_scatter_anisotropy"] = number(-2.0F);
    surface.inputs["base_color"] = colour(glm::vec3(0.5F, 1.25F, 0.5F));
    surface.inputs["specular_ior"] = number(4.0F);
    surface.inputs["emission_luminance"] = number(5000.0F);
    const std::vector<std::string> found = v3d::material::check(made);
    BOOST_TEST(found.size() == 3U);
    BOOST_TEST(reports(found, "input base_weight is 1.5, above its greatest, 1"));
    BOOST_TEST(reports(found, "input transmission_scatter_anisotropy is -2, below its least, -1"));
    BOOST_TEST(reports(found, "input base_color is 0.5, 1.25, 0.5, above its greatest, 1"));
}

// a constant, a texture and a position with a number that is not finite are each reported, on any
// surface
BOOST_AUTO_TEST_CASE(a_number_that_is_not_finite_is_reported) {
    Material material = Material::make("Broken");
    Shader& surface = required(material.surface);
    surface.definition = "ND_standard_surface_surfaceshader";
    surface.inputs["base"] = number(std::numeric_limits<float>::quiet_NaN());
    surface.inputs["base_color"] = colour({ 0.5F, std::numeric_limits<float>::infinity(), 0.5F });
    Texture texture;
    texture.bias.w = std::numeric_limits<float>::quiet_NaN();
    surface.inputs["specular"] = texture;
    surface.inputs["metalness"] = number(1.0F);
    surface.position = glm::vec2(std::numeric_limits<float>::quiet_NaN(), 0.0F);
    material.nodes["lost"] = Node { .definition = "ND_position_vector3", .position = glm::vec2(0.0F, std::numeric_limits<float>::infinity()) };
    const std::vector<std::string> found = v3d::material::check(material);
    BOOST_TEST(found.size() == 5U);
    BOOST_TEST(reports(found, "surface position holds a number that is not finite"));
    BOOST_TEST(reports(found, "node lost's position holds a number that is not finite"));
    BOOST_TEST(reports(found, "input base holds a number that is not finite"));
    BOOST_TEST(reports(found, "input base_color holds a number that is not finite"));
    BOOST_TEST(reports(found, "input specular is a texture with a number that is not finite"));
}

// each is reported: an input OpenPBR lacks, a constant of the wrong type or of a wrong value, a
// texture on a uniform input, and an output of a missing node
BOOST_AUTO_TEST_CASE(an_input_openpbr_cannot_take_is_reported) {
    Material made = Material::make("odd");
    Shader& surface = required(made.surface);
    surface.inputs["diffuse_color"] = colour(glm::vec3(0.5F));
    surface.inputs["coat_weight"] = colour(glm::vec3(0.5F));
    surface.inputs["coat_roughness"] = Constant { .type = Type::Float, .value = glm::vec3(0.5F), .colourSpace = {} };
    surface.inputs["geometry_thin_walled"] = Texture {};
    surface.inputs["fuzz_weight"] = Output { .node = "gone", .output = {} };
    const std::vector<std::string> found = v3d::material::check(made);
    BOOST_TEST(reports(found, "input diffuse_color is not an input of OpenPBR Surface"));
    BOOST_TEST(reports(found, "input coat_weight is a color3, and OpenPBR's is a float"));
    BOOST_TEST(reports(found, "input coat_roughness is a float whose value is not one"));
    BOOST_TEST(reports(found, "input geometry_thin_walled is one value over the surface"));
    BOOST_TEST(reports(found, "input fuzz_weight reads node gone, which the material does not have"));
}

// a node that reads its own output, through another node, is reported, and so is a node input
// that reads a missing node
BOOST_AUTO_TEST_CASE(a_cycle_of_nodes_is_reported) {
    Material made = Material::make("loop");
    made.nodes["a"] = Node { .definition = "ND_add_float", .inputs = { { "in1", Output { .node = "b", .output = {} } } } };
    made.nodes["b"] = Node { .definition = "ND_add_float", .inputs = { { "in1", Output { .node = "a", .output = {} } }, { "in2", Output { .node = "c", .output = {} } } } };
    const std::vector<std::string> found = v3d::material::check(made);
    BOOST_TEST(reports(found, "reads its own output"));
    BOOST_TEST(reports(found, "node b's input in2 reads node c"));
}

// a shader other than OpenPBR Surface is not held to OpenPBR's table
BOOST_AUTO_TEST_CASE(another_surface_is_not_held_to_openpbr) {
    Material made = Material::make("hair");
    made.surface = v3d::material::Shader { .definition = "ND_chiang_hair_bsdf", .version = {}, .inputs = { { "tint_R", colour(glm::vec3(2.0F)) } } };
    BOOST_TEST(v3d::material::check(made).empty());
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
