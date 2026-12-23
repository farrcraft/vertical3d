/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/interchange/Mesh.h>
#include <api/interchange/mesh/Attribute.h>
#include <api/interchange/Scene.h>
#include <api/material/Attribute.h>
#include <api/material/Constant.h>
#include <api/material/Input.h>
#include <api/material/Material.h>
#include <api/material/OpenPbr.h>
#include <api/material/Texture.h>
#include <api/material/tests/Required.h>
#include <api/material/Type.h>
#include <vertical3d/src/scene/look/Imported.h>

#include <limits>
#include <string>
#include <variant>
#include <vector>

#include <boost/test/unit_test.hpp>
#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

namespace {

using v3d::editor::scene::look::importMaterials;
using v3d::interchange::Mesh;
using v3d::interchange::Scene;
using v3d::material::Attribute;
using v3d::material::Constant;
using v3d::material::Input;
using v3d::material::Material;
using v3d::material::Texture;
using v3d::material::test::required;

/**
 * A mesh that wears the scene's first material, with UV sets of some names.
 **/
Mesh wearer(const std::vector<std::string>& uvs) {
    Mesh mesh;
    mesh.slots.push_back({ .name = "slot", .material = 0 });
    for (const std::string& name : uvs) {
        v3d::interchange::mesh::Attribute<glm::vec2> set;
        set.name = name;
        mesh.uvs.push_back(set);
    }
    return mesh;
}

/**
 * A scene of one material, whose base colour is fed by an input.
 **/
Scene painted(const Input& colour) {
    Scene scene;
    scene.materials.push_back(Material::make("Paint"));
    required(scene.materials.front().surface).inputs["base_color"] = colour;
    return scene;
}

Texture reading(const std::string& uvs) {
    Texture texture;
    texture.file = "C:/paint.png";
    texture.uvs = uvs;
    return texture;
}

/**
 * The UV layer the base colour's texture reads once the material is the editor's.
 **/
std::string uvsRead(const Scene& scene, std::vector<std::string>* notes) {
    const std::vector<Material> made = importMaterials(scene, notes);
    return std::get<Texture>(required(made.at(0).surface).inputs.at("base_color")).uvs;
}

BOOST_AUTO_TEST_SUITE(imported_look_test)

/**
 * A texture that names a mesh's first UV set, or one the mesh does not have, reads the first,
 * which an empty name is. One that names a later set keeps it, and so does one no mesh wears.
 **/
BOOST_AUTO_TEST_CASE(a_texture_reads_the_layers_an_import_names) {
    std::vector<std::string> notes;
    Scene scene = painted(reading("UVMap"));
    BOOST_CHECK_EQUAL(uvsRead(scene, &notes), "UVMap");
    scene.meshes.push_back(wearer({ "UVMap", "detail" }));
    BOOST_CHECK_EQUAL(uvsRead(scene, &notes), "");
    scene.meshes.front() = wearer({ "st", "detail" });
    BOOST_CHECK_EQUAL(uvsRead(scene, &notes), "");
    scene.meshes.front() = wearer({ "st", "UVMap" });
    BOOST_CHECK_EQUAL(uvsRead(scene, &notes), "UVMap");
    // a mesh with no UVs has no say
    scene.meshes.push_back(wearer({}));
    BOOST_CHECK_EQUAL(uvsRead(scene, &notes), "UVMap");
    BOOST_CHECK(notes.empty());
}

/**
 * Two meshes with one material may each hold the set it names in a different place. The name is
 * kept, and a note says so.
 **/
BOOST_AUTO_TEST_CASE(a_name_two_meshes_read_differently_is_kept_with_a_note) {
    Scene scene = painted(reading("UVMap"));
    scene.meshes.push_back(wearer({ "UVMap" }));
    scene.meshes.push_back(wearer({ "st", "UVMap" }));
    std::vector<std::string> notes;
    BOOST_CHECK_EQUAL(uvsRead(scene, &notes), "UVMap");
    BOOST_REQUIRE_EQUAL(notes.size(), 1U);
    BOOST_CHECK(notes.front().starts_with("material Paint reads the attribute UVMap, "));
}

/**
 * An attribute reads a mesh's first colour and its first UV set by the names an import gives
 * them, whether an input or a pattern's node names it. Any other keeps its name, unless it places
 * a texture.
 **/
BOOST_AUTO_TEST_CASE(an_attribute_reads_the_layers_an_import_names) {
    Scene scene = painted(Attribute{ .name = "displayColor" });
    const auto text = [](const std::string& value) { return Constant{ .type = v3d::material::Type::String, .value = value }; };
    scene.materials.front().nodes["uvs"] = { .definition = "ND_geompropvalue_vector2", .inputs = { { "geomprop", text("UVMap") } } };
    scene.materials.front().nodes["worn"] = { .definition = "ND_geompropvalue_float", .inputs = { { "geomprop", text("worn") } } };
    scene.materials.front().nodes["image"] = { .definition = "ND_image_color3", .inputs = { { "texcoord", Attribute{ .name = "UVMap" } } } };
    Mesh mesh = wearer({ "st" });
    v3d::interchange::mesh::Attribute<glm::vec4> colour;
    colour.name = "displayColor";
    mesh.colors.push_back(colour);
    scene.meshes.push_back(mesh);

    std::vector<std::string> notes;
    const std::vector<Material> made = importMaterials(scene, &notes);
    BOOST_REQUIRE_EQUAL(made.size(), 1U);
    BOOST_CHECK(required(made[0].surface).inputs.at("base_color") == Input(Attribute{ .name = "color" }));
    BOOST_CHECK(made[0].nodes.at("uvs").inputs.at("geomprop") == Input(text("uv")));
    BOOST_CHECK(made[0].nodes.at("worn").inputs.at("geomprop") == Input(text("worn")));
    BOOST_CHECK(made[0].nodes.at("image").inputs.at("texcoord") == Input(Attribute{ .name = "uv" }));
    BOOST_CHECK(notes.empty());
}

/**
 * A material the file gave no surface can be edited, and each made has an id of its own.
 **/
BOOST_AUTO_TEST_CASE(a_material_without_a_surface_is_given_a_plain_one) {
    Scene scene = painted(reading(""));
    required(scene.materials.front().surface).definition = "ND_hair";
    scene.materials.push_back(Material::make("Bare"));
    scene.materials.back().surface.reset();
    std::vector<std::string> notes;
    const std::vector<Material> made = importMaterials(scene, &notes);
    BOOST_REQUIRE_EQUAL(made.size(), 2U);
    BOOST_CHECK_EQUAL(required(made[0].surface).definition, "ND_hair");
    BOOST_CHECK_EQUAL(required(made[1].surface).definition, std::string(v3d::material::kOpenPbrSurface));
    BOOST_CHECK(required(made[1].surface).inputs.empty());
    BOOST_CHECK(!made[0].id.nil());
    BOOST_CHECK(made[0].id != scene.materials[0].id);
    BOOST_CHECK(made[0].id != importMaterials(scene, &notes).at(0).id);
}

/**
 * A number a document cannot save is left out with a note, and the inputs beside it stay.
 **/
BOOST_AUTO_TEST_CASE(a_number_that_is_not_finite_is_left_out) {
    Scene scene = painted(reading(""));
    required(scene.materials.front().surface).inputs["emission_luminance"] =
        Constant{ .type = v3d::material::Type::Float, .value = std::numeric_limits<float>::infinity() };
    std::vector<std::string> notes;
    const std::vector<Material> made = importMaterials(scene, &notes);
    BOOST_REQUIRE_EQUAL(made.size(), 1U);
    BOOST_CHECK_EQUAL(required(made[0].surface).inputs.size(), 1U);
    BOOST_REQUIRE_EQUAL(notes.size(), 1U);
    BOOST_CHECK_EQUAL(notes.front(), "material Paint's input emission_luminance has a value the editor cannot hold, and is left out");
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
