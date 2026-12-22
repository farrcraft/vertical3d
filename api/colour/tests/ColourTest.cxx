/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/colour/Chromaticities.h>
#include <api/colour/Config.h>
#include <api/colour/Inputs.h>
#include <api/colour/Transform.h>
#include <api/type/Failure.h>
#include <OpenColorIO/OpenColorIO.h>

#include <algorithm>
#include <cstddef>
#include <expected>
#include <fstream>
#include <string>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/test/unit_test.hpp>

#include <glm/geometric.hpp>
#include <glm/vec3.hpp>

namespace {

namespace colour = v3d::colour;
namespace ocio = OCIO_NAMESPACE;

/** The display and view an 8-bit picture is shown through by default. **/
constexpr const char * kSrgb = "sRGB - Display";
constexpr const char * kSdr = "ACES 2.0 - SDR 100 nits (Rec.709)";

/** Colours from a mid grey to a bright one outside the unit cube. **/
constexpr glm::vec3 kColours[] = { { 0.18F, 0.18F, 0.18F }, { 1.0F, 0.0F, 0.0F }, { 0.05F, 0.4F, 0.9F }, { 4.0F, 2.5F, 0.3F } };

/** A colour through one of OpenColorIO's own processors for the built-in configuration. **/
glm::vec3 throughOcio(const ocio::ConstProcessorRcPtr & processor, const glm::vec3 & rgb) {
    float pixel[3] = { rgb.r, rgb.g, rgb.b };
    processor->getDefaultCPUProcessor()->applyRGB(pixel);
    return { pixel[0], pixel[1], pixel[2] };
}

ocio::ConstConfigRcPtr builtIn() {
    return ocio::Config::CreateFromFile(std::string(colour::Config::kBuiltIn).c_str());
}

BOOST_AUTO_TEST_CASE(the_built_in_working_space_is_acescg_test) {
    const colour::Config config;
    BOOST_TEST(config.name() == "cg-config-v4.0.0_aces-v2.0_ocio-v2.5");
    BOOST_TEST(config.workingSpace() == "ACEScg");
    BOOST_TEST(config.workingInteropId() == "lin_ap1_scene");
    BOOST_TEST(config.defaultDisplay() == kSrgb);
    BOOST_TEST(config.defaultView(kSrgb) == kSdr);
}

// ACEScg is the built-in working space, so its display transform is OpenColorIO's own
// from ACEScg to the display and view
BOOST_AUTO_TEST_CASE(a_working_space_value_through_the_srgb_view_is_opencolorios_answer_test) {
    const colour::Transform display = colour::Config().display(kSrgb, kSdr).value();
    const ocio::ConstConfigRcPtr config = builtIn();
    const ocio::ConstProcessorRcPtr own = config->getProcessor("ACEScg", kSrgb, kSdr, ocio::TRANSFORM_DIR_FORWARD);
    for (const glm::vec3 & rgb : kColours) {
        const glm::vec3 ours = display.apply(rgb);
        const glm::vec3 theirs = throughOcio(own, rgb);
        for (int i = 0; i < 3; ++i) {
            BOOST_TEST(ours[i] == theirs[i], boost::test_tools::tolerance(0.00001F));
        }
    }
}

// sRGB's white is D65 and ACEScg's is ACES white, so white adapts to (1, 1, 1). Rec. 709 red is
// ACEScg (0.6131, 0.0701, 0.0206) under Bradford adaptation
BOOST_AUTO_TEST_CASE(an_srgb_input_converts_to_the_configurations_acescg_test) {
    const colour::Config config;
    const colour::Transform srgb = config.input("sRGB Encoded Rec.709 (sRGB)").value();
    const ocio::ConstProcessorRcPtr own = builtIn()->getProcessor("sRGB Encoded Rec.709 (sRGB)", "ACEScg");
    for (const glm::vec3 & rgb : kColours) {
        const glm::vec3 ours = srgb.apply(rgb);
        const glm::vec3 theirs = throughOcio(own, rgb);
        for (int i = 0; i < 3; ++i) {
            BOOST_TEST(ours[i] == theirs[i], boost::test_tools::tolerance(0.00001F));
        }
    }
    const glm::vec3 white = srgb.apply(glm::vec3(1.0F));
    const glm::vec3 red = config.input("Linear Rec.709 (sRGB)").value().apply({ 1.0F, 0.0F, 0.0F });
    for (int i = 0; i < 3; ++i) {
        BOOST_TEST(white[i] == 1.0F, boost::test_tools::tolerance(0.0002F));
    }
    BOOST_TEST(red.r == 0.6131F, boost::test_tools::tolerance(0.001F));
    BOOST_TEST(red.g == 0.0701F, boost::test_tools::tolerance(0.01F));
    BOOST_TEST(red.b == 0.0206F, boost::test_tools::tolerance(0.01F));
}

BOOST_AUTO_TEST_CASE(an_untagged_colour_is_in_the_working_space_test) {
    const colour::Config config;
    for (const glm::vec3 & rgb : kColours) {
        const glm::vec3 untagged = config.input("").value().apply(rgb);
        const glm::vec3 output = config.output().apply(rgb);
        for (int i = 0; i < 3; ++i) {
            BOOST_TEST(untagged[i] == rgb[i], boost::test_tools::tolerance(0.00001F));
            BOOST_TEST(output[i] == rgb[i], boost::test_tools::tolerance(0.00001F));
        }
    }
}

// a configuration whose working space is linear Rec. 709 writes its outputs there, and reads an
// untagged colour from there
BOOST_AUTO_TEST_CASE(another_working_space_converts_outputs_and_inputs_test) {
    const ocio::ConfigRcPtr edited = builtIn()->createEditableCopy();
    edited->setRole(ocio::ROLE_SCENE_LINEAR, "Linear Rec.709 (sRGB)");
    const std::string path = (boost::filesystem::temp_directory_path() / "v3d_colour_rec709.ocio").string();
    {
        std::ofstream file(path);
        edited->serialize(file);
    }
    const colour::Config config = colour::Config::open(path).value();
    BOOST_TEST(config.workingSpace() == "Linear Rec.709 (sRGB)");
    BOOST_TEST(config.workingInteropId() == "lin_rec709_scene");
    const glm::vec3 red = config.input("").value().apply({ 1.0F, 0.0F, 0.0F });
    BOOST_TEST(red.r == 0.6131F, boost::test_tools::tolerance(0.001F));
    const glm::vec3 back = config.output().apply(red);
    BOOST_TEST(back.r == 1.0F, boost::test_tools::tolerance(0.0001F));
    BOOST_TEST(back.g == 0.0F, boost::test_tools::tolerance(0.0001F));

    // a run of pixels converts in place, leaving the floats after the first three
    std::vector<float> pixels = { 0.6131F, 0.0701F, 0.0206F, 7.0F, 0.6131F, 0.0701F, 0.0206F, 8.0F };
    config.output().apply(pixels.data(), 2, 4);
    BOOST_TEST(pixels[0] == back.r, boost::test_tools::tolerance(0.0001F));
    BOOST_TEST(pixels[3] == 7.0F);
    BOOST_TEST(pixels[4] == pixels[0]);
    BOOST_TEST(pixels[7] == 8.0F);
    boost::filesystem::remove(path);
}

// a space, a view or a data space the configuration lacks, and a configuration that cannot be
// read, each give why
BOOST_AUTO_TEST_CASE(refuses_what_the_configuration_lacks_test) {
    const colour::Config config;
    const std::expected<colour::Transform, v3d::type::Failure> space = config.input("No Such Space");
    BOOST_TEST_REQUIRE(!space.has_value());
    BOOST_TEST(space.error().reason.find("the colour space No Such Space cannot be converted") == 0U, space.error().reason);
    const std::expected<colour::Transform, v3d::type::Failure> view = config.display(kSrgb, "No Such View");
    BOOST_TEST_REQUIRE(!view.has_value());
    BOOST_TEST(view.error().reason.find("cannot show the view No Such View") != std::string::npos, view.error().reason);
    const std::expected<bool, v3d::type::Failure> data = config.data("No Such Space");
    BOOST_TEST_REQUIRE(!data.has_value());
    BOOST_TEST(data.error().reason == "the colour configuration has no colour space No Such Space");
    const std::expected<colour::Config, v3d::type::Failure> unread = colour::Config::open("no-such-config.ocio");
    BOOST_TEST_REQUIRE(!unread.has_value());
    BOOST_TEST(unread.error().reason.find("the colour configuration no-such-config.ocio cannot be used") == 0U, unread.error().reason);
}

// a configuration whose working space reaches ACEScg through no interchange role, and which holds
// no space OpenColorIO recognises on its own, is refused when it opens, so every configuration
// that opens converts its working space
BOOST_AUTO_TEST_CASE(a_configuration_with_no_interchange_role_is_refused_test) {
    const ocio::ConfigRcPtr edited = ocio::Config::CreateRaw()->createEditableCopy();
    const ocio::ColorSpaceRcPtr odd = ocio::ColorSpace::Create();
    odd->setName("odd");
    const ocio::MatrixTransformRcPtr scaled = ocio::MatrixTransform::Create();
    const double matrix[16] = { 0.3, 0.0, 0.0, 0.0, 0.0, 2.0, 0.0, 0.0, 0.0, 0.0, 0.7, 0.0, 0.0, 0.0, 0.0, 1.0 };
    scaled->setMatrix(matrix);
    odd->setTransform(scaled, ocio::COLORSPACE_DIR_TO_REFERENCE);
    edited->addColorSpace(odd);
    edited->setRole(ocio::ROLE_SCENE_LINEAR, "odd");
    const std::string path = (boost::filesystem::temp_directory_path() / "v3d_colour_no_interchange.ocio").string();
    {
        std::ofstream file(path);
        edited->serialize(file);
    }
    const std::expected<colour::Config, v3d::type::Failure> opened = colour::Config::open(path);
    boost::filesystem::remove(path);
    BOOST_TEST_REQUIRE(!opened.has_value());
    BOOST_TEST(opened.error().reason.find("cannot be used") != std::string::npos, opened.error().reason);
}

// a colour in a space the configuration lacks is read in the working space, and noted once
BOOST_AUTO_TEST_CASE(a_space_the_configuration_lacks_is_read_in_the_working_space_test) {
    const colour::Config config;
    colour::Inputs inputs(config);
    const glm::vec3 rgb { 0.8F, 0.3F, 0.1F };
    BOOST_TEST(glm::distance(inputs.from("No Such Space").apply(rgb), config.working().apply(rgb)) == 0.0F);
    BOOST_TEST(glm::distance(inputs.from("No Such Space").apply(rgb), config.working().apply(rgb)) == 0.0F);
    BOOST_TEST(glm::distance(inputs.from("Linear Rec.709 (sRGB)").apply(rgb), config.input("Linear Rec.709 (sRGB)").value().apply(rgb)) == 0.0F);
    BOOST_TEST_REQUIRE(inputs.notes().size() == 1U);
    BOOST_TEST(inputs.notes().front().find("No Such Space") != std::string::npos, inputs.notes().front());
    BOOST_TEST(inputs.notes().front().find("so its colours are read in the working space") != std::string::npos, inputs.notes().front());
}

// a space is found by its Color Interop Forum ID, and an ID no space has finds nothing
BOOST_AUTO_TEST_CASE(a_space_is_found_by_its_interop_id_test) {
    const colour::Config config;
    const std::string rec709 = config.spaceOf("lin_rec709_scene");
    BOOST_TEST(!rec709.empty());
    const glm::vec3 rgb { 0.8F, 0.3F, 0.1F };
    BOOST_TEST(glm::distance(config.input(rec709).value().apply(rgb), config.input("Linear Rec.709 (sRGB)").value().apply(rgb)) <= 1.0e-6F);
    BOOST_TEST(config.spaceOf("no_such_space").empty());
}

// every ID the built-in configuration gives a space names it in each conversion, as the space's own
// name does
BOOST_AUTO_TEST_CASE(a_space_named_by_its_interop_id_converts_as_by_its_name_test) {
    const colour::Config config;
    const ocio::ConstConfigRcPtr own = builtIn();
    const glm::vec3 rgb { 0.8F, 0.3F, 0.1F };
    int compared = 0;
    for (int i = 0; i < own->getNumColorSpaces(); ++i) {
        const std::string name = own->getColorSpaceNameByIndex(i);
        const std::string id = own->getColorSpace(name.c_str())->getInteropID();
        if (id.empty()) {
            continue;
        }
        BOOST_TEST_CONTEXT(name << " as " << id) {
            BOOST_TEST(config.spaceOf(id) == name);
            BOOST_TEST(config.data(id).value() == config.data(name).value());
            BOOST_TEST(glm::distance(config.input(id).value().apply(rgb), config.input(name).value().apply(rgb)) == 0.0F);
            BOOST_TEST(glm::distance(config.outputIn(id).value().apply(rgb), config.outputIn(name).value().apply(rgb)) == 0.0F);
        }
        ++compared;
    }
    BOOST_TEST(compared > 0);
}

// a file rule names a file's space by its ID. The default rule, which matches every file, names
// none, and neither does a built-in configuration, however it is opened
BOOST_AUTO_TEST_CASE(a_file_rule_names_a_files_space_test) {
    // OpenColorIO's own rules match every exr
    BOOST_REQUIRE(!builtIn()->filepathOnlyMatchesDefaultRule("maps/wall.exr"));
    BOOST_TEST(colour::Config().ruledSpace("maps/wall.exr").empty());
    BOOST_TEST(colour::Config::open("ocio://default").value().ruledSpace("maps/wall.exr").empty());

    const ocio::ConfigRcPtr edited = builtIn()->createEditableCopy();
    const ocio::FileRulesRcPtr rules = edited->getFileRules()->createEditableCopy();
    rules->insertRule(0, "acescg", "ACEScg", "*_acescg", "exr");
    edited->setFileRules(rules);
    const std::string path = (boost::filesystem::temp_directory_path() / "v3d_colour_rules.ocio").string();
    {
        std::ofstream file(path);
        edited->serialize(file);
    }
    const colour::Config config = colour::Config::open(path).value();
    boost::filesystem::remove(path);
    BOOST_TEST(config.ruledSpace("maps/wall_acescg.exr") == "lin_ap1_scene");
    BOOST_TEST(config.ruledSpace("maps/wall_acescg.png").empty());
    // the same rule in a file is the studio's, and is followed
    BOOST_TEST(config.ruledSpace("maps/wall.exr") == "lin_ap0_scene");
}

// a space whose ID is no name or alias could not be found by the ID, so its configuration is
// refused
BOOST_AUTO_TEST_CASE(a_configuration_with_an_id_that_names_no_space_is_refused_test) {
    const ocio::ConfigRcPtr edited = builtIn()->createEditableCopy();
    const ocio::ColorSpaceRcPtr space = ocio::ColorSpace::Create();
    space->setName("House Linear");
    space->setInteropID("house:lin");
    edited->addColorSpace(space);
    const std::string path = (boost::filesystem::temp_directory_path() / "v3d_colour_unnamed_id.ocio").string();
    {
        std::ofstream file(path);
        edited->serialize(file);
    }
    const std::expected<colour::Config, v3d::type::Failure> opened = colour::Config::open(path);
    boost::filesystem::remove(path);
    BOOST_TEST_REQUIRE(!opened.has_value());
    BOOST_TEST(opened.error().reason.find("house:lin") != std::string::npos, opened.error().reason);
}

// The configuration names each of these spaces by its ID, so a file's chromaticities find a space
BOOST_AUTO_TEST_CASE(chromaticities_name_each_linear_space_within_rounding_test) {
    const colour::Config config;
    for (std::size_t i = 0; i < colour::LINEAR_SPACES; ++i) {
        float xy[4][2] = {};
        std::ranges::copy(&colour::LINEAR_PRIMARIES[i][0][0], &colour::LINEAR_PRIMARIES[i][0][0] + 8, &xy[0][0]);
        BOOST_TEST(colour::linearIdOf(xy) == colour::LINEAR_IDS[i]);
        xy[1][0] += 0.0009F;
        BOOST_TEST(colour::linearIdOf(xy) == colour::LINEAR_IDS[i]);
        xy[1][0] += 0.0003F;
        BOOST_TEST(colour::linearIdOf(xy).empty());
        BOOST_TEST(!config.spaceOf(colour::LINEAR_IDS[i]).empty(), colour::LINEAR_IDS[i]);
    }
    BOOST_TEST(colour::LINEAR_IDS[colour::AP1] == std::string("lin_ap1_scene"));
    BOOST_TEST(colour::LINEAR_IDS[colour::REC709] == std::string("lin_rec709_scene"));
}

};  // namespace
