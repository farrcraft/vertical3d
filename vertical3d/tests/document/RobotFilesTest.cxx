/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/Triangulation.h>
#include <api/image/Factory.h>
#include <api/image/Image.h>
#include <api/interchange/gltf/Gltf.h>
#include <api/interchange/Image.h>
#include <api/interchange/Imported.h>
#include <api/log/Logger.h>
#include <api/material/Constant.h>
#include <api/material/Input.h>
#include <api/material/Material.h>
#include <api/material/OpenPbr.h>
#include <api/material/tests/Required.h>
#include <api/material/Texture.h>
#include <moya/libmoya/Executable.h>
#include <moya/libmoya/material/Library.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/tests/support/Headless.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include <boost/filesystem/path.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/geometric.hpp>
#include <glm/vec3.hpp>

namespace {

using v3d::image::Image;
using v3d::material::Material;
using v3d::material::Texture;
using v3d::material::test::required;

/** The input each map of the robot's texture set feeds, and how many channels the input reads. **/
constexpr std::array<std::pair<std::string_view, std::size_t>, 5> MAPS{ { { "base_color", 3 }, { "base_metalness", 1 }, { "emission_color", 3 },
{ "geometry_normal", 3 }, { "specular_roughness", 1 } } };

/** The channels an input reads of an image, pixel by pixel. **/
std::vector<std::uint8_t> readBy(const Image& image, Texture::Channel channel, std::size_t width) {
    const std::span<const std::uint8_t> values = image.values<std::uint8_t>();
    BOOST_REQUIRE(!values.empty());
    const std::size_t held = image.bpp() / 8U;
    const std::size_t first = channel == Texture::Channel::All ? 0U : static_cast<std::size_t>(channel) - 1U;
    BOOST_REQUIRE_LE(first + width, held);
    std::vector<std::uint8_t> read;
    read.reserve(values.size() / held * width);
    for (std::size_t pixel = 0; pixel < values.size(); pixel += held) {
        for (std::size_t each = first; each < first + width; each++) {
            read.push_back(values[pixel + each]);
        }
    }
    return read;
}

/** The image a map of the robot's texture set is. **/
boost::shared_ptr<Image> mapOf(const std::string& input) {
    v3d::image::Factory factory;
    const boost::shared_ptr<Image> map = factory.read("data/scripts/examples/robot/Robot_" + input + ".png").value_or(nullptr);
    BOOST_REQUIRE_MESSAGE(map, "the set has no " << input);
    return map;
}

/**
 * Check that a texture feeds an input what the map of the robot's set does: the same texels, read
 * in the same way.
 *
 * @param image the image the texture names
 **/
void checkMap(const std::string& input, const Texture& texture, const boost::shared_ptr<Image>& image) {
    BOOST_REQUIRE(image);
    const boost::shared_ptr<Image> map = mapOf(input);
    BOOST_CHECK_EQUAL(image->width(), map->width());
    BOOST_CHECK_EQUAL(image->height(), map->height());
    const auto fed = std::ranges::find(MAPS, std::string_view(input), &std::pair<std::string_view, std::size_t>::first);
    BOOST_REQUIRE(fed != MAPS.end());
    const std::size_t width = fed->second;
    BOOST_CHECK(readBy(*image, texture.channel, width) == readBy(*map, Texture::Channel::All, width));

    // the rest of a texture is as it is when only its file is set
    Texture plain;
    plain.file = texture.file;
    plain.channel = texture.channel;
    plain.colourSpace = texture.colourSpace;
    plain.uvs = texture.uvs;
    BOOST_CHECK(texture == plain);
    if (input.ends_with("_color")) {
        BOOST_CHECK_EQUAL(texture.colourSpace, "srgb_rec709_scene");
    }
}

/** How much of a mesh's area wears each material, by the material's name. **/
std::map<std::string, float> areas(const v3d::editor::scene::Scene& scene, const std::string& name) {
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> item = v3d::editor::scene::item::as<v3d::editor::scene::item::Mesh>(scene.named(name));
    BOOST_REQUIRE_MESSAGE(item, name);
    const v3d::brep::BRep& mesh = *item->geometry();
    std::map<std::string, float> worn;
    for (v3d::brep::Index face = 0; face < mesh.faceCount(); face++) {
        const boost::shared_ptr<const Material> material = scene.material(item->worn(face));
        for (const std::array<v3d::brep::Index, 3>& triangle : v3d::brep::triangulateFace(mesh, face)) {
            const glm::vec3 first = mesh.vertex(triangle[0])->point();
            worn[material ? material->name : std::string()] +=
                glm::length(glm::cross(mesh.vertex(triangle[1])->point() - first, mesh.vertex(triangle[2])->point() - first)) / 2.0F;
        }
    }
    return worn;
}

/** Check that a constant is another, as near as a file holds its numbers. **/
void checkConstant(const v3d::material::Constant& was, const v3d::material::Constant& is) {
    BOOST_REQUIRE_EQUAL(was.value.index(), is.value.index());
    if (const float* const number = std::get_if<float>(&was.value)) {
        BOOST_CHECK_SMALL(*number - std::get<float>(is.value), 1.0e-4F);
    } else if (const glm::vec3* const colour = std::get_if<glm::vec3>(&was.value)) {
        BOOST_CHECK_SMALL(glm::distance(*colour, std::get<glm::vec3>(is.value)), 1.0e-4F);
    } else {
        BOOST_CHECK(was == is);
    }
}

BOOST_AUTO_TEST_SUITE(robot_files_test)

/**
 * The robot's glTF export holds every map of its texture set. The metalness and the roughness are
 * packed in one image, and each is read from its own channel.
 **/
BOOST_AUTO_TEST_CASE(the_robots_gltf_export_holds_every_map) {
    const v3d::interchange::Read read = v3d::interchange::gltf::read(V3D_DIORAMA_ROBOT, v3d::moya::runtimeDirectory() / v3d::moya::material::Library::kDirectory);
    BOOST_REQUIRE(read.has_value());
    const auto robot = std::ranges::find(read->scene.materials, std::string("Robot"), &Material::name);
    BOOST_REQUIRE(robot != read->scene.materials.end());
    const auto& inputs = required(robot->surface).inputs;
    for (const auto& map : MAPS) {
        const std::string input(map.first);
        BOOST_TEST_CONTEXT(input) {
            BOOST_REQUIRE(inputs.contains(input));
            const Texture* const texture = std::get_if<Texture>(&inputs.at(input));
            BOOST_REQUIRE(texture != nullptr);
            const auto held = std::ranges::find(read->scene.images, texture->file, &v3d::interchange::Image::name);
            BOOST_REQUIRE(held != read->scene.images.end());
            v3d::image::Factory factory;
            checkMap(input, *texture,
                factory.read(reinterpret_cast<const unsigned char*>(held->bytes.data()), held->bytes.size(), "png").value_or(nullptr));
        }
    }
}

/**
 * Blender imports the robot's glTF and USD exports and exports each again, and the editor reads
 * back every material on the faces that wore it. Each input keeps its value or its map, and a
 * reader leaves out an input that is at its default.
 **/
BOOST_AUTO_TEST_CASE(the_robot_keeps_its_materials_through_blender) {
    const v3d::editor::headless::Scratch scratch("robot_materials");
    const v3d::editor::headless::Ran ran = v3d::editor::headless::robotIn(scratch.project());
    BOOST_REQUIRE_MESSAGE(ran.succeeded, ran.printed);
    const boost::shared_ptr<v3d::editor::scene::Scene> ours = v3d::editor::headless::saved(scratch.project())->scene();

    for (const char* const file : { "blender_robot.glb", "blender_robot.usda" }) {
        BOOST_TEST_CONTEXT(file) {
            v3d::editor::document::Document read(boost::make_shared<v3d::log::Logger>(), scratch.project() / file);
            BOOST_REQUIRE(read.importScene(boost::filesystem::path("fixtures") / file).has_value());
            const v3d::editor::scene::Scene& theirs = *read.scene();
            BOOST_CHECK_EQUAL(theirs.materials().size(), ours->materials().size());
            for (const boost::shared_ptr<const Material>& material : ours->materials()) {
                BOOST_TEST_CONTEXT(material->name) {
                    const boost::shared_ptr<const Material> back = theirs.materialNamed(material->name);
                    BOOST_REQUIRE(back);
                    const auto& inputs = required(back->surface).inputs;
                    for (const auto& [input, was] : required(material->surface).inputs) {
                        BOOST_TEST_CONTEXT(input) {
                            const auto held = inputs.find(input);
                            if (held == inputs.end()) {
                                BOOST_REQUIRE(std::holds_alternative<v3d::material::Constant>(was));
                                v3d::material::Constant unset;
                                unset.value = v3d::material::openPbrInput(input)->value;
                                checkConstant(std::get<v3d::material::Constant>(was), unset);
                                continue;
                            }
                            const v3d::material::Input& is = held->second;
                            BOOST_REQUIRE_EQUAL(was.index(), is.index());
                            if (std::holds_alternative<Texture>(was)) {
                                const Texture& texture = std::get<Texture>(is);
                                v3d::image::Factory factory;
                                checkMap(input, texture, factory.read(texture.file).value_or(nullptr));
                            } else if (const auto* const constant = std::get_if<v3d::material::Constant>(&was)) {
                                checkConstant(*constant, std::get<v3d::material::Constant>(is));
                            }
                        }
                    }
                }
            }
            for (const char* const part : { "Body", "Head", "Antenna", "Tip", "ArmLeft", "ArmRight" }) {
                BOOST_TEST_CONTEXT(part) {
                    const std::map<std::string, float> was = areas(*ours, part);
                    const std::map<std::string, float> is = areas(theirs, part);
                    BOOST_CHECK_EQUAL(was.size(), is.size());
                    for (const auto& [name, area] : was) {
                        BOOST_REQUIRE_MESSAGE(is.contains(name), "nothing wears " << name);
                        BOOST_CHECK_SMALL(is.at(name) - area, 1.0e-3F);
                    }
                }
            }
        }
    }
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
