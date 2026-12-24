/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/interchange/gltf/Gltf.h>
#include <api/interchange/Image.h>
#include <api/interchange/Imported.h>
#include <api/interchange/Mesh.h>
#include <api/interchange/tests/Looks.h>
#include <api/material/Material.h>
#include <api/material/Texture.h>
#include <api/material/tests/Required.h>

#include <algorithm>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include <boost/filesystem/path.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

namespace {

using v3d::interchange::Imported;
using v3d::interchange::Mesh;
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
using v3d::interchange::test::whole;
using v3d::material::Texture;
using v3d::material::test::required;

Imported readFile(const std::string& path, const boost::filesystem::path& materialx = V3D_MATERIALX_LIBRARIES) {
    const Read read = v3d::interchange::gltf::read(path, materialx);
    BOOST_REQUIRE_MESSAGE(read, (read ? std::string() : read.error().describe()));
    return *read;
}

const Mesh& meshNamed(const Imported& imported, std::string_view name) {
    const auto found = std::ranges::find(imported.scene.meshes, name, &Mesh::name);
    BOOST_REQUIRE_MESSAGE(found != imported.scene.meshes.end(), "no mesh is named " + std::string(name));
    return *found;
}

BOOST_AUTO_TEST_SUITE(gltf_material_test)

/**
 * Each part of a material that Blender writes is OpenPBR's, and each input at its default is left
 * out. The base colour's placement is the one Blender was given.
 **/
BOOST_AUTO_TEST_CASE(gltf_reads_what_blender_writes_test) {
    const Imported imported = readFile("data/materials.gltf");

    checkSurface(imported, "Paint", { { "base_color", colour(0.8F, 0.1F, 0.05F) }, { "specular_roughness", number(0.4F) } });
    checkSurface(imported, "Brass", { { "base_color", colour(0.9F, 0.7F, 0.3F) }, { "base_metalness", number(1.0F) }, { "specular_roughness", number(0.25F) } });

    Texture base = image("textures/base.png", "srgb_rec709_scene");
    base.wrapU = Texture::Wrap::Clamp;
    base.wrapV = Texture::Wrap::Clamp;
    base.uvScale = glm::vec2(2.0F, 3.0F);
    base.rotation = glm::radians(30.0F);
    base.offset = glm::vec2(0.25F, 0.5F);
    Texture bumps = image("textures/bumps.png", "data");
    bumps.normalScale = 0.5F;
    checkSurface(imported, "Mapped",
        { { "base_color", base }, { "base_metalness", channel("textures/packed.png", Texture::Channel::Blue) },
            { "specular_roughness", channel("textures/packed.png", Texture::Channel::Green) }, { "geometry_normal", bumps },
            { "emission_color", image("textures/glow.png", "srgb_rec709_scene") }, { "emission_luminance", number(1.0F) } });
    checkSurface(imported, "Glass",
        { { "specular_roughness", number(0.0F) }, { "specular_ior", number(1.45F) },
            { "transmission_weight", number(0.9F) }, { "transmission_color", colour(0.2F, 0.8F, 0.6F) }, { "transmission_depth", number(0.5F) } });
    checkSurface(imported, "Coated",
        { { "specular_roughness", number(0.5F) }, { "coat_weight", number(0.8F) }, { "coat_roughness", number(0.1F) }, { "coat_ior", number(1.5F) } });
    checkSurface(imported, "Lamp",
        { { "specular_roughness", number(0.5F) }, { "emission_color", colour(1.0F, 0.5F, 0.25F) }, { "emission_luminance", number(4.0F) } });
    checkSurface(imported, "Cloth",
        { { "specular_roughness", number(0.5F) }, { "fuzz_weight", number(1.0F) }, { "fuzz_color", colour(0.6F, 0.5F, 0.4F) },
            { "fuzz_roughness", number(0.35F) } });
    checkSurface(imported, "Brushed",
        { { "base_metalness", number(1.0F) }, { "specular_roughness_anisotropy", number(0.7F) } });
    checkSurface(imported, "Tinted",
        { { "specular_weight", number(0.6F) }, { "specular_color", colour(0.9F, 0.8F, 0.7F) }, { "specular_roughness", number(0.5F) } });
    // no texture says whether an alpha reaches a cutoff, so the translation's node does
    checkSurface(imported, "Leaf",
        { { "base_color", image("textures/leaf.png", "srgb_rec709_scene") }, { "specular_roughness", number(0.5F) },
            { "geometry_opacity", from("SR_Leaf_translation", "geometry_opacity_out") } });
    checkNode(imported, "Leaf", "SR_Leaf_translation",
        { .definition = "ND_gltf_pbr_to_open_pbr_surface",
            .inputs = { { "alpha", channel("textures/leaf.png", Texture::Channel::Alpha) }, { "alpha_cutoff", number(0.5F) }, { "alpha_mode", whole(1) } } });
}

/**
 * A mesh has a slot for each material its primitives name, by the material's name, and a face is
 * in the slot of its primitive.
 **/
BOOST_AUTO_TEST_CASE(gltf_primitives_become_slots_test) {
    const Imported blender = readFile("data/materials.glb");
    const Mesh& pair = meshNamed(blender, "PairMesh");
    BOOST_REQUIRE_EQUAL(pair.slots.size(), 2U);
    BOOST_CHECK_EQUAL(pair.slots[0].name, "Paint");
    BOOST_CHECK_EQUAL(pair.slots[1].name, "Brass");
    BOOST_CHECK_EQUAL(blender.scene.materials[required(pair.slots[1].material)].name, "Brass");
    // five faces of the cube are painted, and one is brass
    BOOST_CHECK(pair.faceSlots == std::vector<std::int32_t>({ 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1 }));

    const Imported written = readFile("data/extensions.gltf");
    const Mesh& tile = meshNamed(written, "Tile");
    BOOST_REQUIRE_EQUAL(tile.slots.size(), 2U);
    BOOST_CHECK_EQUAL(tile.slots[1].name, "Even film");
    // a primitive with no material puts its faces in no slot, and two of one material share one
    BOOST_CHECK(tile.faceSlots == std::vector<std::int32_t>({ Mesh::NO_SLOT, 0, 1, 0 }));
}

/**
 * An image a .glb holds within itself is one of the scene's, which a texture names by its name.
 **/
BOOST_AUTO_TEST_CASE(gltf_reads_the_images_a_file_holds_test) {
    const Imported blender = readFile("data/materials.glb");
    BOOST_CHECK_EQUAL(blender.scene.images.size(), 5U);
    for (const v3d::interchange::Image& each : blender.scene.images) {
        BOOST_CHECK_MESSAGE(each.name.ends_with(".png"), each.name);
        BOOST_CHECK(each.bytes.starts_with("\x89PNG"));
    }
    const auto& glow = std::get<Texture>(required(materialNamed(blender, "Mapped").surface).inputs.at("emission_color"));
    BOOST_CHECK_EQUAL(glow.file, "glow.png");

    const Imported written = readFile("data/extensions.gltf");
    BOOST_REQUIRE_EQUAL(written.scene.images.size(), 1U);
    BOOST_CHECK_EQUAL(written.scene.images[0].name, "held_within.png");
    checkSurface(written, "Within", { { "base_color", image("held_within.png", "srgb_rec709_scene") }, { "base_metalness", number(1.0F) },
        { "specular_roughness", number(1.0F) } });
}

/**
 * Each part of glTF that Blender does not write, which one hand-written material each holds.
 **/
BOOST_AUTO_TEST_CASE(gltf_reads_every_ratified_extension_test) {
    const Imported imported = readFile("data/extensions.gltf");
    const std::string packed = "textures/packed.png";
    const std::string base = "textures/base.png";
    const auto rough = number(1.0F);
    const auto metal = number(1.0F);
    // glTF's default base colour is white, and OpenPBR's is a grey of 0.8
    const auto white = colour(1.0F, 1.0F, 1.0F);

    // a thickness is in nanometres in glTF and in micrometres in OpenPBR
    checkSurface(imported, "Film",
        { { "base_color", white }, { "base_metalness", metal }, { "specular_roughness", rough }, { "thin_film_weight", channel(packed, Texture::Channel::Red, { .scale = 0.8F }) },
            { "thin_film_thickness", channel(packed, Texture::Channel::Green, { .scale = 0.4F, .bias = 0.1F }) } });
    checkSurface(imported, "Even film",
        { { "base_color", white }, { "base_metalness", metal }, { "specular_roughness", rough }, { "thin_film_weight", number(0.6F) }, { "thin_film_thickness", number(0.3F) },
            { "thin_film_ior", number(1.3F) } });

    Texture lacquered = image(packed, "data");
    lacquered.normalScale = 0.5F;
    checkSurface(imported, "Lacquer",
        { { "base_color", white }, { "base_metalness", metal }, { "specular_roughness", rough }, { "coat_weight", channel(packed, Texture::Channel::Red, { .scale = 0.7F }) },
            { "coat_roughness", channel(packed, Texture::Channel::Green, { .scale = 0.6F }) }, { "coat_ior", number(1.5F) },
            { "geometry_coat_normal", lacquered } });

    checkSurface(imported, "Window",
        { { "base_color", white }, { "base_metalness", metal }, { "specular_roughness", rough },
            { "transmission_weight", channel(packed, Texture::Channel::Red, { .scale = 0.9F }) },
            { "geometry_thin_walled", flag(true) } });
    Texture lit = channel(base, Texture::Channel::Alpha, { .scale = 0.6F });
    checkSurface(imported, "Paper",
        { { "base_color", white }, { "specular_roughness", rough }, { "subsurface_weight", lit }, { "subsurface_color", colour(0.9F, 0.8F, 0.7F) },
            { "subsurface_scatter_anisotropy", number(1.0F) }, { "geometry_thin_walled", flag(true) } });
    checkSurface(imported, "Prism",
        { { "base_color", white }, { "specular_roughness", number(0.0F) }, { "specular_ior", number(1.6F) }, { "transmission_weight", number(1.0F) },
            { "transmission_color", colour(0.2F, 0.4F, 0.6F) }, { "transmission_depth", number(2.0F) }, { "transmission_dispersion_scale", number(0.5F) } });

    Texture tint = image(base, "srgb_rec709_scene");
    tint.scale = glm::vec4(0.5F, 0.6F, 0.7F, 1.0F);
    checkSurface(imported, "Tint",
        { { "base_color", white }, { "base_metalness", metal }, { "specular_roughness", rough }, { "specular_weight", channel(base, Texture::Channel::Alpha, { .scale = 0.4F }) },
            { "specular_color", tint } });
    Texture neon = image(base, "srgb_rec709_scene");
    neon.scale = glm::vec4(0.5F, 1.0F, 0.25F, 1.0F);
    checkSurface(imported, "Neon",
        { { "base_color", white }, { "base_metalness", metal }, { "specular_roughness", rough }, { "emission_color", neon }, { "emission_luminance", number(5.0F) } });

    Texture worn = image(packed, "data");
    worn.normalScale = 0.75F;
    checkSurface(imported, "Worn",
        { { "base_color", white }, { "base_metalness", channel(packed, Texture::Channel::Blue, { .scale = 0.5F }) },
            { "specular_roughness", channel(packed, Texture::Channel::Green, { .scale = 0.25F }) },
            { "geometry_normal", worn } });
    checkSurface(imported, "Foil",
        { { "base_color", white }, { "base_metalness", metal }, { "specular_roughness", rough } });
}

/**
 * A texture keeps its UV set, its wrap and its filter, and its placement is turned from glTF's
 * UVs, which run down from the top left, to those of the scene.
 **/
BOOST_AUTO_TEST_CASE(gltf_reads_a_textures_sampler_and_placement_test) {
    const Imported imported = readFile("data/extensions.gltf");
    Texture veil = image("textures/base.png", "srgb_rec709_scene");
    veil.scale = glm::vec4(0.5F, 0.6F, 0.7F, 1.0F);
    veil.uvs = "TEXCOORD_1";
    veil.wrapU = Texture::Wrap::Mirror;
    veil.wrapV = Texture::Wrap::Clamp;
    veil.filter = Texture::Filter::Closest;
    veil.rotation = 0.5F;
    veil.uvScale = glm::vec2(2.0F, 3.0F);
    veil.offset = glm::vec2(0.25F + (3.0F * glm::sin(0.5F)), 1.0F - 0.5F - (3.0F * glm::cos(0.5F)));
    Texture seen = veil;
    seen.colourSpace = "data";
    seen.channel = Texture::Channel::Alpha;
    seen.scale = glm::vec4(0.8F, 1.0F, 1.0F, 1.0F);
    checkSurface(imported, "Veil",
        { { "base_color", veil }, { "base_metalness", number(1.0F) }, { "specular_roughness", number(1.0F) }, { "geometry_opacity", seen } });
}

/**
 * What OpenPBR has no counterpart of is left out with a note, and so is an extension that is a
 * draft or that is not read.
 **/
BOOST_AUTO_TEST_CASE(gltf_notes_what_a_material_loses_test) {
    const Imported imported = readFile("data/extensions.gltf");

    BOOST_CHECK(hasNote(imported, "material Worn's occlusion has no counterpart in OpenPBR Surface"));
    BOOST_CHECK(hasNote(imported, "material Grain's anisotropy texture"));
    BOOST_CHECK(hasNote(imported, "material Grain's anisotropy_rotation has no counterpart"));
    BOOST_CHECK(hasNote(imported, "material Flat has KHR_materials_unlit"));
    BOOST_CHECK(hasNote(imported, "material Sign has KHR_materials_retroreflection, which is left out"));
    BOOST_CHECK(hasNote(imported, "material Skin has KHR_materials_subsurface, which is left out"));
    for (const std::string& note : imported.notes) {
        BOOST_TEST_MESSAGE(note);
    }
    BOOST_CHECK_EQUAL(imported.notes.size(), 6U);
    BOOST_CHECK_EQUAL(imported.scene.materials.back().name, "material " + std::to_string(imported.scene.materials.size()));
}

/**
 * Without MaterialX's libraries the scene is read, and its materials have no surface.
 **/
BOOST_AUTO_TEST_CASE(gltf_reads_a_scene_without_the_libraries_test) {
    const Imported imported = readFile("data/materials.gltf", "data/no such directory");

    BOOST_CHECK_EQUAL(meshNamed(imported, "PairMesh").slots.size(), 2U);
    BOOST_CHECK(!materialNamed(imported, "Paint").surface);
    BOOST_CHECK(hasNote(imported, "the materials have no surface"));
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
