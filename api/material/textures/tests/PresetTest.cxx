/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/asset/Writer.h>
#include <api/material/Texture.h>
#include <api/material/textures/Preset.h>
#include <api/material/textures/Presets.h>
#include <api/type/Failure.h>

#include <expected>
#include <string>
#include <utility>
#include <vector>

#include "Folder.h"

#include <boost/json.hpp>
#include <boost/test/unit_test.hpp>

namespace {

namespace textures = v3d::material::textures;
using textures::Preset;
using textures::test::Folder;
using v3d::material::Texture;

/** A preset of a studio's own, with DirectX normals and two channels packed into one image. **/
Preset studio() {
    return { .name = "studio",
        .description = "A studio's own",
        .file = "<set>-<image>",
        .tiled = "<set>-<image>-<UDIM>",
        .type = "tif",
        .green = Texture::Green::Down,
        .images = {
            { .name = "colour", .tags = { "col" }, .channels = { { .input = "base_color", .colourSpace = "lin_ap1_scene" } } },
            { .name = "nrm", .channels = { { .input = "geometry_normal" } } },
            { .name = "mix",
                .channels = { { .part = Texture::Channel::Red, .input = "specular_roughness", .inverted = true },
                    { .part = Texture::Channel::Green, .input = "base_metalness" }, { .part = Texture::Channel::Blue, .holds = "a mask" } } },
            { .name = "glow", .channels = { { .input = "emission_color", .colourSpace = "srgb_rec709_scene" } }, .constants = { { "emission_luminance", 2.5F } } },
        } };
}

BOOST_AUTO_TEST_CASE(a_preset_is_read_back_as_it_is_written_test) {
    BOOST_TEST(textures::check(studio()).empty());
    const std::expected<Preset, v3d::type::Failure> read = textures::parsePreset(v3d::asset::serializeDocument(textures::documentOf(studio())));
    BOOST_REQUIRE_MESSAGE(read.has_value(), (read ? std::string() : read.error().reason));
    BOOST_TEST((*read == studio()));
}

BOOST_AUTO_TEST_CASE(each_default_is_sound_and_written_as_it_is_read_test) {
    const textures::Presets presets;
    BOOST_TEST(presets.names() == (std::vector<std::string> { "painter-metal-rough", "painter-openpbr", "gltf", "generic" }), boost::test_tools::per_element());
    for (const Preset& preset : presets.defaults()) {
        BOOST_TEST_CONTEXT(preset.name) {
            BOOST_TEST(textures::check(preset).empty());
            BOOST_TEST((textures::parsePreset(boost::json::serialize(textures::documentOf(preset))) == preset));
        }
    }
}

BOOST_AUTO_TEST_CASE(a_preset_that_is_not_sound_is_refused_with_its_fault_test) {
    const auto faulted = [](auto change) {
        Preset preset = studio();
        change(&preset);
        const std::vector<std::string> faults = textures::check(preset);
        return faults.empty() ? std::string() : faults.front();
    };
    BOOST_TEST(faulted([](Preset* preset) { preset->name.clear(); }) == "it has no name");
    BOOST_TEST(faulted([](Preset* preset) { preset->type = "psd"; }) == "no image is written as psd");
    BOOST_TEST(faulted([](Preset* preset) { preset->images.clear(); }) == "it has no images");
    BOOST_TEST(faulted([](Preset* preset) { preset->images[1].channels[0].input = "bump"; }) == "the image nrm feeds bump, which OpenPBR Surface does not have");
    BOOST_TEST(faulted([](Preset* preset) { preset->images[1].channels[0].input = "geometry_thin_walled"; })
        == "the image nrm feeds geometry_thin_walled, which no image can");
    BOOST_TEST(faulted([](Preset* preset) { preset->images[0].channels[0].colourSpace.clear(); }) == "the image colour states no colour space for base_color");
    BOOST_TEST(faulted([](Preset* preset) { preset->images[1].channels[0].part = Texture::Channel::Red; })
        == "the image nrm feeds geometry_normal from one channel, and it takes three");
    BOOST_TEST(faulted([](Preset* preset) { preset->images[2].channels[1].input = "specular_roughness"; }) == "the image mix feeds specular_roughness from two channels");
    BOOST_TEST(faulted([](Preset* preset) { preset->images[2].channels[1].part = Texture::Channel::Red; }) == "the image mix has two channels in one part");
    BOOST_TEST(faulted([](Preset* preset) { preset->images[3].constants = { { "glow", 1.0F } }; })
        == "the image glow has a constant glow, which is not a number OpenPBR Surface takes");
    BOOST_TEST(faulted([](Preset* preset) { preset->type = "hdr"; })
        == "the image colour holds base_color in lin_ap1_scene, and a file of type hdr is always in lin_rec709_scene");
    // two images that would be written with names that read as one, and a name with no image in it
    BOOST_TEST(faulted([](Preset* preset) { preset->images[1].name = "COL"; }).contains("does not read back as that image"));
    BOOST_TEST(faulted([](Preset* preset) { preset->file = "<set>"; }).contains("Sample.tif, which does not read back"));
}

BOOST_AUTO_TEST_CASE(a_document_that_is_not_a_preset_is_refused_test) {
    const auto refused = [](const std::string& text) {
        const std::expected<Preset, v3d::type::Failure> read = textures::parsePreset(text);
        return read ? std::string() : read.error().reason;
    };
    BOOST_TEST(refused("{").starts_with("it is not JSON"));
    BOOST_TEST(refused("[]") == "it is not a JSON object");
    BOOST_TEST(refused(R"({"version": 1})") == "it is not a texture preset, whose format is v3d-texture-preset");
    boost::json::object document = textures::documentOf(studio());
    document["version"] = 2;
    BOOST_TEST(refused(boost::json::serialize(document)) == "a later version wrote it");
    document["version"] = 1;
    document["normals"] = "up";
    BOOST_TEST(refused(boost::json::serialize(document)) == "normals is opengl or directx, and is up");
    document["normals"] = "opengl";
    // a misspelt member is not passed over
    document["normal"] = "directx";
    BOOST_TEST(refused(boost::json::serialize(document)) == "a preset has no member normal");
}

BOOST_AUTO_TEST_CASE(a_folders_presets_are_added_and_a_broken_one_is_told_of_test) {
    const Folder folder("presets");
    folder.text("a.json", boost::json::serialize(textures::documentOf(studio())));
    folder.text("b.json", "{ broken");
    folder.text("c.json", boost::json::serialize(textures::documentOf(studio())));
    folder.text("notes.txt", "not a preset");
    Preset own = studio();
    own.name = "gltf";
    folder.text("d.json", boost::json::serialize(textures::documentOf(own)));

    textures::Presets presets;
    const std::vector<std::string> faults = presets.add(folder.path());
    BOOST_REQUIRE(faults.size() == 2U);
    BOOST_TEST(faults[0].contains("b.json is left out: it is not JSON"));
    BOOST_TEST(faults[1].contains("c.json is left out: another has the name studio"));
    // one with a default's name takes its place in the turn, and another is used only by name
    BOOST_REQUIRE(presets.defaults().size() == 4U);
    BOOST_TEST((presets.defaults()[2] == own));
    BOOST_REQUIRE(presets.named("studio") != nullptr);
    BOOST_TEST((*presets.named("studio") == studio()));
    BOOST_TEST(presets.named("other") == nullptr);
    BOOST_TEST(presets.add(folder.path() / "missing").empty());
}

};  // namespace
