/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/colour/Config.h>
#include <api/material/Constant.h>
#include <api/material/Input.h>
#include <api/material/Material.h>
#include <api/material/Texture.h>
#include <api/material/Type.h>
#include <api/material/textures/Find.h>
#include <api/material/textures/Found.h>
#include <api/material/textures/Preset.h>
#include <api/material/textures/Presets.h>
#include <api/material/textures/Set.h>
#include <api/type/Failure.h>

#include <expected>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

#include "Folder.h"

#include <boost/filesystem/path.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec4.hpp>

namespace {

namespace textures = v3d::material::textures;
using textures::Found;
using textures::Preset;
using textures::Set;
using textures::test::Folder;
using v3d::material::Constant;
using v3d::material::Input;
using v3d::material::Texture;
using v3d::material::Type;
using Names = std::vector<std::string>;

constexpr const char* const SRGB = "srgb_rec709_scene";

/** What the defaults find somewhere. **/
Found found(const boost::filesystem::path& from) {
    const std::expected<Found, v3d::type::Failure> read = textures::find(from, textures::Presets().defaults(), v3d::colour::Config());
    if (!read) {
        throw std::runtime_error(read.error().reason);
    }
    return *read;
}

/** The one set the defaults find somewhere. **/
Set one(const boost::filesystem::path& from) {
    const Found read = found(from);
    BOOST_REQUIRE(read.sets.size() == 1U);
    return read.sets.front();
}

/** The names of the inputs a set feeds. **/
Names fed(const Set& set) {
    Names names;
    for (const auto& [name, input] : set.inputs) {
        names.push_back(name);
    }
    return names;
}

BOOST_AUTO_TEST_CASE(painters_metal_rough_export_is_read_test) {
    const Folder folder("metal_rough");
    folder.image("Robot_Body_BaseColor.png", { 10, 20, 30 });
    folder.image("Robot_Body_Metallic.png", { 40 });
    folder.image("Robot_Body_Roughness.png", { 50 });
    folder.image("Robot_Body_Normal.png", { 128, 128, 255 });
    folder.image("Robot_Body_Emissive.png", { 1, 2, 3 });
    folder.image("Robot_Body_Height.png", { 128 });
    folder.image("Robot_Body_Mixed_AO.png", { 255 });
    folder.text("Robot.spp", "a project, which is no image");

    const Set set = one(folder.path());
    BOOST_TEST(set.name == "Robot_Body");
    BOOST_TEST(set.preset == "painter-metal-rough");
    BOOST_TEST(fed(set) == (Names { "base_color", "base_metalness",
        "emission_color", "emission_luminance", "geometry_normal", "specular_roughness" }), boost::test_tools::per_element());
    const std::string at = (folder.path() / "Robot_Body_").generic_string();
    BOOST_TEST((set.inputs.at("base_color") == Input(Texture { .file = at + "BaseColor.png", .colourSpace = SRGB })));
    BOOST_TEST((set.inputs.at("base_metalness") == Input(Texture { .file = at + "Metallic.png" })));
    BOOST_TEST((set.inputs.at("specular_roughness") == Input(Texture { .file = at + "Roughness.png" })));
    BOOST_TEST((set.inputs.at("geometry_normal") == Input(Texture { .file = at + "Normal.png" })));
    BOOST_TEST((set.inputs.at("emission_color") == Input(Texture { .file = at + "Emissive.png", .colourSpace = SRGB })));
    BOOST_TEST((set.inputs.at("emission_luminance") == Input(Constant { .type = Type::Float, .value = 1.0F })));
    BOOST_TEST(set.files.size() == 5U);
    BOOST_TEST(set.notes.size() == 2U);
    BOOST_TEST(Folder::noted(set.notes, { "Robot_Body_Mixed_AO.png", "ambient occlusion" }));
    BOOST_TEST(Folder::noted(set.notes, { "Robot_Body_Height.png", "height" }));
}

BOOST_AUTO_TEST_CASE(painters_openpbr_names_are_read_test) {
    const Folder folder("openpbr");
    folder.image("Robot_base_color.png", { 10, 20, 30 });
    folder.image("Robot_base_metalness.png", { 40 });
    folder.image("Robot_specular_roughness.png", { 50 });
    folder.image("Robot_coat_weight.png", { 60 });
    folder.image("Robot_coat_roughness.png", { 70 });
    folder.image("Robot_Coat_Normal.png", { 128, 128, 255 });
    folder.image("Robot_geometry_normal.png", { 128, 128, 255 });
    const Set set = one(folder.path());
    BOOST_TEST(set.name == "Robot");
    BOOST_TEST(set.preset == "painter-openpbr");
    BOOST_TEST(fed(set) == (Names { "base_color", "base_metalness", "coat_roughness", "coat_weight", "geometry_coat_normal", "geometry_normal", "specular_roughness" }),
        boost::test_tools::per_element());
    BOOST_TEST(Folder::file(set.inputs, "coat_roughness") == "Robot_coat_roughness.png");
    BOOST_TEST(Folder::file(set.inputs, "geometry_coat_normal") == "Robot_Coat_Normal.png");
    BOOST_TEST(set.notes.empty());
}

BOOST_AUTO_TEST_CASE(gltfs_packed_images_are_read_test) {
    const Folder folder("gltf");
    folder.image("Robot_baseColor.png", { 10, 20, 30, 40 });
    folder.image("Robot_occlusionRoughnessMetallic.png", { 255, 50, 60 });
    folder.image("Robot_normal.png", { 128, 128, 255 });
    const Set set = one(folder.path());
    BOOST_TEST(set.preset == "gltf");
    const Texture roughness = Folder::texture(set.inputs, "specular_roughness");
    const Texture metalness = Folder::texture(set.inputs, "base_metalness");
    BOOST_TEST(roughness.file == (folder.path() / "Robot_occlusionRoughnessMetallic.png").generic_string());
    BOOST_TEST(metalness.file == roughness.file);
    BOOST_TEST((roughness.channel == Texture::Channel::Green));
    BOOST_TEST((metalness.channel == Texture::Channel::Blue));
    BOOST_TEST((Folder::texture(set.inputs, "geometry_opacity").channel == Texture::Channel::Alpha));
    BOOST_TEST(Folder::noted(set.notes, { "Robot_occlusionRoughnessMetallic.png", "ambient occlusion" }));

    // a base colour with no alpha packs no opacity, and says nothing of it
    folder.image("Robot_baseColor.png", { 10, 20, 30 });
    const Set opaque = one(folder.path());
    BOOST_TEST(!opaque.inputs.contains("geometry_opacity"));
    BOOST_TEST(opaque.notes.size() == 1U);
}

BOOST_AUTO_TEST_CASE(a_texture_librarys_names_and_directx_normals_are_read_test) {
    const Folder folder("generic");
    folder.image("wood_floor_diff_1k.jpg", { 10, 20, 30 });
    folder.image("wood_floor_gloss_1k.png", { 200 });
    folder.image("wood_floor_nor_dx_1k.png", { 128, 128, 255 });
    folder.image("wood_floor_disp_1k.png", { 128 });
    const Set set = one(folder.path());
    BOOST_TEST(set.name == "wood_floor_1k");
    BOOST_TEST(set.preset == "generic");
    BOOST_TEST((Folder::texture(set.inputs, "geometry_normal").green == Texture::Green::Down));
    // a gloss is one minus the roughness
    const Texture roughness = Folder::texture(set.inputs, "specular_roughness");
    BOOST_TEST((roughness.scale == glm::vec4(-1.0F)));
    BOOST_TEST((roughness.bias == glm::vec4(1.0F)));

    // a word joined to the image's name says the same, and one of a pair is taken
    const Folder joined("joined");
    joined.image("Bricks076_1K-PNG_Color.png", { 10, 20, 30 });
    joined.image("Bricks076_1K-PNG_NormalDX.png", { 128, 128, 255 });
    joined.image("Bricks076_1K-PNG_NormalGL.png", { 128, 128, 255 });
    const Set bricks = one(joined.path());
    BOOST_TEST(bricks.name == "Bricks076_1K_PNG");
    BOOST_TEST(Folder::file(bricks.inputs, "geometry_normal") == "Bricks076_1K-PNG_NormalDX.png");
    BOOST_TEST((Folder::texture(bricks.inputs, "geometry_normal").green == Texture::Green::Down));
    BOOST_TEST(Folder::noted(bricks.notes, { "Bricks076_1K-PNG_NormalGL.png is left out" }));
}

BOOST_AUTO_TEST_CASE(tiles_become_one_file_and_a_missing_one_is_noted_test) {
    const Folder folder("tiles");
    for (const std::string tile : { "1001", "1002", "1011" }) {
        folder.image("Robot_BaseColor." + tile + ".png", { 10, 20, 30 });
        folder.image("Robot_Roughness." + tile + ".png", { 50 });
    }
    folder.image("Robot_Metallic.1001.png", { 40 });
    folder.image("Robot_Metallic.1011.png", { 40 });
    folder.image("Robot_Normal.png", { 128, 128, 255 });
    const Set set = one(folder.path());
    BOOST_TEST(Folder::texture(set.inputs, "base_color").file == (folder.path() / "Robot_BaseColor.<UDIM>.png").generic_string());
    BOOST_TEST(Folder::file(set.inputs, "geometry_normal") == "Robot_Normal.png");
    BOOST_TEST(set.files.size() == 9U);
    // an image with no tiles covers every one
    BOOST_TEST(set.notes == (Names { "Robot_Metallic.<UDIM>.png has no tile 1002" }), boost::test_tools::per_element());
}

BOOST_AUTO_TEST_CASE(images_of_other_sizes_and_unknown_names_are_noted_test) {
    const Folder folder("sizes");
    folder.image("Robot_BaseColor.png", { 10, 20, 30 }, { 4U, 4U });
    folder.image("Robot_Roughness.png", { 50 }, { 4U, 4U });
    folder.image("Robot_Metallic.png", { 40 }, { 2U, 4U });
    folder.image("Robot_preview.png", { 1, 2, 3 });
    folder.text("Robot_Normal.png", "not an image");
    const Found read = found(folder.path());
    BOOST_REQUIRE(read.sets.size() == 1U);
    BOOST_TEST(!read.sets[0].inputs.contains("geometry_normal"));
    BOOST_TEST(read.sets[0].notes.size() == 2U);
    BOOST_TEST(Folder::noted(read.sets[0].notes, { "Robot_Metallic.png is 2 by 4, and Robot_BaseColor.png is 4 by 4" }));
    BOOST_TEST(Folder::noted(read.sets[0].notes, { "Robot_Normal.png is left out" }));
    BOOST_TEST(read.notes == (Names { "Robot_preview.png is left out, because no preset has an image of its name" }), boost::test_tools::per_element());
}

BOOST_AUTO_TEST_CASE(a_folder_gives_each_set_and_a_file_its_own_test) {
    const Folder folder("several");
    folder.image("Head_BaseColor.png", { 10, 20, 30 });
    folder.image("Head_Roughness.png", { 50 });
    folder.image("Body_baseColor.png", { 10, 20, 30 });
    folder.image("Body_occlusionRoughnessMetallic.png", { 255, 50, 60 });
    const Found both = found(folder.path());
    BOOST_REQUIRE(both.sets.size() == 2U);
    BOOST_TEST(both.sets[0].name == "Body");
    BOOST_TEST(both.sets[0].preset == "gltf");
    BOOST_TEST(both.sets[1].name == "Head");
    BOOST_TEST(both.sets[1].preset == "painter-metal-rough");
    BOOST_TEST(one(folder.path() / "Head_Roughness.png").name == "Head");

    // a set whose files name nothing but their images takes its folder's name
    const Folder bare("bare");
    bare.image("basecolor.png", { 10, 20, 30 });
    BOOST_TEST(one(bare.path()).name == "v3d_textures_bare");

    const std::expected<Found, v3d::type::Failure> none = textures::find(folder.path() / "missing", textures::Presets().defaults(), v3d::colour::Config());
    BOOST_REQUIRE(!none.has_value());
    BOOST_TEST(none.error().reason.contains("missing cannot be read"));
    folder.image("unknown.png", { 1, 2, 3 });
    const std::expected<Found, v3d::type::Failure> stray = textures::find(folder.path() / "unknown.png", textures::Presets().defaults(), v3d::colour::Config());
    BOOST_REQUIRE(!stray.has_value());
    BOOST_TEST(stray.error().reason.contains("unknown.png is in no texture set"));
}

BOOST_AUTO_TEST_CASE(a_projects_own_preset_reads_a_set_test) {
    const Folder folder("own");
    folder.image("wall-paint-1001.png", { 10, 20, 30 });
    folder.image("wall-bend-1001.png", { 128, 128, 255 });
    const Preset own { .name = "studio", .file = "<set>-<image>", .tiled = "<set>-<image>-<UDIM>", .green = Texture::Green::Down,
        .images = { { .name = "paint", .channels = { { .input = "base_color", .colourSpace = "lin_ap1_scene" } } },
            { .name = "bend", .channels = { { .input = "geometry_normal" } } } } };
    BOOST_TEST(!textures::find(folder.path(), textures::Presets().defaults(), v3d::colour::Config()).has_value());
    const std::expected<Found, v3d::type::Failure> read = textures::find(folder.path(), { own }, v3d::colour::Config());
    BOOST_REQUIRE(read.has_value());
    BOOST_REQUIRE(read->sets.size() == 1U);
    const Set& set = read->sets.front();
    BOOST_TEST(set.preset == "studio");
    BOOST_TEST((set.inputs.at("base_color") == Input(Texture { .file = (folder.path() / "wall-paint-<UDIM>.png").generic_string(), .colourSpace = "lin_ap1_scene" })));
    BOOST_TEST((Folder::texture(set.inputs, "geometry_normal").green == Texture::Green::Down));
}

BOOST_AUTO_TEST_CASE(a_file_that_states_a_space_is_read_in_it_test) {
    const Folder folder("stated");
    folder.image("Robot_BaseColor.exr", { 10, 20, 30 }, { 2U, 2U }, "lin_ap1_scene");
    folder.image("Robot_Emissive.exr", { 10, 20, 30 });
    const Set set = one(folder.path());
    BOOST_TEST(Folder::texture(set.inputs, "base_color").colourSpace == "lin_ap1_scene");
    BOOST_TEST(Folder::texture(set.inputs, "emission_color").colourSpace == SRGB);
    BOOST_TEST(set.notes.size() == 2U);
    BOOST_TEST(Folder::noted(set.notes, { "Robot_BaseColor.exr is read as lin_ap1_scene, as the file states, in place of the preset's srgb_rec709_scene" }));
    BOOST_TEST(Folder::noted(set.notes, { "Robot_Emissive.exr holds floats, which are linear as a rule, and is read as the preset's srgb_rec709_scene" }));

    // an hdr is linear by its format, and a tile takes the space of the first
    const Folder tiled("stated_tiles");
    tiled.image("Robot_BaseColor.1001.exr", { 10, 20, 30 }, { 2U, 2U }, "lin_ap1_scene");
    tiled.image("Robot_BaseColor.1002.exr", { 10, 20, 30 }, { 2U, 2U }, "lin_rec709_scene");
    tiled.image("Robot_Emissive.hdr", { 10, 20, 30 });
    const Set tiles = one(tiled.path());
    BOOST_TEST(Folder::texture(tiles.inputs, "base_color").colourSpace == "lin_ap1_scene");
    BOOST_TEST(Folder::texture(tiles.inputs, "emission_color").colourSpace == "lin_rec709_scene");
    BOOST_TEST(Folder::noted(tiles.notes, { "Robot_BaseColor.1002.exr does not state the space that Robot_BaseColor.1001.exr does" }));
}

BOOST_AUTO_TEST_CASE(a_studios_file_rule_comes_before_what_the_file_states_test) {
    const Folder folder("rules");
    folder.image("Robot_acescg_BaseColor.exr", { 10, 20, 30 }, { 2U, 2U }, "lin_rec709_scene");
    const std::expected<Found, v3d::type::Failure> ruled = textures::find(folder.path(), textures::Presets().defaults(), folder.studio());
    BOOST_REQUIRE(ruled.has_value());
    BOOST_REQUIRE(ruled->sets.size() == 1U);
    BOOST_TEST(Folder::texture(ruled->sets[0].inputs, "base_color").colourSpace == "ACEScg");
    BOOST_TEST(Folder::noted(ruled->sets[0].notes, { "is read as ACEScg, as the colour configuration rules, in place of the preset's srgb_rec709_scene" }));
}

BOOST_AUTO_TEST_CASE(a_set_is_put_on_a_material_and_leaves_its_other_inputs_test) {
    v3d::material::Material material = v3d::material::Material::make("Robot");
    Folder::surface(&material).inputs["coat_weight"] = Constant { .type = Type::Float, .value = 0.5F };
    Folder::surface(&material).inputs["emission_luminance"] = Constant { .type = Type::Float, .value = 80.0F };
    Folder::surface(&material).inputs["base_color"] = Texture { .file = "old.png" };
    const Set set { .inputs = { { "base_color", Texture { .file = "new.png" } }, { "emission_luminance", Constant { .type = Type::Float, .value = 1.0F } } } };
    BOOST_REQUIRE(textures::apply(set, &material).has_value());
    BOOST_TEST((Folder::surface(&material).inputs == std::map<std::string, Input> { { "base_color", Texture { .file = "new.png" } },
        { "coat_weight", Constant { .type = Type::Float, .value = 0.5F } }, { "emission_luminance", Constant { .type = Type::Float, .value = 80.0F } } }));
    BOOST_TEST(v3d::material::check(material).empty());

    Folder::surface(&material).definition = "ND_hair";
    BOOST_TEST(!textures::apply(set, &material).has_value());
}

};  // namespace
