/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/interchange/gltf/Gltf.h>
#include <api/interchange/MaterialTools.h>
#include <api/interchange/Mesh.h>
#include <api/interchange/mesh/Attribute.h>
#include <api/interchange/Node.h>
#include <api/interchange/Scene.h>
#include <api/interchange/tests/Looks.h>
#include <api/interchange/tests/Shapes.h>
#include <api/interchange/usd/Usd.h>
#include <api/material/Material.h>
#include <api/material/tests/Required.h>
#include <api/material/Texture.h>

#include <algorithm>
#include <cstddef>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/json.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/geometric.hpp>
#include <glm/vec3.hpp>

namespace {

using v3d::interchange::MaterialTools;
using v3d::interchange::Mesh;
using v3d::interchange::Node;
using v3d::interchange::Scene;
using v3d::interchange::mesh::Domain;
using v3d::interchange::test::channel;
using v3d::interchange::test::colour;
using v3d::interchange::test::deforming;
using v3d::interchange::test::holding;
using v3d::interchange::test::image;
using v3d::interchange::test::Inputs;
using v3d::interchange::test::keyed;
using v3d::interchange::test::nodeCalled;
using v3d::interchange::test::number;
using v3d::interchange::test::pointsAt;
using v3d::material::Material;
using v3d::material::test::required;
using Channel = v3d::material::Texture::Channel;

const char* const SRGB = "srgb_rec709_scene";

Material material(const std::string& name, const Inputs& inputs) {
    Material made = Material::make(name);
    required(made.surface).inputs = inputs;
    return made;
}

/** A square of two faces that wear materials by their indices. **/
Mesh square(const std::string& name, std::size_t first, std::size_t second) {
    Mesh mesh;
    mesh.name = name;
    mesh.points = { { 0.0F, 0.0F, 0.0F }, { 1.0F, 0.0F, 0.0F }, { 1.0F, 1.0F, 0.0F }, { 0.0F, 1.0F, 0.0F } };
    mesh.counts = { 3, 3 };
    mesh.indices = { 0, 1, 2, 0, 2, 3 };
    mesh.uvs.push_back({ .name = "uv", .domain = Domain::Point, .values = { { 0.0F, 0.0F }, { 1.0F, 0.0F }, { 1.0F, 1.0F }, { 0.0F, 1.0F } } });
    mesh.slots = { { .name = "first", .material = first } };
    mesh.faceSlots = { 0, 0 };
    if (second != first) {
        mesh.slots.push_back({ .name = "second", .material = second });
        mesh.faceSlots[1] = 1;
    }
    return mesh;
}

/** What Blender imports: plain and mapped materials, on whole meshes and on faces. **/
Scene exported() {
    const auto path = [](const std::string& name) { return boost::filesystem::absolute("data/textures/" + name).generic_string(); };
    Scene scene;
    scene.materials = { material("Paint", { { "base_color", colour(0.8F, 0.1F, 0.05F) }, { "specular_roughness", number(0.4F) } }),
        material("Brass", { { "base_color", colour(0.9F, 0.7F, 0.3F) }, { "base_metalness", number(1.0F) }, { "specular_roughness", number(0.25F) } }),
        material("Coated", { { "base_color", colour(0.2F, 0.3F, 0.4F) }, { "specular_ior", number(1.4F) }, { "coat_weight", number(0.75F) }, { "coat_roughness", number(0.1F) },
            { "geometry_opacity", number(0.5F) } }),
        material("Mapped", { { "base_color", image(path("base.png"), SRGB) }, { "base_metalness", channel(path("packed.png"), Channel::Blue) },
            { "specular_roughness", channel(path("packed.png"), Channel::Green) }, { "geometry_normal", image(path("bumps.png"), "data") },
            { "emission_color", image(path("glow.png"), SRGB) }, { "emission_luminance", number(1.0F) } }) };
    scene.meshes = { square("Pair", 0, 1), square("Clear", 2, 2), square("Tile", 3, 3) };
    for (std::size_t index = 0; index < scene.meshes.size(); index++) {
        Node node;
        node.name = scene.meshes[index].name;
        node.mesh = index;
        scene.nodes.push_back(node);
    }
    return scene;
}

/** Check that a number, or the components of a colour, are those Blender read. **/
void checkRead(const boost::json::object& read, const std::string& input, const std::vector<double>& expected) {
    const boost::json::value& value = read.at(input);
    const boost::json::array components = value.is_array() ? value.as_array() : boost::json::array{ value };
    BOOST_REQUIRE_EQUAL(components.size(), expected.size());
    for (std::size_t at = 0; at < expected.size(); at++) {
        BOOST_CHECK_MESSAGE(components[at].is_number(), input << " is an image");
        BOOST_CHECK_SMALL(components[at].to_number<double>() - expected[at], 0.001);
    }
}

BOOST_AUTO_TEST_SUITE(blender_test)

/**
 * What Blender's importers read from the files the writers write, as read_exports.py recorded it,
 * is what was written: each face's material, and each value and image it holds. The files are
 * written here, for the script to read again when a writer changes.
 **/
BOOST_AUTO_TEST_CASE(blender_reads_what_is_written_test) {
    const Scene scene = exported();
    MaterialTools tools;
    tools.materialx = V3D_MATERIALX_LIBRARIES;
    boost::filesystem::create_directories("written");
    const auto gltf = v3d::interchange::gltf::write(scene, "written/blender.glb", tools);
    BOOST_REQUIRE(gltf.has_value());
    BOOST_CHECK(gltf->empty());
    const auto usd = v3d::interchange::usd::write(scene, "written/blender.usda", 1.0, tools);
    BOOST_REQUIRE(usd.has_value());
    BOOST_CHECK(usd->empty());

    std::ifstream stream("data/blender_reads.json");
    const std::string text{ std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>() };
    const boost::json::object recorded = boost::json::parse(text).as_object();
    for (const std::string file : { "blender.glb", "blender.usda" }) {
        BOOST_TEST_CONTEXT(file) {
            const boost::json::object& read = recorded.at(file).as_object();
            const boost::json::object& faces = read.at("faces").as_object();
            BOOST_CHECK(faces.at("Pair") == boost::json::value({ "Paint", "Brass" }));
            BOOST_CHECK(faces.at("Clear") == boost::json::value({ "Coated", "Coated" }));
            BOOST_CHECK(faces.at("Tile") == boost::json::value({ "Mapped", "Mapped" }));

            const boost::json::object& materials = read.at("materials").as_object();
            BOOST_CHECK_EQUAL(materials.size(), scene.materials.size());
            const boost::json::object& paint = materials.at("Paint").as_object();
            checkRead(paint, "Base Color", { 0.8, 0.1, 0.05 });
            checkRead(paint, "Metallic", { 0.0 });
            checkRead(paint, "Roughness", { 0.4 });
            checkRead(paint, "IOR", { 1.5 });
            checkRead(paint, "Alpha", { 1.0 });
            const boost::json::object& brass = materials.at("Brass").as_object();
            checkRead(brass, "Base Color", { 0.9, 0.7, 0.3 });
            checkRead(brass, "Metallic", { 1.0 });
            const boost::json::object& coated = materials.at("Coated").as_object();
            checkRead(coated, "Coat Weight", { 0.75 });
            checkRead(coated, "Coat Roughness", { 0.1 });
            checkRead(coated, "IOR", { 1.4 });
            // Blender does not read a preview's opacityMode, and takes opacity as transmission
            const bool passes = file == "blender.usda";
            checkRead(coated, "Alpha", { passes ? 1.0 : 0.5 });
            checkRead(coated, "Transmission Weight", { passes ? 0.5 : 0.0 });
            const boost::json::object& mapped = materials.at("Mapped").as_object();
            for (const auto& [input, name] : { std::pair("Base Color", "base"), std::pair("Metallic", "packed"), std::pair("Roughness", "packed"),
                     std::pair("Normal", "bumps"), std::pair("Emission Color", "glow") }) {
                BOOST_CHECK_MESSAGE(mapped.at(input) == boost::json::value(name), input << " is " << boost::json::serialize(mapped.at(input)));
            }
        }
    }
}

/**
 * What Blender shows of a mesh that deforms, as read_exports.py recorded it, is what the scene
 * holds: the names of its shape keys, and every point at the first, the middle and the last frame.
 * The USD has a mesh whose points are keyed as well, and is in centimetres, which Blender scales to
 * its own metres as it turns the stage to its own z up. Blender names what it makes of a SkelRoot's
 * mesh after the mesh, and any other object after its node.
 **/
BOOST_AUTO_TEST_CASE(blender_shows_what_deforms_test) {
    Scene scene = deforming();
    scene.nodes.resize(1);
    scene.weightKeys.resize(1);
    boost::filesystem::create_directories("written");
    const auto gltf = v3d::interchange::gltf::write(scene, "written/blender_shapes.glb");
    BOOST_REQUIRE(gltf.has_value());
    BOOST_CHECK(gltf->empty());
    scene.meshes.push_back(keyed("FlagMesh"));
    scene.nodes.push_back(holding("Flag", scene.meshes.size() - 1, {}, 3.0F));
    const auto usd = v3d::interchange::usd::write(scene, "written/blender_shapes.usda", 0.01);
    BOOST_REQUIRE(usd.has_value());
    BOOST_CHECK(usd->empty());

    std::ifstream stream("data/blender_shapes.json");
    const std::string text{ std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>() };
    const boost::json::object recorded = boost::json::parse(text).as_object();
    for (const auto& [file, object] : { std::pair("blender_shapes.glb", "Face"), std::pair("blender_shapes.usda", "FaceMesh"), std::pair("blender_shapes.usda", "Flag") }) {
        BOOST_TEST_CONTEXT(file << " " << object) {
            const boost::json::object& read = recorded.at(file).as_object().at(object).as_object();
            const std::string name = std::string_view(object) == "FaceMesh" ? "Face" : object;
            const std::size_t node = nodeCalled(scene, name);
            const v3d::interchange::Mesh& mesh = scene.meshes[*scene.nodes[node].mesh];
            if (!mesh.targets.empty()) {
                BOOST_CHECK(read.at("keys") == boost::json::value({ "Basis", "Smile", "Frown" }));
            }
            for (const auto& [frame, key] : { std::pair("0", std::size_t(0)), std::pair("18", std::size_t(1)), std::pair("24", std::size_t(2)) }) {
                const boost::json::array& points = read.at("points").as_object().at(frame).as_array();
                BOOST_REQUIRE_EQUAL(points.size(), mesh.points.size());
                const std::vector<glm::vec3> expected =
                    mesh.pointKeys.empty() ? pointsAt(scene, name, std::stof(frame) / 24.0F) : mesh.pointKeys[key].points;
                for (std::size_t point = 0; point < mesh.points.size(); point++) {
                    const glm::vec3 place = scene.nodes[node].placement.position + expected[point];
                    BOOST_CHECK_MESSAGE(std::ranges::any_of(points, [&place](const boost::json::value& each) {
                        const boost::json::array& at = each.as_array();
                        return glm::length(glm::vec3(at[0].to_number<float>(), at[1].to_number<float>(), at[2].to_number<float>()) - place) < 0.001F;
                    }), "no point is at " << place.x << ", " << place.y << ", " << place.z << " on frame " << frame);
                }
            }
        }
    }
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
