/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/colour/Config.h>
#include <api/image/Image.h>
#include <api/image/production/Read.h>
#include <api/material/Attribute.h>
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
#include <api/material/textures/Write.h>
#include <api/material/textures/Written.h>
#include <api/type/Failure.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <map>
#include <span>
#include <stdexcept>
#include <string>
#include <variant>
#include <vector>

#include "Folder.h"

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/gtc/packing.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace {

namespace textures = v3d::material::textures;
using textures::Found;
using textures::Preset;
using textures::Set;
using textures::Written;
using textures::test::Folder;
using v3d::material::Constant;
using v3d::material::Input;
using v3d::material::Material;
using v3d::material::Texture;
using v3d::material::Type;
using Pixel = std::vector<int>;

/** A default by its name. **/
Preset preset(const std::string& name) {
    return *textures::Presets().named(name);
}

/** The one set a preset reads in a folder. **/
Set read(const boost::filesystem::path& folder, const Preset& by) {
    const std::expected<Found, v3d::type::Failure> found = textures::find(folder, { by }, v3d::colour::Config());
    if (!found || found->sets.size() != 1U) {
        throw std::runtime_error(found ? "the folder holds more sets than one" : found.error().reason);
    }
    return found->sets.front();
}

Written write(const Material& material, const Preset& by, const boost::filesystem::path& folder) {
    const std::expected<Written, v3d::type::Failure> written = textures::write(material, by, { .directory = folder, .set = "Out" }, v3d::colour::Config());
    if (!written) {
        throw std::runtime_error(written.error().reason);
    }
    return *written;
}

/** Every pixel an input reads, a tile after another, as its image holds them. **/
std::vector<Pixel> pixelsOf(const Set& set, const std::string& input) {
    const std::string file = Folder::texture(set.inputs, input).file;
    std::vector<Pixel> pixels;
    for (const boost::filesystem::path& each : set.files) {
        std::string tiled = file;
        if (const std::size_t at = tiled.find("<UDIM>"); at != std::string::npos) {
            const std::string name = each.generic_string();
            if (name.size() + 2 != tiled.size() || !name.starts_with(tiled.substr(0, at))) {
                continue;
            }
            tiled = name;
        }
        if (tiled == each.generic_string()) {
            pixels.push_back(Folder::pixel(each));
        }
    }
    return pixels;
}

/** An input as it is without its file's folder and set, which differ where the set is written. **/
Input elsewhere(Input input, const std::string& from) {
    if (Texture* const texture = std::get_if<Texture>(&input)) {
        const std::string name = boost::filesystem::path(texture->file).filename().string();
        texture->file = name.substr(from.size());
    }
    return input;
}

/**
 * Read a set by a preset, write it by the same one and read what was written. Every input, note
 * and pixel must come back.
 **/
void roundTrip(const Folder& folder, const Preset& by) {
    const Set before = read(folder.path(), by);
    Material material = Material::make("Robot");
    BOOST_REQUIRE(textures::apply(before, &material).has_value());
    const Folder out("written");
    const Written written = write(material, by, out.path());
    BOOST_TEST(written.files.size() == before.files.size());
    BOOST_TEST(written.notes.empty());
    const Set after = read(out.path(), by);
    BOOST_TEST(after.name == "Out");
    BOOST_REQUIRE(after.inputs.size() == before.inputs.size());
    for (const auto& [name, input] : before.inputs) {
        BOOST_TEST_CONTEXT(name) {
            BOOST_REQUIRE(after.inputs.contains(name));
            BOOST_TEST((elsewhere(after.inputs.at(name), "Out") == elsewhere(input, before.name)));
            if (std::holds_alternative<Texture>(input)) {
                BOOST_TEST((pixelsOf(after, name) == pixelsOf(before, name)));
                BOOST_TEST(!pixelsOf(after, name).empty());
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(painters_metal_rough_set_comes_back_test) {
    const Folder folder("back_metal_rough");
    for (const std::string tile : { "1001", "1002" }) {
        folder.image("Robot_BaseColor." + tile + ".png", { 10, 20, 30 });
        folder.image("Robot_Metallic." + tile + ".png", { 40 });
        folder.image("Robot_Roughness." + tile + ".png", { 51 });
        folder.image("Robot_Normal." + tile + ".png", { 100, 140, 250 });
        folder.image("Robot_Emissive." + tile + ".png", { 1, 2, 3 });
    }
    folder.image("Robot_BaseColor.1002.png", { 200, 201, 202 });
    roundTrip(folder, preset("painter-metal-rough"));
}

BOOST_AUTO_TEST_CASE(painters_openpbr_set_comes_back_test) {
    const Folder folder("back_openpbr");
    folder.image("Robot_base_color.png", { 10, 20, 30 });
    folder.image("Robot_specular_roughness.png", { 51 });
    folder.image("Robot_fuzz_color.png", { 5, 6, 7 });
    folder.image("Robot_coat_weight.png", { 60 });
    folder.image("Robot_geometry_coat_normal.png", { 100, 140, 250 });
    roundTrip(folder, preset("painter-openpbr"));
}

BOOST_AUTO_TEST_CASE(gltfs_packed_set_comes_back_test) {
    const Folder folder("back_gltf");
    folder.image("Robot_baseColor.png", { 10, 20, 30, 77 });
    folder.image("Robot_occlusionRoughnessMetallic.png", { 255, 50, 60 });
    folder.image("Robot_normal.png", { 100, 140, 250 });
    folder.image("Robot_emissive.png", { 1, 2, 3 });
    roundTrip(folder, preset("gltf"));
}

BOOST_AUTO_TEST_CASE(the_generic_set_comes_back_test) {
    const Folder folder("back_generic");
    folder.image("Robot_BaseColor.png", { 10, 20, 30 });
    folder.image("Robot_Metallic.png", { 40 });
    folder.image("Robot_Roughness.png", { 51 });
    folder.image("Robot_Normal.png", { 100, 140, 250 });
    folder.image("Robot_Opacity.png", { 90 });
    folder.image("Robot_Transmission.png", { 91 });
    roundTrip(folder, preset("generic"));
}

BOOST_AUTO_TEST_CASE(a_set_is_repacked_by_another_preset_test) {
    const Folder folder("repacked");
    folder.image("Robot_BaseColor.png", { 10, 20, 30 });
    folder.image("Robot_Metallic.png", { 40 });
    folder.image("Robot_Gloss.png", { 55 });
    folder.image("Robot_Normal_DirectX.png", { 100, 140, 250 });
    folder.image("Robot_Opacity.png", { 90 });
    Material material = Material::make("Robot");
    BOOST_REQUIRE(textures::apply(read(folder.path(), preset("generic")), &material).has_value());
    const Folder out("packed");
    BOOST_TEST(write(material, preset("gltf"), out.path() / "new").files.size() == 3U);
    BOOST_TEST(Folder::pixel(out.path() / "new" / "Out_baseColor.png") == (Pixel { 10, 20, 30, 90 }), boost::test_tools::per_element());
    // no occlusion is known, and the roughness is one minus the gloss
    BOOST_TEST(Folder::pixel(out.path() / "new" / "Out_occlusionRoughnessMetallic.png") == (Pixel { 255, 200, 40 }), boost::test_tools::per_element());
    // the green of a DirectX normal map is turned over for a preset of OpenGL's
    BOOST_TEST(Folder::pixel(out.path() / "new" / "Out_normal.png") == (Pixel { 100, 115, 250 }), boost::test_tools::per_element());
}

BOOST_AUTO_TEST_CASE(a_packed_image_takes_constants_and_defaults_test) {
    const Folder folder("constants");
    folder.image("rough.png", { 51 });
    folder.image("alpha.png", { 90 });
    Material material = Material::make("Robot");
    std::map<std::string, Input>& inputs = Folder::surface(&material).inputs;
    inputs["specular_roughness"] = Texture { .file = (folder.path() / "rough.png").string() };
    inputs["base_metalness"] = Constant { .type = Type::Float, .value = 1.0F };
    inputs["geometry_opacity"] = Texture { .file = (folder.path() / "alpha.png").string() };
    inputs["base_color"] = Constant { .type = Type::Color3, .value = glm::vec3(0.0F, 1.0F, 0.0F), .colourSpace = "lin_rec709_scene" };
    inputs["coat_weight"] = Constant { .type = Type::Float, .value = 0.5F };
    inputs["fuzz_color"] = v3d::material::Attribute { .name = "fuzz" };
    const Folder out("constants_out");
    const Written written = write(material, preset("gltf"), out.path());
    BOOST_TEST(Folder::pixel(out.path() / "Out_occlusionRoughnessMetallic.png") == (Pixel { 255, 51, 255 }), boost::test_tools::per_element());
    BOOST_TEST(Folder::pixel(out.path() / "Out_baseColor.png") == (Pixel { 0, 255, 0, 90 }), boost::test_tools::per_element());
    BOOST_TEST(written.notes.size() == 2U);
    BOOST_TEST(Folder::noted(written.notes, { "coat_weight", "a constant" }));
    BOOST_TEST(Folder::noted(written.notes, { "fuzz_color", "fed by no texture" }));
}

BOOST_AUTO_TEST_CASE(a_colour_is_converted_into_the_presets_space_test) {
    const Folder folder("converted");
    folder.image("paint.png", { 255, 128, 0 });
    Material material = Material::make("Robot");
    Folder::surface(&material).inputs["base_color"] = Texture { .file = (folder.path() / "paint.png").string(), .colourSpace = "srgb_rec709_scene" };
    Preset linear = preset("generic");
    linear.type = "exr";
    linear.images[0].channels[0].colourSpace = "lin_rec709_scene";
    const Folder out("converted_out");
    BOOST_TEST(write(material, linear, out.path()).files.size() == 1U);
    const auto picture = v3d::image::production::read((out.path() / "Out_BaseColor.exr").string());
    BOOST_REQUIRE(picture.has_value());
    BOOST_TEST(picture->header.colourSpace == "lin_rec709_scene");
    BOOST_REQUIRE((picture->image->channelType() == v3d::image::Image::ChannelType::Half));
    const std::span<const std::uint16_t> values = picture->image->values<std::uint16_t>();
    BOOST_TEST(glm::unpackHalf1x16(values[0]) == 1.0F, boost::test_tools::tolerance(0.002F));
    // sRGB's curve at 128 of 255
    BOOST_TEST(glm::unpackHalf1x16(values[1]) == 0.2158F, boost::test_tools::tolerance(0.005F));
    BOOST_TEST(std::abs(glm::unpackHalf1x16(values[2])) < 0.001F);
}

// a set written as exr reads back in the space it was written in, by the built-in configuration and
// by a studio's whose rule names another space than the preset
BOOST_AUTO_TEST_CASE(an_exr_set_comes_back_in_the_space_it_is_written_in_test) {
    const Folder folder("exr");
    folder.image("paint.png", { 255, 128, 0 });
    Material material = Material::make("Robot");
    Folder::surface(&material).inputs["base_color"] = Texture { .file = (folder.path() / "paint.png").string(), .colourSpace = "srgb_rec709_scene" };
    Preset linear = preset("generic");
    linear.type = "exr";
    linear.images[0].channels[0].colourSpace = "lin_rec709_scene";
    const v3d::colour::Config studio = folder.studio();
    const auto comesBack = [&](const std::string& set, const v3d::colour::Config& colours, const std::string& space) {
        const Folder out("exr_out");
        const std::expected<Written, v3d::type::Failure> written = textures::write(material, linear, { .directory = out.path(), .set = set }, colours);
        BOOST_REQUIRE_MESSAGE(written.has_value(), (written ? std::string() : written.error().reason));
        const std::expected<Found, v3d::type::Failure> found = textures::find(out.path(), { linear }, colours);
        BOOST_REQUIRE(found.has_value());
        BOOST_REQUIRE(found->sets.size() == 1U);
        BOOST_TEST(Folder::texture(found->sets[0].inputs, "base_color").colourSpace == space);
        const auto picture = v3d::image::production::read(written->files.front().string());
        BOOST_REQUIRE(picture.has_value());
        const std::span<const std::uint16_t> values = picture->image->values<std::uint16_t>();
        return std::vector<float> { glm::unpackHalf1x16(values[0]), glm::unpackHalf1x16(values[1]), glm::unpackHalf1x16(values[2]) };
    };
    const std::vector<float> stated = comesBack("Out_acescg", v3d::colour::Config(), "lin_rec709_scene");
    const std::vector<float> unruled = comesBack("Out", studio, "lin_rec709_scene");
    const std::vector<float> ruled = comesBack("Out_acescg", studio, "ACEScg");
    BOOST_TEST(stated[0] == 1.0F, boost::test_tools::tolerance(0.002F));
    BOOST_TEST(unruled[1] == stated[1], boost::test_tools::tolerance(0.002F));
    // the same colour in ACEScg: the red row of Rec. 709's matrix into AP1 gives 0.6131 of the red
    // and 0.3395 of the green, which is 0.2158
    BOOST_TEST(ruled[0] == 0.6864F, boost::test_tools::tolerance(0.005F));
}

BOOST_AUTO_TEST_CASE(what_cannot_be_written_is_refused_and_writes_nothing_test) {
    const Folder folder("refused");
    folder.image("rough.png", { 51 }, { 2U, 2U });
    folder.image("metal.png", { 40 }, { 4U, 2U });
    folder.image("paint.png", { 1, 2, 3 });
    const Folder out("refused_out");
    const auto refused = [&out](const Material& material) {
        const std::expected<Written, v3d::type::Failure> written =
            textures::write(material, preset("gltf"), { .directory = out.path(), .set = "Out" }, v3d::colour::Config());
        return written ? std::string() : written.error().reason;
    };
    Material material = Material::make("Robot");
    BOOST_TEST(refused(material) == "no texture of the material Robot feeds an image of the preset gltf");
    std::map<std::string, Input>& inputs = Folder::surface(&material).inputs;
    inputs["base_color"] = Texture { .file = (folder.path() / "paint.png").string() };
    inputs["specular_roughness"] = Texture { .file = (folder.path() / "rough.png").string() };
    inputs["base_metalness"] = Texture { .file = (folder.path() / "metal.png").string() };
    BOOST_TEST(refused(material).contains("base_metalness is 4 by 2, and specular_roughness is 2 by 2"));
    inputs["base_metalness"] = Texture { .file = (folder.path() / "missing.<UDIM>.png").string() };
    BOOST_TEST(refused(material).contains("has no tiles"));
    material.surface.reset();
    BOOST_TEST(refused(material).contains("is not OpenPBR Surface"));
    BOOST_TEST(boost::filesystem::is_empty(out.path()));
}

BOOST_AUTO_TEST_CASE(a_textures_placement_and_its_missing_tile_are_noted_test) {
    const Folder folder("noted");
    folder.image("rough.1001.png", { 51 });
    folder.image("rough.1002.png", { 52 });
    folder.image("metal.1001.png", { 40 });
    folder.image("alpha.png", { 90 });
    Material material = Material::make("Robot");
    std::map<std::string, Input>& inputs = Folder::surface(&material).inputs;
    inputs["specular_roughness"] = Texture { .file = (folder.path() / "rough.<UDIM>.png").string(), .uvScale = glm::vec2(2.0F) };
    inputs["base_metalness"] = Texture { .file = (folder.path() / "metal.<UDIM>.png").string() };
    const Folder out("noted_out");
    const Written written = write(material, preset("gltf"), out.path());
    BOOST_TEST(written.files.size() == 2U);
    BOOST_TEST(Folder::pixel(out.path() / "Out_occlusionRoughnessMetallic.1002.png") == (Pixel { 255, 52, 0 }), boost::test_tools::per_element());
    BOOST_TEST(written.notes.size() == 2U);
    BOOST_TEST(Folder::noted(written.notes, { "base_metalness has no tile 1002" }));
    BOOST_TEST(Folder::noted(written.notes, { "specular_roughness is placed on the surface" }));
}

};  // namespace
