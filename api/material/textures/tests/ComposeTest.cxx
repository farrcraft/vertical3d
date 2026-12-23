/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/asset/Writer.h>
#include <api/colour/Config.h>
#include <api/image/production/Read.h>
#include <api/material/Composition.h>
#include <api/material/Constant.h>
#include <api/material/Input.h>
#include <api/material/Texture.h>
#include <api/material/Type.h>
#include <api/material/textures/Compose.h>
#include <api/type/Failure.h>

#include <cmath>
#include <expected>
#include <stdexcept>
#include <string>
#include <vector>

#include "Folder.h"

#include <boost/filesystem/path.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace {

namespace textures = v3d::material::textures;
using textures::test::Folder;
using v3d::material::Composition;
using v3d::material::Constant;
using v3d::material::Input;
using v3d::material::Texture;
using v3d::material::Type;
using Pixel = std::vector<int>;

const char* const SRGB = "srgb_rec709_scene";
const char* const LINEAR = "lin_rec709_scene";

Texture named(const Folder& folder, const std::string& file, const char* space) {
    Texture texture;
    texture.file = (folder.path() / file).generic_string();
    texture.colourSpace = space;
    return texture;
}

Input channel(const Folder& folder, const std::string& file, Texture::Channel read) {
    Texture texture = named(folder, file, "data");
    texture.channel = read;
    return texture;
}

/** The first pixel of the image a composition makes. **/
Pixel made(const Folder& folder, const Composition& composition) {
    const std::expected<std::string, v3d::type::Failure> bytes = textures::compose(composition, v3d::colour::Config());
    if (!bytes) {
        throw std::runtime_error(bytes.error().reason);
    }
    const boost::filesystem::path file = folder.path() / "made.png";
    if (!v3d::asset::writeFile(file, *bytes)) {
        throw std::runtime_error("the image made cannot be written");
    }
    return Folder::pixel(file);
}

BOOST_AUTO_TEST_CASE(channels_are_packed_from_textures_and_numbers_test) {
    const Folder folder("composed_channels");
    folder.image("metal.png", { 40 });
    folder.image("rough.png", { 10, 51, 90 });
    Composition composition;
    composition.channels[Texture::Channel::Blue] = channel(folder, "metal.png", Texture::Channel::All);
    composition.channels[Texture::Channel::Green] = channel(folder, "rough.png", Texture::Channel::Green);
    BOOST_TEST((made(folder, composition) == Pixel { 255, 51, 40 }));

    composition.channels[Texture::Channel::Red] = Constant { .type = Type::Float, .value = 0.2F, .colourSpace = {} };
    composition.channels[Texture::Channel::Alpha] = channel(folder, "rough.png", Texture::Channel::Blue);
    BOOST_TEST((made(folder, composition) == Pixel { 51, 51, 40, 90 }));
}

BOOST_AUTO_TEST_CASE(a_colour_is_scaled_and_converted_test) {
    const Folder folder("composed_colour");
    folder.image("colour.png", { 255, 0, 51 });
    Composition composition { .colour = named(folder, "colour.png", LINEAR), .colourSpace = SRGB };
    // 0.2 in linear light is 0.4845 in sRGB
    BOOST_TEST((made(folder, composition) == Pixel { 255, 0, 124 }));

    composition.colour = named(folder, "colour.png", SRGB);
    composition.colour->scale = glm::vec4(0.2F, 1.0F, 1.0F, 1.0F);
    composition.colour->bias = glm::vec4(0.0F, 0.2F, 0.0F, 0.0F);
    BOOST_TEST((made(folder, composition) == Pixel { 124, 124, 51 }));
}

BOOST_AUTO_TEST_CASE(a_normal_map_is_turned_and_scaled_test) {
    const Folder folder("composed_normal");
    folder.image("bumps.png", { 255, 51, 255 });
    Composition composition { .colour = named(folder, "bumps.png", "data"), .normal = true, .colourSpace = "data" };
    composition.colour->green = Texture::Green::Down;
    composition.colour->normalScale = 0.5F;
    BOOST_TEST((made(folder, composition) == Pixel { 191, 166, 255 }));
}

/** An image is as large as its largest texture, whatever order they come in. **/
BOOST_AUTO_TEST_CASE(textures_of_two_sizes_are_one_image_test) {
    const Folder folder("composed_sizes");
    folder.image("small.png", { 40 });
    folder.image("large.png", { 90 }, { 8U, 4U });
    Composition composition;
    composition.channels[Texture::Channel::Red] = channel(folder, "small.png", Texture::Channel::All);
    composition.channels[Texture::Channel::Green] = channel(folder, "large.png", Texture::Channel::All);
    BOOST_TEST((made(folder, composition) == Pixel { 40, 90, 255 }));
    const auto header = v3d::image::production::readHeader((folder.path() / "made.png").string());
    BOOST_REQUIRE(header.has_value());
    BOOST_TEST(header->size.x == 8U);
    BOOST_TEST(header->size.y == 4U);
}

BOOST_AUTO_TEST_CASE(what_cannot_be_composed_says_why_test) {
    const Folder folder("composed_none");
    BOOST_TEST(!textures::compose({}, v3d::colour::Config()).has_value());
    const Composition missing { .colour = named(folder, "missing.png", SRGB), .colourSpace = SRGB };
    BOOST_TEST(!textures::compose(missing, v3d::colour::Config()).has_value());
    folder.image("colour.png", { 1, 2, 3 });
    const Composition unknown { .colour = named(folder, "colour.png", "no such space"), .colourSpace = SRGB };
    BOOST_TEST(!textures::compose(unknown, v3d::colour::Config()).has_value());
}

BOOST_AUTO_TEST_CASE(a_constant_is_converted_to_rec709_test) {
    const v3d::colour::Config colours;
    const auto same = textures::toRec709(glm::vec3(0.1F, 0.2F, 0.3F), LINEAR, colours);
    BOOST_REQUIRE(same.has_value());
    BOOST_TEST((*same == glm::vec3(0.1F, 0.2F, 0.3F)));
    // white is white in every space, and an ACEScg red is outside Rec. 709
    const auto white = textures::toRec709(glm::vec3(1.0F), "", colours);
    const auto red = textures::toRec709(glm::vec3(1.0F, 0.0F, 0.0F), "lin_ap1_scene", colours);
    BOOST_REQUIRE((white.has_value() && red.has_value()));
    BOOST_TEST(std::abs(white->y - 1.0F) < 0.001F);
    BOOST_TEST(red->x > 1.5F);
    BOOST_TEST(!textures::toRec709(glm::vec3(1.0F), "no such space", colours).has_value());
}

};  // namespace
