/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Curve.h>
#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/Triangulation.h>
#include <api/image/Factory.h>
#include <api/image/Image.h>
#include <api/interchange/gltf/Gltf.h>
#include <api/interchange/Image.h>
#include <api/interchange/Imported.h>
#include <api/interchange/Mesh.h>
#include <api/interchange/mesh/Target.h>
#include <api/interchange/Node.h>
#include <api/interchange/Scene.h>
#include <api/interchange/usd/Usd.h>
#include <api/interchange/WeightKeys.h>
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
#include <vertical3d/src/scene/deform/Stack.h>
#include <vertical3d/src/scene/exchange/Deformation.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/tests/support/Exports.h>
#include <vertical3d/tests/support/Headless.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <limits>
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
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> item = v3d::editor::headless::onlyMesh(scene, name);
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

/** The furthest any point of one list is from the nearest point of the other, taken both ways. **/
float apart(const std::vector<glm::vec3>& one, const std::vector<glm::vec3>& other) {
    float most = 0.0F;
    for (const auto& [from, to] : { std::pair(&one, &other), std::pair(&other, &one) }) {
        for (const glm::vec3& point : *from) {
            float least = std::numeric_limits<float>::max();
            for (const glm::vec3& place : *to) {
                least = std::min(least, glm::distance(point, place));
            }
            most = std::max(most, least);
        }
    }
    return most;
}

/** The place in a file's nodes of the one that holds a mesh of the robot's. **/
std::size_t nodeOf(const v3d::interchange::Scene& scene, const std::string& name) {
    const auto found = std::ranges::find(scene.nodes, name, &v3d::interchange::Node::name);
    BOOST_REQUIRE_MESSAGE(found != scene.nodes.end() && found->mesh, name);
    return static_cast<std::size_t>(std::distance(scene.nodes.begin(), found));
}

BOOST_AUTO_TEST_SUITE(robot_files_test)

/**
 * Each export of the robot plays every frame as the editor shows it. The face is a blend shape
 * under its own name, with the weight its curve has. The lattice's bend of the antenna and its
 * tip is fitted targets in glTF, within the reach an export allows a point, and exact points at
 * each frame in USD.
 **/
BOOST_AUTO_TEST_CASE(the_robots_exports_play_its_antenna_and_its_face) {
    constexpr float EXACT = 1e-5F;
    const v3d::editor::headless::Scratch scratch("robot_motion");
    const v3d::editor::headless::Ran ran = v3d::editor::headless::robotIn(scratch.project());
    BOOST_REQUIRE_MESSAGE(ran.succeeded, ran.printed);
    const boost::shared_ptr<v3d::editor::scene::Scene> ours = v3d::editor::headless::saved(scratch.project())->scene();
    const auto mesh = [&ours](const char* name) {
        const boost::shared_ptr<v3d::editor::scene::item::Mesh> found = v3d::editor::scene::item::as<v3d::editor::scene::item::Mesh>(ours->named(name));
        BOOST_REQUIRE_MESSAGE(found, name);
        return found;
    };
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> face = mesh("Head");
    BOOST_REQUIRE_EQUAL(face->deformers().deformers().size(), 1U);
    const v3d::animation::Curve weight =
        ours->curves(face->id()).at(v3d::editor::scene::deform::Stack::path(face->deformers().deformers().front().id, "weight"));

    const auto check = [&](const v3d::interchange::Read& read, bool fitted) {
        BOOST_REQUIRE_MESSAGE(read, (read ? std::string() : read.error().describe()));
        const v3d::interchange::Scene& file = read->scene;
        const std::size_t head = nodeOf(file, "Head");
        const auto& targets = file.meshes[file.nodes[head].mesh.value()].targets;
        BOOST_REQUIRE_EQUAL(targets.size(), 1U);
        BOOST_CHECK_EQUAL(targets.front().name, "Squint");
        const auto keys = std::ranges::find(file.weightKeys, head, &v3d::interchange::WeightKeys::node);
        BOOST_REQUIRE(keys != file.weightKeys.end());
        for (const char* const name : { "Antenna", "Tip" }) {
            const v3d::interchange::Mesh& baked = file.meshes[file.nodes[nodeOf(file, name)].mesh.value()];
            BOOST_CHECK_EQUAL(baked.targets.empty(), !fitted);
            BOOST_CHECK(std::ranges::all_of(baked.targets, [](const v3d::interchange::mesh::Target& target) { return target.name.starts_with("baked"); }));
            BOOST_CHECK_EQUAL(baked.pointKeys.size(), fitted ? 0U : 49U);
        }
        for (int frame = 1; frame <= 49; frame++) {
            BOOST_TEST_CONTEXT("frame " << frame) {
                const float time = static_cast<float>(frame) / 24.0F;
                BOOST_CHECK_SMALL(v3d::interchange::sample(*keys, time).at(0) - weight.sample(static_cast<float>(frame)), 1e-3F);
                const v3d::editor::scene::evaluation::Evaluation shown = ours->evaluate(static_cast<float>(frame));
                for (const char* const name : { "Head", "Antenna", "Tip" }) {
                    const boost::shared_ptr<v3d::editor::scene::item::Mesh> item = mesh(name);
                    const boost::shared_ptr<const v3d::brep::BRep> shape = shown.shape(*item).geometry;
                    std::vector<glm::vec3> points;
                    glm::vec3 least(std::numeric_limits<float>::max());
                    glm::vec3 most(std::numeric_limits<float>::lowest());
                    for (v3d::brep::Index vertex = 0; vertex < shape->vertexCount(); vertex++) {
                        points.push_back(shape->vertex(vertex)->point());
                        least = glm::min(least, item->geometry()->vertex(vertex)->point());
                        most = glm::max(most, item->geometry()->vertex(vertex)->point());
                    }
                    const bool near = fitted && item != face;
                    const float reach = near ? glm::distance(least, most) * v3d::editor::scene::exchange::Deformation::POINT : 0.0F;
                    const float off = apart(v3d::editor::exports::play(file, { .node = nodeOf(file, name), .time = time }).first, points);
                    BOOST_CHECK_MESSAGE(off <= reach + EXACT, name << " is " << off << " off, and may be " << reach);
                }
            }
        }
    };
    check(v3d::interchange::gltf::read((scratch.project() / "robot.glb").string(), v3d::moya::runtimeDirectory() / v3d::moya::material::Library::kDirectory), true);
    check(v3d::interchange::usd::read((scratch.project() / "robot.usda").string(), v3d::moya::runtimeDirectory() / v3d::moya::material::Library::kDirectory), false);
}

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
