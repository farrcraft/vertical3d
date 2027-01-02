/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/material/Attribute.h>
#include <api/material/Constant.h>
#include <api/material/Input.h>
#include <api/material/Material.h>
#include <api/material/materialx/Document.h>
#include <api/material/materialx/Libraries.h>
#include <api/material/materialx/tests/Libraries.h>
#include <api/material/Node.h>
#include <api/material/OpenPbr.h>
#include <api/material/Output.h>
#include <api/material/Shader.h>
#include <api/material/Texture.h>
#include <api/material/Type.h>
#include <api/material/tests/Required.h>
#include <api/type/Failure.h>
#include <MaterialXCore/Document.h>
#include <MaterialXCore/Node.h>

#include <algorithm>
#include <cstddef>
#include <expected>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include <boost/filesystem/path.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace {

namespace mx = MaterialX;

using v3d::material::Attribute;
using v3d::material::Constant;
using v3d::material::Input;
using v3d::material::Material;
using v3d::material::Node;
using v3d::material::Output;
using v3d::material::Shader;
using v3d::material::Texture;
using v3d::material::Type;
using v3d::material::test::required;
using v3d::material::materialx::Read;
using v3d::material::materialx::test::libraries;

bool notes(const Read& read, std::string_view text) {
    return std::ranges::any_of(read.notes, [text](const std::string& each) {
        return each.find(text) != std::string::npos;
    });
}

Constant number(float value) {
    return Constant { .type = Type::Float, .value = value, .colourSpace = {} };
}

/** Materials written as text and read back, which a valid MaterialX document holds. **/
Read roundTrip(const std::vector<Material>& materials) {
    const std::expected<mx::DocumentPtr, v3d::type::Failure> document = v3d::material::materialx::write(materials, libraries());
    BOOST_TEST_REQUIRE(document.has_value(), (document ? std::string() : document.error().reason));
    std::string message;
    BOOST_TEST((*document)->validate(&message), message);
    const std::expected<std::string, v3d::type::Failure> text = v3d::material::materialx::writeText(materials, libraries());
    BOOST_TEST_REQUIRE(text.has_value());
    const std::expected<Read, v3d::type::Failure> read = v3d::material::materialx::readText(*text, libraries());
    BOOST_TEST_REQUIRE(read.has_value());
    return *read;
}

/** A material as it reads back, which is the same but for its id. **/
void sameButId(Material read, const Material& written) {
    read.id = written.id;
    BOOST_TEST((read == written));
}

/** The material of a read named so, which the read must hold. **/
const Material& named(const Read& read, const std::string& name) {
    const auto found = std::ranges::find(read.materials, name, &Material::name);
    BOOST_TEST_REQUIRE((found != read.materials.end()), name);
    return *found;
}

BOOST_AUTO_TEST_SUITE(materialx_document_test)

// where a graph shows a node and a shader is kept, and an attribute that is no number is none
BOOST_AUTO_TEST_CASE(positions_read_back) {
    Material made = Material::make("placed");
    required(made.surface).position = glm::vec2(4.0F, 0.25F);
    required(made.surface).inputs["base_weight"] = Output { .node = "height", .output = {} };
    made.nodes["height"] = Node { .definition = "ND_noise3d_float", .inputs = { { "position", Output { .node = "where", .output = {} } } },
        .position = glm::vec2(-1.5F, 1.0F / 3.0F) };
    made.nodes["where"] = Node { .definition = "ND_position_vector3" };
    const Read read = roundTrip({ made });
    BOOST_TEST_REQUIRE(read.materials.size() == 1U);
    sameButId(read.materials.front(), made);

    std::expected<std::string, v3d::type::Failure> text = v3d::material::materialx::writeText({ made }, libraries());
    BOOST_TEST_REQUIRE(text.has_value());
    const std::size_t at = text->find("xpos=\"-1.5\"");
    BOOST_TEST_REQUIRE(at != std::string::npos);
    text->replace(at, std::string("xpos=\"-1.5\"").size(), "xpos=\"left\"");
    const std::expected<Read, v3d::type::Failure> odd = v3d::material::materialx::readText(*text, libraries());
    BOOST_TEST_REQUIRE(odd.has_value());
    BOOST_TEST(!odd->materials.front().nodes.at("height").position.has_value());
}

// a material of every kind of input, with patterns, writes as a valid document and reads back as
// itself, with a new id
BOOST_AUTO_TEST_CASE(every_input_kind_reads_back) {
    Material made = Material::make("every");
    Shader& surface = required(made.surface);
    Texture base;
    base.file = "textures/base.<UDIM>.png";
    base.colourSpace = "srgb_rec709_scene";
    base.uvs = "map1";
    base.wrapU = Texture::Wrap::Clamp;
    base.wrapV = Texture::Wrap::Mirror;
    base.filter = Texture::Filter::Closest;
    base.offset = glm::vec2(0.25F, -0.5F);
    base.rotation = 0.5F;
    base.uvScale = glm::vec2(2.0F, 3.0F);
    base.scale = glm::vec4(0.5F, 0.75F, 1.0F, 1.0F);
    base.bias = glm::vec4(0.125F, 0.0F, 0.0F, 0.0F);
    surface.inputs["base_color"] = base;
    Texture packed;
    packed.file = "textures/orm.png";
    packed.channel = Texture::Channel::Green;
    surface.inputs["specular_roughness"] = packed;
    Texture alpha;
    alpha.file = "textures/cut.png";
    alpha.channel = Texture::Channel::Alpha;
    alpha.scale = glm::vec4(2.0F, 1.0F, 1.0F, 1.0F);
    surface.inputs["geometry_opacity"] = alpha;
    Texture normal;
    normal.file = "textures/normal.png";
    normal.normalScale = 0.5F;
    normal.green = Texture::Green::Down;
    surface.inputs["geometry_normal"] = normal;
    surface.inputs["base_weight"] = number(0.75F);
    surface.inputs["coat_color"] = Constant { .type = Type::Color3, .value = glm::vec3(0.5F, 0.25F, 1.0F), .colourSpace = "lin_ap1_scene" };
    surface.inputs["geometry_thin_walled"] = Constant { .type = Type::Boolean, .value = true, .colourSpace = {} };
    surface.inputs["specular_color"] = Attribute { .name = "tint" };
    surface.inputs["emission_color"] = Output { .node = "noise", .output = {} };
    made.nodes["noise"] = Node { .definition = "ND_noise3d_color3",
        .inputs = { { "amplitude", Constant { .type = Type::Vector3, .value = glm::vec3(0.5F), .colourSpace = {} } },
            { "position", Output { .node = "where", .output = {} } } } };
    made.nodes["where"] = Node { .definition = "ND_position_vector3", .inputs = {} };
    made.displacement = Shader { .definition = "ND_displacement_float", .version = {}, .inputs = { { "displacement", Output { .node = "noise_height", .output = {} } } } };
    made.nodes["noise_height"] = Node { .definition = "ND_noise3d_float", .inputs = { { "position", Output { .node = "where", .output = {} } } } };
    const Read read = roundTrip({ made });
    BOOST_TEST(read.notes.empty());
    BOOST_TEST_REQUIRE(read.materials.size() == 1U);
    // MaterialX turns UVs by degrees, so the turn reads back to within a float's rounding
    Material back = read.materials.front();
    Texture& turned = std::get<Texture>(required(back.surface).inputs.at("base_color"));
    BOOST_TEST(turned.rotation == base.rotation, boost::test_tools::tolerance(1e-6F));
    turned.rotation = base.rotation;
    sameButId(back, made);
    BOOST_TEST((back.id != made.id));
}

// a texture that sets nothing reads through the image alone, and one on a pattern node's input
// reads back as a texture there
BOOST_AUTO_TEST_CASE(a_plain_texture_and_a_pattern_texture_read_back) {
    Material made = Material::make("plain");
    Shader& surface = required(made.surface);
    surface.inputs["base_color"] = Texture { .file = "base.png" };
    surface.inputs["specular_roughness"] = Output { .node = "mixed", .output = {} };
    made.nodes["mixed"] = Node { .definition = "ND_mix_float",
        .inputs = { { "fg", Texture { .file = "a.png" } }, { "bg", Attribute { .name = "wear" } }, { "mix", number(0.5F) } } };
    const Read read = roundTrip({ made });
    BOOST_TEST_REQUIRE(read.materials.size() == 1U);
    sameButId(read.materials.front(), made);
}

// a material with a surface and a volume reads back as one, and a material of a volume alone has
// no surface
BOOST_AUTO_TEST_CASE(a_volume_reads_back_with_its_surface_or_alone) {
    Material both = Material::make("smoke");
    both.volume = Shader { .definition = "ND_volume", .version = {}, .inputs = {} };
    Material alone;
    alone.name = "fire";
    alone.volume = Shader { .definition = "ND_volume", .version = {}, .inputs = {} };
    const Read read = roundTrip({ both, alone });
    BOOST_TEST_REQUIRE(read.materials.size() == 2U);
    sameButId(named(read, "smoke"), both);
    sameButId(named(read, "fire"), alone);
}

// a name MaterialX cannot hold is written with an underscore for each character it cannot hold
BOOST_AUTO_TEST_CASE(a_name_materialx_cannot_hold_is_made_one) {
    const Read read = roundTrip({ Material::make("red paint") });
    BOOST_TEST_REQUIRE(read.materials.size() == 1U);
    BOOST_TEST(read.materials.front().name == "red_paint");
}

// a definition the libraries do not hold cannot be written, and the failure names it
BOOST_AUTO_TEST_CASE(an_unknown_definition_is_not_written) {
    Material made = Material::make("odd");
    made.nodes["none"] = Node { .definition = "ND_no_such_node", .inputs = {} };
    const std::expected<mx::DocumentPtr, v3d::type::Failure> written = v3d::material::materialx::write({ made }, libraries());
    BOOST_TEST_REQUIRE(!written.has_value());
    BOOST_TEST(written.error().reason.find("ND_no_such_node") != std::string::npos);
}

// a document's patterns in node graphs read as pattern nodes named as the graph names them, and an
// input the graph's interface gives takes the graph's input
BOOST_AUTO_TEST_CASE(a_node_graph_reads_as_pattern_nodes) {
    const std::string text = R"(<?xml version="1.0"?>
<materialx version="1.39">
  <nodegraph name="bumps">
    <input name="fineness" type="float" value="6" />
    <position name="where" type="vector3" />
    <multiply name="finer" type="vector3">
      <input name="in1" type="vector3" nodename="where" />
      <input name="in2" type="float" interfacename="fineness" />
    </multiply>
    <noise3d name="wobble" type="vector3">
      <input name="position" type="vector3" nodename="finer" />
    </noise3d>
    <normalmap name="map" type="vector3">
      <input name="in" type="vector3" nodename="wobble" />
    </normalmap>
    <output name="normal" type="vector3" nodename="map" />
  </nodegraph>
  <open_pbr_surface name="bumpy" type="surfaceshader">
    <input name="base_color" type="color3" value="0.8, 0.3, 0.2" />
    <input name="geometry_normal" type="vector3" nodegraph="bumps" output="normal" />
  </open_pbr_surface>
  <surfacematerial name="bumped" type="material">
    <input name="surfaceshader" type="surfaceshader" nodename="bumpy" />
  </surfacematerial>
</materialx>
)";
    const std::expected<Read, v3d::type::Failure> read = v3d::material::materialx::readText(text, libraries());
    BOOST_TEST_REQUIRE(read.has_value());
    BOOST_TEST_REQUIRE(read->materials.size() == 1U);
    const Material& bumped = read->materials.front();
    BOOST_TEST(bumped.name == "bumped");
    const Shader& surface = required(bumped.surface);
    BOOST_TEST(surface.definition == v3d::material::kOpenPbrSurface);
    BOOST_TEST((surface.inputs.at("geometry_normal") == Input(Output { .node = "map", .output = {} })));
    BOOST_TEST(bumped.nodes.size() == 4U);
    BOOST_TEST(bumped.nodes.at("map").definition == "ND_normalmap_float");
    BOOST_TEST((bumped.nodes.at("finer").inputs.at("in2") == Input(Constant { .type = Type::Float, .value = 6.0F, .colourSpace = {} })));
    BOOST_TEST(v3d::material::check(bumped).empty());
}

// UsdPreviewSurface reads as OpenPBR Surface fed by its translation, which becomes a pattern node
// holding what the file set, and the read says so
BOOST_AUTO_TEST_CASE(usd_preview_surface_reads_as_openpbr) {
    const std::string text = R"(<?xml version="1.0"?>
<materialx version="1.39">
  <UsdPreviewSurface name="preview" type="surfaceshader">
    <input name="diffuseColor" type="color3" value="0.2, 0.4, 0.6" />
    <input name="roughness" type="float" value="0.25" />
  </UsdPreviewSurface>
  <surfacematerial name="previewed" type="material">
    <input name="surfaceshader" type="surfaceshader" nodename="preview" />
  </surfacematerial>
</materialx>
)";
    const std::expected<Read, v3d::type::Failure> read = v3d::material::materialx::readText(text, libraries());
    BOOST_TEST_REQUIRE(read.has_value());
    BOOST_TEST(read->notes.empty());
    BOOST_TEST_REQUIRE(read->translated.size() == 1U);
    BOOST_TEST(read->translated.front() == "material previewed's surface of ND_UsdPreviewSurface_surfaceshader is translated onto OpenPBR Surface");
    BOOST_TEST_REQUIRE(read->materials.size() == 1U);
    const Material& previewed = read->materials.front();
    const Shader& surface = required(previewed.surface);
    BOOST_TEST(surface.definition == v3d::material::kOpenPbrSurface);
    // each input the translation comes to a value for reads as one, and the rest are at OpenPBR's
    // defaults
    BOOST_TEST(surface.inputs.size() == 2U);
    BOOST_TEST((surface.inputs.at("base_color") == Input(Constant { .type = Type::Color3, .value = glm::vec3(0.2F, 0.4F, 0.6F), .colourSpace = {} })));
    BOOST_TEST((surface.inputs.at("specular_roughness") == Input(number(0.25F))));
    BOOST_TEST(previewed.nodes.empty());
    BOOST_TEST(v3d::material::materialx::check(previewed, libraries()).empty());
}

// Standard Surface's thin_walled passes to OpenPBR as it is, beside its translation
BOOST_AUTO_TEST_CASE(standard_surface_passes_thin_walled) {
    const std::string text = R"(<?xml version="1.0"?>
<materialx version="1.39">
  <standard_surface name="paper" type="surfaceshader">
    <input name="thin_walled" type="boolean" value="true" />
  </standard_surface>
  <surfacematerial name="sheet" type="material">
    <input name="surfaceshader" type="surfaceshader" nodename="paper" />
  </surfacematerial>
</materialx>
)";
    const std::expected<Read, v3d::type::Failure> read = v3d::material::materialx::readText(text, libraries());
    BOOST_TEST_REQUIRE(read.has_value());
    BOOST_TEST_REQUIRE(read->materials.size() == 1U);
    const Material& sheet = read->materials.front();
    const Shader& surface = required(sheet.surface);
    BOOST_TEST(surface.definition == v3d::material::kOpenPbrSurface);
    BOOST_TEST((surface.inputs.at("geometry_thin_walled") == Input(Constant { .type = Type::Boolean, .value = true, .colourSpace = {} })));
    BOOST_TEST(sheet.nodes.empty());
}

// an input no translation takes is noted when it is off its default in the last digit a float
// holds, and is not noted at its default
BOOST_AUTO_TEST_CASE(an_input_just_off_its_default_is_noted) {
    const auto read = [](const std::string& occlusion) {
        return v3d::material::materialx::readText(R"(<?xml version="1.0"?>
<materialx version="1.39">
  <gltf_pbr name="shaded" type="surfaceshader">
    <input name="occlusion" type="float" value=")" + occlusion + R"(" />
  </gltf_pbr>
  <surfacematerial name="sheet" type="material">
    <input name="surfaceshader" type="surfaceshader" nodename="shaded" />
  </surfacematerial>
</materialx>
)",
            libraries());
    };
    const std::expected<Read, v3d::type::Failure> off = read("0.9999999");
    BOOST_TEST_REQUIRE(off.has_value());
    BOOST_TEST(notes(*off, "occlusion has no counterpart"));
    const std::expected<Read, v3d::type::Failure> rest = read("1.0");
    BOOST_TEST_REQUIRE(rest.has_value());
    BOOST_TEST(!notes(*rest, "occlusion has no counterpart"));
}

// a texture keeps through its translation what scales it, a normal map keeps its strength and the
// way its green points, and an input no translation takes is noted
BOOST_AUTO_TEST_CASE(textures_read_through_a_translation) {
    Texture base;
    base.file = "bark.png";
    base.colourSpace = "srgb_rec709_scene";
    base.scale = glm::vec4(0.5F, 0.25F, 1.0F, 1.0F);
    Texture metal;
    metal.file = "packed.png";
    metal.channel = Texture::Channel::Blue;
    metal.scale.x = 0.5F;
    metal.bias.x = 0.25F;
    Texture bumps;
    bumps.file = "bumps.png";
    bumps.normalScale = 0.75F;
    bumps.green = Texture::Green::Down;
    Material bark = Material::make("bark");
    bark.surface = Shader { .definition = "ND_UsdPreviewSurface_surfaceshader",
        .version = {},
        .inputs = { { "diffuseColor", base }, { "metallic", metal }, { "normal", bumps }, { "occlusion", number(0.5F) }, { "sheen", number(1.0F) } } };
    const Read read = v3d::material::materialx::onOpenPbr({ bark }, libraries());

    BOOST_TEST_REQUIRE(read.materials.size() == 1U);
    const Material& made = read.materials.front();
    BOOST_TEST((made.id == bark.id));
    const Shader& surface = required(made.surface);
    BOOST_TEST((surface.inputs.at("base_color") == Input(base)));
    BOOST_TEST((surface.inputs.at("base_metalness") == Input(metal)));
    BOOST_TEST((surface.inputs.at("geometry_normal") == Input(bumps)));
    BOOST_TEST(made.nodes.empty());
    BOOST_TEST(read.notes.size() == 2U);
    BOOST_TEST(notes(read, "material bark's input sheen is not one ND_UsdPreviewSurface_surfaceshader has, and is left out"));
    BOOST_TEST(notes(read, "material bark's occlusion has no counterpart in OpenPBR Surface, and is left out"));
}

// an input the translation works out from a texture as no texture can say is fed by the
// translation, which keeps only the inputs that input needs
BOOST_AUTO_TEST_CASE(what_no_texture_says_stays_a_pattern) {
    Texture leaf;
    leaf.file = "leaf.png";
    leaf.channel = Texture::Channel::Alpha;
    Material masked = Material::make("masked");
    masked.surface = Shader { .definition = "ND_UsdPreviewSurface_surfaceshader",
        .version = {},
        .inputs = { { "roughness", number(0.25F) }, { "opacity", leaf }, { "opacityThreshold", number(0.5F) } } };
    const Read read = v3d::material::materialx::onOpenPbr({ masked }, libraries());

    BOOST_TEST_REQUIRE(read.materials.size() == 1U);
    const Material& made = read.materials.front();
    const Shader& surface = required(made.surface);
    BOOST_TEST((surface.inputs.at("specular_roughness") == Input(number(0.25F))));
    BOOST_TEST_REQUIRE(made.nodes.size() == 1U);
    const auto& [name, node] = *made.nodes.begin();
    BOOST_TEST((surface.inputs.at("geometry_opacity") == Input(Output { .node = name, .output = "geometry_opacity_out" })));
    BOOST_TEST(node.definition == "ND_UsdPreviewSurface_to_open_pbr_surface");
    BOOST_TEST((node.inputs.at("opacity") == Input(leaf)));
    BOOST_TEST(!node.inputs.contains("roughness"));
    BOOST_TEST(v3d::material::materialx::check(made, libraries()).empty());
}

// without the libraries a material keeps its name and has no surface
BOOST_AUTO_TEST_CASE(a_translation_needs_the_libraries) {
    const Material plain = Material::make("plain");
    const Read read = v3d::material::materialx::onOpenPbr({ plain }, boost::filesystem::path("no such directory"));

    BOOST_TEST_REQUIRE(read.materials.size() == 1U);
    BOOST_TEST(read.materials.front().name == "plain");
    BOOST_TEST(!read.materials.front().surface.has_value());
    BOOST_TEST(notes(read, "the materials have no surface"));
}

// a surface of no translation is kept with a note, a node of no definition is noted and left out,
// and text that is not MaterialX is a failure
BOOST_AUTO_TEST_CASE(what_cannot_be_read_is_noted) {
    const std::string text = R"(<?xml version="1.0"?>
<materialx version="1.39">
  <no_such_node name="mystery" type="color3" />
  <disney_principled name="disney" type="surfaceshader">
    <input name="baseColor" type="color3" nodename="mystery" />
  </disney_principled>
  <surfacematerial name="old" type="material">
    <input name="surfaceshader" type="surfaceshader" nodename="disney" />
  </surfacematerial>
</materialx>
)";
    const std::expected<Read, v3d::type::Failure> read = v3d::material::materialx::readText(text, libraries());
    BOOST_TEST_REQUIRE(read.has_value());
    BOOST_TEST(notes(*read, "surface is ND_disney_principled, not OpenPBR Surface"));
    BOOST_TEST(notes(*read, "node mystery has no definition in the libraries"));
    BOOST_TEST_REQUIRE(read->materials.size() == 1U);
    BOOST_TEST(required(read->materials.front().surface).definition == "ND_disney_principled");
    BOOST_TEST(read->materials.front().nodes.empty());
    BOOST_TEST(!v3d::material::materialx::readText("not a document", libraries()).has_value());
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
