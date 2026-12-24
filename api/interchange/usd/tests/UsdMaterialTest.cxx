/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/interchange/Image.h>
#include <api/interchange/Imported.h>
#include <api/interchange/Mesh.h>
#include <api/interchange/Node.h>
#include <api/interchange/tests/Looks.h>
#include <api/interchange/usd/Usd.h>
#include <api/material/Attribute.h>
#include <api/material/Constant.h>
#include <api/material/Material.h>
#include <api/material/Output.h>
#include <api/material/Shader.h>
#include <api/material/Texture.h>
#include <api/material/tests/Required.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include <boost/test/unit_test.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

namespace {

using v3d::interchange::Imported;
using v3d::interchange::Mesh;
using v3d::interchange::Node;
using v3d::interchange::Read;
using v3d::interchange::test::channel;
using v3d::interchange::test::checkNode;
using v3d::interchange::test::checkSurface;
using v3d::interchange::test::colour;
using v3d::interchange::test::flag;
using v3d::interchange::test::from;
using v3d::interchange::test::hasNote;
using v3d::interchange::test::image;
using v3d::interchange::test::materialNamed;
using v3d::interchange::test::number;
using v3d::interchange::test::same;
using v3d::interchange::test::whole;
using v3d::material::Texture;
using v3d::material::test::required;

Imported readFile(const std::string& path) {
    const Read read = v3d::interchange::usd::read(path, V3D_MATERIALX_LIBRARIES);
    BOOST_REQUIRE_MESSAGE(read, (read ? std::string() : read.error().describe()));
    return *read;
}

/**
 * The mesh of the node of a name.
 **/
const Mesh& meshOf(const Imported& imported, std::string_view node) {
    const auto found = std::ranges::find(imported.scene.nodes, node, &Node::name);
    BOOST_REQUIRE_MESSAGE(found != imported.scene.nodes.end() && found->mesh, "no node named " + std::string(node) + " has a mesh");
    return imported.scene.meshes[*found->mesh];
}

/**
 * The name of the material of a slot of a mesh.
 **/
std::string materialOf(const Imported& imported, const Mesh& mesh, std::size_t slot) {
    BOOST_REQUIRE_LT(slot, mesh.slots.size());
    BOOST_REQUIRE(mesh.slots[slot].material);
    return imported.scene.materials[*mesh.slots[slot].material].name;
}

BOOST_AUTO_TEST_SUITE(usd_material_test)

/**
 * Blender's preview network is read for each part of it, and the scope Blender keeps its
 * materials in makes no node. A mask is OpenPBR's opacity through the translation.
 **/
BOOST_AUTO_TEST_CASE(usd_reads_what_blender_writes_test) {
    const Imported imported = readFile("data/materials.usda");

    BOOST_CHECK(std::ranges::find(imported.scene.nodes, "_materials", &Node::name) == imported.scene.nodes.end());
    checkSurface(imported, "Paint", { { "base_color", colour(0.8F, 0.1F, 0.05F) }, { "specular_roughness", number(0.4F) } });
    checkSurface(imported, "Brass", { { "base_color", colour(0.9F, 0.7F, 0.3F) }, { "base_metalness", number(1.0F) }, { "specular_roughness", number(0.25F) } });
    checkSurface(imported, "Coated",
        { { "specular_roughness", number(0.5F) }, { "coat_weight", number(0.8F) }, { "coat_roughness", number(0.1F) }, { "coat_ior", number(1.5F) } });
    checkSurface(imported, "Lamp",
        { { "specular_roughness", number(0.5F) }, { "emission_color", colour(4.0F, 2.0F, 1.0F) }, { "emission_luminance", number(1.0F) } });

    Texture base = image("textures/base.png", "srgb_rec709_scene");
    base.wrapU = Texture::Wrap::Clamp;
    base.wrapV = Texture::Wrap::Clamp;
    base.uvs = "UVMap";
    base.uvScale = glm::vec2(2.0F, 3.0F);
    base.rotation = glm::radians(30.0F);
    base.offset = glm::vec2(0.25F, 0.5F);
    checkSurface(imported, "Mapped",
        { { "base_color", base }, { "base_metalness", channel("textures/packed.png", Texture::Channel::Blue) },
            { "specular_roughness", channel("textures/packed.png", Texture::Channel::Green) }, { "geometry_normal", image("textures/bumps.png", "data") },
            { "emission_color", image("textures/glow.png", "srgb_rec709_scene") }, { "emission_luminance", number(1.0F) } });
    checkSurface(imported, "Glass", { { "geometry_opacity", number(0.1F) }, { "specular_roughness", number(0.0F) }, { "specular_ior", number(1.45F) } });
    checkSurface(imported, "Cloth", { { "specular_roughness", number(0.5F) } });
    checkSurface(imported, "Brushed", { { "base_metalness", number(1.0F) } });
    checkSurface(imported, "Tinted", { { "specular_roughness", number(0.5F) } });
    Texture seen = image("textures/leaf.png", "srgb_rec709_scene");
    seen.channel = Texture::Channel::Alpha;
    checkSurface(imported, "Leaf",
        { { "base_color", image("textures/leaf.png", "srgb_rec709_scene") }, { "specular_roughness", number(0.5F) },
            { "geometry_opacity", from("SR_Leaf_translation", "geometry_opacity_out") } });
    checkNode(imported, "Leaf", "SR_Leaf_translation",
        { .definition = "ND_UsdPreviewSurface_to_open_pbr_surface", .inputs = { { "opacity", seen }, { "opacityThreshold", number(0.5F) } } });
    // Blender writes the specular level as an input UsdPreviewSurface does not have
    BOOST_CHECK(hasNote(imported, "material Tinted's input specular is not one"));
    BOOST_CHECK_EQUAL(imported.notes.size(), 1U);
}

/**
 * A mesh has a slot for each face set of its materials, and the faces of each are in its slot.
 **/
BOOST_AUTO_TEST_CASE(usd_face_sets_become_slots_test) {
    const Imported blender = readFile("data/materials.usda");
    const Mesh& pair = meshOf(blender, "Pair");
    BOOST_REQUIRE_EQUAL(pair.slots.size(), 2U);
    BOOST_CHECK_EQUAL(materialOf(blender, pair, 0), "Brass");
    BOOST_CHECK_EQUAL(materialOf(blender, pair, 1), "Paint");
    BOOST_CHECK_EQUAL(std::ranges::count(pair.faceSlots, 0), 1);
    BOOST_CHECK_EQUAL(std::ranges::count(pair.faceSlots, 1), 5);

    // a face two sets name is in the first's slot, and one no set gives a material is in the mesh's
    const Imported written = readFile("data/networks.usda");
    const Mesh& sheet = meshOf(written, "Sheet");
    BOOST_REQUIRE_EQUAL(sheet.slots.size(), 3U);
    BOOST_CHECK_EQUAL(materialOf(written, sheet, 0), "Standard");
    BOOST_CHECK_EQUAL(materialOf(written, sheet, 1), "Open");
    BOOST_CHECK_EQUAL(materialOf(written, sheet, 2), "Preview");
    BOOST_CHECK(sheet.faceSlots == std::vector<std::int32_t>({ 0, 1, 2, 2 }));
    BOOST_CHECK(hasNote(written, "mesh Sheet has a material on a face it does not have"));
}

/**
 * A mesh takes the binding made for a full render before one for any purpose. The instances of a
 * prototype share a mesh where their materials are the same, and not where they are not.
 **/
BOOST_AUTO_TEST_CASE(usd_bindings_are_resolved_test) {
    const Imported imported = readFile("data/networks.usda");

    BOOST_CHECK_EQUAL(materialOf(imported, meshOf(imported, "Finished"), 0), "Open");
    BOOST_CHECK_EQUAL(materialOf(imported, meshOf(imported, "One"), 0), "Standard");
    BOOST_CHECK_EQUAL(materialOf(imported, meshOf(imported, "Two"), 0), "Open");
    BOOST_CHECK_EQUAL(&meshOf(imported, "One"), &meshOf(imported, "Three"));
    BOOST_CHECK_NE(&meshOf(imported, "One"), &meshOf(imported, "Two"));
    BOOST_CHECK_EQUAL(meshOf(imported, "Two").points.size(), 3U);
}

/**
 * A preview network of every node it can hold, through a node graph, on every input the
 * surface has. The displacement is the material's own terminal, in metres.
 **/
BOOST_AUTO_TEST_CASE(usd_reads_a_preview_network_test) {
    const Imported imported = readFile("data/networks.usda");

    Texture tiles = image("textures/tiles.<UDIM>.png", "srgb_rec709_scene");
    tiles.scale = glm::vec4(0.5F, 0.6F, 0.7F, 1.0F);
    tiles.bias = glm::vec4(0.1F, 0.2F, 0.3F, 0.0F);
    tiles.wrapU = Texture::Wrap::Mirror;
    tiles.wrapV = Texture::Wrap::Clamp;
    tiles.uvs = "detail";
    tiles.uvScale = glm::vec2(2.0F, 3.0F);
    tiles.rotation = glm::radians(90.0F);
    tiles.offset = glm::vec2(0.25F, 0.5F);
    Texture bumps = image("textures/bumps.png", "data");
    bumps.normalScale = 0.5F;
    bumps.green = Texture::Green::Down;
    checkSurface(imported, "Preview",
        { { "base_color", tiles }, { "base_metalness", channel("textures/packed.png", Texture::Channel::Red, { .scale = 0.5F, .bias = 0.25F }) },
            { "specular_roughness", number(0.25F) }, { "specular_ior", number(1.4F) }, { "coat_weight", v3d::material::Attribute { .name = "worn" } },
            { "coat_roughness", number(0.2F) }, { "coat_ior", number(1.5F) }, { "geometry_opacity", number(0.5F) }, { "geometry_normal", bumps } });
    BOOST_CHECK(hasNote(imported, "material Preview's occlusion has no counterpart"));
    BOOST_CHECK(hasNote(imported, "material Preview has a texture that is black outside its image"));

    const v3d::material::Shader& displacement = required(materialNamed(imported, "Preview").displacement);
    BOOST_CHECK_EQUAL(displacement.definition, "ND_displacement_float");
    BOOST_CHECK(same(displacement.inputs.at("displacement"), number(2.0F)));
    BOOST_CHECK(same(displacement.inputs.at("scale"), number(0.01F)));
}

/**
 * A network of MaterialX's definitions is read before the universal one, whether the stage holds
 * it or refers to a .mtlx file that does. Its patterns are the material's, and its lengths are in
 * metres.
 **/
BOOST_AUTO_TEST_CASE(usd_reads_a_materialx_network_test) {
    const Imported imported = readFile("data/networks.usda");

    checkSurface(imported, "Standard",
        { { "base_weight", number(0.9F) }, { "base_color", colour(0.2F, 0.4F, 0.6F) }, { "coat_ior", number(1.5F) }, { "coat_darkening", number(0.0F) },
            { "specular_roughness", image("textures/packed.png", "") }, { "coat_weight", number(0.7F) }, { "coat_roughness", number(0.15F) } });
    checkSurface(imported, "Shared",
        { { "base_weight", number(0.75F) }, { "base_color", image("textures/base.png", "srgb_rec709_scene") }, { "base_metalness", number(0.5F) } });

    checkSurface(imported, "Open",
        { { "base_color", colour(0.3F, 0.2F, 0.1F, "lin_ap1_scene") }, { "specular_roughness", v3d::material::Output { .node = "Speckle", .output = {} } },
            { "transmission_weight", number(0.5F) }, { "transmission_depth", number(0.04F) }, { "geometry_thin_walled", flag(true) } });
    const v3d::material::Material& open = materialNamed(imported, "Open");
    BOOST_REQUIRE_EQUAL(open.nodes.size(), 1U);
    BOOST_CHECK_EQUAL(open.nodes.at("Speckle").definition, "ND_noise2d_float");
    BOOST_CHECK(same(open.nodes.at("Speckle").inputs.at("amplitude"), number(0.5F)));
    const v3d::material::Shader& displacement = required(open.displacement);
    BOOST_CHECK(same(displacement.inputs.at("displacement"), number(3.0F)));
    BOOST_CHECK(same(displacement.inputs.at("scale"), number(0.02F)));
}

/**
 * A material with no surface that is read is still one of the scene's, with a note that says why.
 **/
BOOST_AUTO_TEST_CASE(usd_notes_a_surface_it_does_not_read_test) {
    const Imported imported = readFile("data/networks.usda");

    BOOST_CHECK(!materialNamed(imported, "Renderer").surface);
    BOOST_CHECK(hasNote(imported, "material Renderer's surface for ri is left out"));
    BOOST_CHECK(!materialNamed(imported, "Bare").surface);
    BOOST_CHECK(hasNote(imported, "material Bare has no surface that is read"));
    BOOST_CHECK_EQUAL(imported.notes.size(), 5U);
}

/**
 * Blender's network of MaterialX's definitions, in a package whose images are the scene's.
 **/
BOOST_AUTO_TEST_CASE(usd_reads_a_packages_images_test) {
    const Imported imported = readFile("data/materials.usdz");

    BOOST_CHECK_EQUAL(imported.scene.images.size(), 5U);
    for (const v3d::interchange::Image& each : imported.scene.images) {
        BOOST_CHECK_MESSAGE(each.name.ends_with(".png"), each.name);
        BOOST_CHECK(each.bytes.starts_with("\x89PNG"));
    }
    BOOST_CHECK(imported.notes.empty());
    BOOST_CHECK(same(required(materialNamed(imported, "Paint").surface).inputs.at("base_color"), colour(0.8F, 0.1F, 0.05F)));

    // Blender sets every input, and places the base colour's image by a chain of nodes
    const auto white = colour(1.0F, 1.0F, 1.0F);
    const auto none = number(0.0F);
    checkSurface(imported, "Mapped",
        { { "base_weight", number(1.0F) }, { "base_color", from("node_006") }, { "base_diffuse_roughness", none },
            { "base_metalness", from("bnode__Separate_Color_Blue") }, { "specular_weight", number(1.0F) }, { "specular_color", white },
            { "specular_roughness", from("bnode__Separate_Color_Green") }, { "specular_ior", number(1.5F) }, { "specular_roughness_anisotropy", none },
            { "transmission_weight", none }, { "transmission_color", from("node_006") }, { "subsurface_weight", none },
            { "subsurface_color", from("node_006") }, { "subsurface_radius", number(0.005F) }, { "subsurface_radius_scale", colour(1.0F, 0.2F, 0.1F) },
            { "subsurface_scatter_anisotropy", none }, { "fuzz_weight", none }, { "fuzz_color", white }, { "fuzz_roughness", number(0.5F) },
            { "coat_weight", none }, { "coat_color", white }, { "coat_roughness", number(0.03F) }, { "coat_ior", number(1.5F) },
            { "thin_film_weight", none }, { "thin_film_thickness", none }, { "thin_film_ior", number(1.33F) }, { "emission_luminance", number(1.0F) },
            { "emission_color", from("node_012") }, { "geometry_opacity", number(1.0F) }, { "geometry_thin_walled", flag(false) },
            { "geometry_normal", from("bnode__Normal_Map") }, { "geometry_tangent", from("node_014") } });
    checkNode(imported, "Mapped", "bnode__Normal_Map",
        { .definition = "ND_normalmap_float", .inputs = { { "in", from("node_011") }, { "scale", number(0.5F) } } });
    checkNode(imported, "Mapped", "node_011", { .definition = "ND_convert_vector4_vector3", .inputs = { { "in", image("bumps.png", "") } } });
    checkNode(imported, "Mapped", "node_012",
        { .definition = "ND_convert_color4_color3", .inputs = { { "in", image("glow.png", "srgb_rec709_scene") } } });
    checkNode(imported, "Mapped", "bnode__Separate_Color_Blue",
        { .definition = "ND_extract_color3", .inputs = { { "in", from("node_008") }, { "index", whole(2) } } });
    const auto& placed = materialNamed(imported, "Mapped").nodes.at("bnode__Image_Texture_Color");
    BOOST_CHECK_EQUAL(placed.definition, "ND_image_color4");
    BOOST_CHECK(same(placed.inputs.at("texcoord"), from("node_005")));
    const auto& file = std::get<v3d::material::Constant>(placed.inputs.at("file"));
    BOOST_CHECK_EQUAL(std::get<std::string>(file.value), "base.png");
    BOOST_CHECK_EQUAL(file.colourSpace, "srgb_rec709_scene");
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
