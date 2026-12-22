/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/interchange/Camera.h>
#include <api/interchange/Channel.h>
#include <api/interchange/gltf/Gltf.h>
#include <api/interchange/Imported.h>
#include <api/interchange/Light.h>
#include <api/interchange/Mesh.h>
#include <api/interchange/mesh/Attribute.h>
#include <api/interchange/Node.h>
#include <api/interchange/Scene.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <string>
#include <tuple>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/test/unit_test.hpp>

#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace {

using v3d::interchange::Camera;
using v3d::interchange::Channel;
using v3d::interchange::Imported;
using v3d::interchange::Light;
using v3d::interchange::mesh::AnyAttribute;
using v3d::interchange::mesh::Attribute;
using v3d::interchange::mesh::Domain;
using v3d::interchange::Mesh;
using v3d::interchange::Node;
using v3d::interchange::Scene;

const float TOLERANCE = 0.0001F;

/**
 * Where the cases write their files. Every file here is checked by the glTF validator after the
 * suite has run.
 **/
std::string writtenPath(const std::string& name) {
    boost::filesystem::create_directories("written");
    return "written/" + name;
}

Imported readFile(const std::string& path) {
    const v3d::interchange::Read read = v3d::interchange::gltf::read(path, V3D_MATERIALX_LIBRARIES);
    BOOST_REQUIRE_MESSAGE(read, (read ? std::string() : read.error().describe()));
    return *read;
}

std::vector<std::string> writeFile(const Scene& scene, const std::string& path) {
    const auto written = v3d::interchange::gltf::write(scene, path);
    BOOST_REQUIRE_MESSAGE(written, (written ? std::string() : written.error().describe()));
    return *written;
}

bool hasNote(const std::vector<std::string>& notes, const std::string& text) {
    return std::ranges::any_of(notes, [&text](const std::string& note) { return note.find(text) != std::string::npos; });
}

void checkClose(float actual, float expected) {
    BOOST_CHECK_SMALL(actual - expected, TOLERANCE * std::max(1.0F, std::abs(expected)));
}

void checkClose(const glm::vec4& actual, const glm::vec4& expected) {
    for (glm::length_t index = 0; index < 4; index++) {
        checkClose(actual[index], expected[index]);
    }
}

/**
 * Every number a mesh gives one corner, from its point and every attribute but its normals, in
 * the order the mesh holds them.
 **/
std::vector<float> cornerOf(const Mesh& mesh, std::size_t corner, std::size_t face) {
    std::vector<float> numbers;
    const auto partOf = [&](Domain domain) -> std::size_t {
        switch (domain) {
            case Domain::Face:
                return face;
            case Domain::Point:
                return mesh.indices[corner];
            case Domain::Corner:
                return corner;
            case Domain::Mesh:
                break;
        }
        return 0;
    };
    const auto add = [&numbers](const auto& value) {
        using Value = std::decay_t<decltype(value)>;
        if constexpr (std::is_arithmetic_v<Value>) {
            numbers.push_back(static_cast<float>(value));
        } else {
            for (glm::length_t index = 0; index < Value::length(); index++) {
                numbers.push_back(value[index]);
            }
        }
    };
    add(mesh.points[mesh.indices[corner]]);
    for (const auto& uv : mesh.uvs) {
        add(uv.values[partOf(uv.domain)]);
    }
    for (const auto& colour : mesh.colors) {
        add(colour.values[partOf(colour.domain)]);
    }
    for (const AnyAttribute& other : mesh.others) {
        std::visit(
            [&](const auto& attribute) {
                using Value = std::decay_t<decltype(attribute.values)>::value_type;
                add(static_cast<Value>(attribute.values[partOf(attribute.domain)]));
            },
            other);
    }
    return numbers;
}

/**
 * The face each corner of a mesh is on.
 **/
std::vector<std::size_t> facesOf(const Mesh& mesh) {
    std::vector<std::size_t> faces;
    for (std::size_t face = 0; face < mesh.counts.size(); face++) {
        faces.insert(faces.end(), mesh.counts[face], face);
    }
    return faces;
}

bool same(const std::vector<float>& one, const std::vector<float>& other) {
    if (one.size() != other.size()) {
        return false;
    }
    for (std::size_t index = 0; index < one.size(); index++) {
        if (std::abs(one[index] - other[index]) > TOLERANCE) {
            return false;
        }
    }
    return true;
}

/**
 * A mesh of triangles read back gives every corner the values it was written with, in the same
 * order, and the same normals.
 **/
void checkSameTriangles(const Mesh& actual, const Mesh& expected) {
    BOOST_CHECK_EQUAL(actual.name, expected.name);
    BOOST_REQUIRE_EQUAL(actual.indices.size(), expected.indices.size());
    BOOST_REQUIRE_EQUAL(actual.uvs.size(), expected.uvs.size());
    BOOST_REQUIRE_EQUAL(actual.colors.size(), expected.colors.size());
    BOOST_REQUIRE_EQUAL(actual.others.size(), expected.others.size());
    const std::vector<std::size_t> actualFaces = facesOf(actual);
    const std::vector<std::size_t> expectedFaces = facesOf(expected);
    BOOST_CHECK(actual.normals || !expected.normals);
    for (std::size_t corner = 0; corner < actual.indices.size(); corner++) {
        BOOST_CHECK(same(cornerOf(actual, corner, actualFaces[corner]), cornerOf(expected, corner, expectedFaces[corner])));
        if (expected.normals && actual.normals) {
            const glm::vec3 normal = actual.normals->values[actual.indices[corner]];
            BOOST_CHECK_SMALL(glm::distance(normal, glm::normalize(expected.normals->values[expected.indices[corner]])), TOLERANCE);
        }
    }
}

void checkSameChannel(const Channel& actual, const Channel& expected) {
    BOOST_CHECK(actual.interpolation == expected.interpolation);
    BOOST_REQUIRE_EQUAL(actual.times.size(), expected.times.size());
    for (std::size_t key = 0; key < expected.times.size(); key++) {
        BOOST_CHECK_EQUAL(actual.times[key], expected.times[key]);
        checkClose(actual.values[key], expected.values[key]);
    }
    BOOST_REQUIRE_EQUAL(actual.inTangents.size(), expected.inTangents.size());
    BOOST_REQUIRE_EQUAL(actual.outTangents.size(), expected.outTangents.size());
    for (std::size_t key = 0; key < expected.inTangents.size(); key++) {
        checkClose(actual.inTangents[key], expected.inTangents[key]);
        checkClose(actual.outTangents[key], expected.outTangents[key]);
    }
}

/**
 * The node of a scene with a name, which the test requires to be there.
 **/
std::size_t nodeNamed(const Scene& scene, const std::string& name) {
    const auto found = std::ranges::find(scene.nodes, name, &Node::name);
    BOOST_REQUIRE_MESSAGE(found != scene.nodes.end(), "no node is named " + name);
    return static_cast<std::size_t>(found - scene.nodes.begin());
}

/**
 * The channel of a scene that keys a part of a node, which the test requires to be there.
 **/
const Channel& channelOf(const Scene& scene, std::size_t node, Channel::Path path) {
    const auto found = std::ranges::find_if(scene.channels, [&](const Channel& channel) { return channel.node == node && channel.path == path; });
    BOOST_REQUIRE(found != scene.channels.end());
    return *found;
}

/**
 * A scene read back from a file written from a scene read from glTF is the scene read.
 **/
void checkSameScene(const Scene& actual, const Scene& expected) {
    BOOST_REQUIRE_EQUAL(actual.nodes.size(), expected.nodes.size());
    for (std::size_t index = 0; index < expected.nodes.size(); index++) {
        const Node& node = actual.nodes[index];
        const Node& wanted = expected.nodes[index];
        BOOST_CHECK_EQUAL(node.name, wanted.name);
        BOOST_CHECK(node.parent == wanted.parent);
        BOOST_CHECK(node.mesh == wanted.mesh);
        BOOST_CHECK(node.camera == wanted.camera);
        BOOST_CHECK(node.light == wanted.light);
        BOOST_CHECK_EQUAL(node.visible, wanted.visible);
        BOOST_CHECK_SMALL(glm::distance(node.placement.position, wanted.placement.position), TOLERANCE);
        BOOST_CHECK_SMALL(glm::distance(node.placement.scale, wanted.placement.scale), TOLERANCE);
        BOOST_CHECK_GT(std::abs(glm::dot(node.placement.rotation, wanted.placement.rotation)), 1.0F - TOLERANCE);
    }
    BOOST_REQUIRE_EQUAL(actual.meshes.size(), expected.meshes.size());
    for (std::size_t index = 0; index < expected.meshes.size(); index++) {
        checkSameTriangles(actual.meshes[index], expected.meshes[index]);
    }
    BOOST_REQUIRE_EQUAL(actual.cameras.size(), expected.cameras.size());
    for (std::size_t index = 0; index < expected.cameras.size(); index++) {
        const Camera& camera = actual.cameras[index];
        const Camera& wanted = expected.cameras[index];
        BOOST_CHECK(camera.projection == wanted.projection);
        BOOST_CHECK_EQUAL(camera.yfov, wanted.yfov);
        BOOST_CHECK_EQUAL(camera.aspect, wanted.aspect);
        BOOST_CHECK(camera.magnification == wanted.magnification);
        BOOST_CHECK(camera.clipping == wanted.clipping);
    }
    BOOST_REQUIRE_EQUAL(actual.lights.size(), expected.lights.size());
    for (std::size_t index = 0; index < expected.lights.size(); index++) {
        const Light& light = actual.lights[index];
        const Light& wanted = expected.lights[index];
        BOOST_CHECK(light.type == wanted.type);
        BOOST_CHECK(light.colour == wanted.colour);
        checkClose(light.intensity, wanted.intensity);
        BOOST_CHECK_EQUAL(light.outerCone, wanted.outerCone);
        BOOST_CHECK_EQUAL(light.innerCone, wanted.innerCone);
    }
    BOOST_REQUIRE_EQUAL(actual.channels.size(), expected.channels.size());
    for (const Channel& channel : expected.channels) {
        checkSameChannel(channelOf(actual, channel.node, channel.path), channel);
    }
}

/**
 * Each glTF fixture, written as a .glb and as a .gltf, reads back as the scene it was read as.
 **/
BOOST_AUTO_TEST_CASE(gltf_writes_each_fixture_back_test) {
    for (const std::string name : { "attributes", "scene", "nodes", "visibility", "uneven" }) {
        BOOST_TEST_CONTEXT(name) {
            const std::string source = std::string("data/") + name + (name == "attributes" || name == "scene" ? ".glb" : ".gltf");
            const Scene scene = readFile(source).scene;
            for (const std::string form : { ".glb", ".gltf" }) {
                BOOST_TEST_CONTEXT(form) {
                    const std::string path = writtenPath(name + form);
                    BOOST_CHECK(writeFile(scene, path).empty());
                    checkSameScene(readFile(path).scene, scene);
                }
            }
        }
    }
}

/**
 * A key on each frame of a second, at 24 frames a second.
 **/
std::vector<float> secondOfFrames(std::size_t frames) {
    std::vector<float> times;
    times.reserve(frames);
    for (std::size_t frame = 0; frame < frames; frame++) {
        times.push_back(static_cast<float>(frame) / 24.0F);
    }
    return times;
}

Channel keyed(std::size_t node, Channel::Path path, Channel::Interpolation interpolation, std::vector<glm::vec4> values) {
    Channel channel;
    channel.node = node;
    channel.path = path;
    channel.interpolation = interpolation;
    channel.times = secondOfFrames(values.size());
    if (interpolation == Channel::Interpolation::CubicSpline) {
        for (std::size_t key = 0; key < values.size(); key++) {
            const float step = static_cast<float>(key) + 1.0F;
            channel.inTangents.push_back(values[key] * 0.5F * step);
            channel.outTangents.push_back(values[key] * -0.25F * step);
        }
    }
    channel.values = std::move(values);
    return channel;
}

/**
 * A unit square facing +z, an L of three unit squares facing +x and a triangle facing +y,
 * with an attribute of every type on every domain and creases.
 **/
Mesh shapeMesh() {
    Mesh shape;
    shape.name = "shape";
    shape.points = { glm::vec3(0.0F, 0.0F, 0.0F), glm::vec3(1.0F, 0.0F, 0.0F), glm::vec3(1.0F, 1.0F, 0.0F), glm::vec3(0.0F, 1.0F, 0.0F),
        glm::vec3(2.0F, 0.0F, 0.0F), glm::vec3(2.0F, 0.0F, -2.0F), glm::vec3(2.0F, 1.0F, -2.0F), glm::vec3(2.0F, 1.0F, -1.0F),
        glm::vec3(2.0F, 2.0F, -1.0F), glm::vec3(2.0F, 2.0F, 0.0F), glm::vec3(0.0F, 3.0F, 0.0F), glm::vec3(0.0F, 3.0F, 1.0F),
        glm::vec3(1.0F, 3.0F, 0.0F) };
    shape.counts = { 4, 6, 3 };
    shape.indices = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12 };
    shape.normals = Attribute<glm::vec3>{ .name = "N", .domain = Domain::Face,
        .values = { glm::vec3(0.0F, 0.0F, 1.0F), glm::vec3(1.0F, 0.0F, 0.0F), glm::vec3(0.0F, 1.0F, 0.0F) } };
    Attribute<glm::vec2> corners{ .name = "st", .domain = Domain::Corner, .values = {} };
    for (std::size_t corner = 0; corner < shape.indices.size(); corner++) {
        corners.values.emplace_back(static_cast<float>(corner) * 0.05F, 1.0F - (static_cast<float>(corner) * 0.03F));
    }
    shape.uvs.push_back(corners);
    Attribute<glm::vec2> points{ .name = "second", .domain = Domain::Point, .values = {} };
    for (const glm::vec3& point : shape.points) {
        points.values.emplace_back(point.x * 0.25F, point.y * 0.25F);
    }
    shape.uvs.push_back(points);
    shape.colors.push_back({ .name = "tint", .domain = Domain::Mesh, .values = { glm::vec4(0.25F, 0.5F, 0.75F, 1.0F) } });
    shape.others.emplace_back(Attribute<bool>{ .name = "flag", .domain = Domain::Face, .values = { true, false, true } });
    Attribute<std::int32_t> count{ .name = "count", .domain = Domain::Point, .values = {} };
    for (std::size_t point = 0; point < shape.points.size(); point++) {
        count.values.push_back(static_cast<std::int32_t>(point) - 4);
    }
    shape.others.emplace_back(count);
    Attribute<float> weight{ .name = "weight", .domain = Domain::Corner, .values = {} };
    for (std::size_t corner = 0; corner < shape.indices.size(); corner++) {
        weight.values.push_back(static_cast<float>(corner) * 0.125F);
    }
    shape.others.emplace_back(weight);
    shape.others.emplace_back(Attribute<glm::vec3>{ .name = "direction", .domain = Domain::Face,
        .values = { glm::vec3(1.0F, 2.0F, 3.0F), glm::vec3(4.0F, 5.0F, 6.0F), glm::vec3(7.0F, 8.0F, 9.0F) } });
    shape.others.emplace_back(Attribute<glm::vec4>{ .name = "whole", .domain = Domain::Mesh, .values = { glm::vec4(1.0F, -1.0F, 0.5F, 2.0F) } });
    shape.creases.push_back({ .from = 0, .to = 1, .sharpness = 2.0F });
    shape.pointCreases.push_back({ .point = 0, .sharpness = 1.0F });
    return shape;
}

/**
 * A square with no attribute.
 **/
Mesh plainMesh() {
    Mesh plain;
    plain.name = "plain";
    plain.points = { glm::vec3(0.0F, 0.0F, 0.0F), glm::vec3(1.0F, 0.0F, 0.0F), glm::vec3(1.0F, 1.0F, 0.0F), glm::vec3(0.0F, 1.0F, 0.0F) };
    plain.counts = { 4 };
    plain.indices = { 0, 1, 2, 3 };
    return plain;
}

/**
 * Cameras and lights of each kind, curves, and the nodes that hold them, beneath and beside a
 * placed root.
 **/
void addNodes(Scene* into) {
    Scene& scene = *into;
    scene.cameras.push_back({ .name = "lens", .projection = Camera::Projection::Perspective, .yfov = 0.75F, .aspect = 1.5F,
        .magnification = glm::vec2(0.0F), .clipping = glm::vec2(0.125F, 0.0F) });
    scene.cameras.push_back({ .name = "plan", .projection = Camera::Projection::Orthographic, .yfov = 0.0F, .aspect = 0.0F,
        .magnification = glm::vec2(4.0F, 3.0F), .clipping = glm::vec2(0.5F, 50.0F) });
    scene.lights.push_back({ .name = "lamp", .type = Light::Type::Spot, .colour = glm::vec3(1.0F, 0.5F, 0.25F), .intensity = 2.0F,
        .outerCone = 0.5F, .innerCone = 0.25F });
    scene.lights.push_back({ .name = "sun", .type = Light::Type::Distant, .colour = glm::vec3(1.0F), .intensity = 3.0F,
        .outerCone = 0.0F, .innerCone = 0.0F });
    scene.lights.push_back({ .name = "bulb", .type = Light::Type::Point, .colour = glm::vec3(0.5F), .intensity = 0.5F,
        .outerCone = 0.0F, .innerCone = 0.0F });
    scene.curves.push_back({ .name = "wire", .curves = {}, .width = 0.0F });
    const auto add = [&scene](const std::string& name, std::optional<std::size_t> parent) -> Node& {
        Node node;
        node.name = name;
        node.parent = parent;
        scene.nodes.push_back(node);
        return scene.nodes.back();
    };
    Node& root = add("root", std::nullopt);
    root.placement.position = glm::vec3(1.0F, 2.0F, 3.0F);
    root.placement.rotation = glm::angleAxis(0.5F, glm::normalize(glm::vec3(1.0F, 1.0F, 0.0F)));
    root.placement.scale = glm::vec3(2.0F, 1.0F, 0.5F);
    add("box", 0).mesh = 0;
    add("camera", 0).camera = 0;
    add("ortho", std::nullopt).camera = 1;
    add("lamp", 0).light = 0;
    add("sun", std::nullopt).light = 1;
    add("bulb", 5).light = 2;
    Node& hidden = add("hidden", 1);
    hidden.mesh = 0;
    hidden.visible = false;
    hidden.renders = false;
    add("guide", std::nullopt).renders = false;
    add("wire", std::nullopt).curves = 0;
    add("plain", std::nullopt).mesh = 1;
}

/**
 * Every channel path, each interpolation, and keys on a cone a distant light cannot hold.
 **/
void addChannels(Scene* into) {
    Scene& scene = *into;
    using Path = Channel::Path;
    using Interpolation = Channel::Interpolation;
    scene.channels.push_back(keyed(0, Path::Translation, Interpolation::Linear, { glm::vec4(0.0F), glm::vec4(1.0F, 2.0F, 3.0F, 0.0F),
        glm::vec4(-1.0F, 0.5F, 2.0F, 0.0F) }));
    const glm::quat turned = glm::angleAxis(1.0F, glm::vec3(0.0F, 1.0F, 0.0F));
    scene.channels.push_back(keyed(0, Path::Rotation, Interpolation::Linear, { glm::vec4(0.0F, 0.0F, 0.0F, 1.0F),
        glm::vec4(turned.x, turned.y, turned.z, turned.w) }));
    scene.channels.push_back(keyed(0, Path::Scale, Interpolation::Step, { glm::vec4(1.0F, 1.0F, 1.0F, 0.0F), glm::vec4(2.0F, 2.0F, 2.0F, 0.0F) }));
    scene.channels.push_back(keyed(1, Path::Translation, Interpolation::CubicSpline, { glm::vec4(0.0F), glm::vec4(1.0F, 0.0F, 0.0F, 0.0F),
        glm::vec4(1.0F, 1.0F, 0.0F, 0.0F) }));
    scene.channels.push_back(keyed(2, Path::Yfov, Interpolation::CubicSpline, { glm::vec4(0.75F, 0.0F, 0.0F, 0.0F),
        glm::vec4(0.5F, 0.0F, 0.0F, 0.0F) }));
    scene.channels.push_back(keyed(2, Path::Clipping, Interpolation::Linear, { glm::vec4(0.125F, 0.0F, 0.0F, 0.0F),
        glm::vec4(0.25F, 0.0F, 0.0F, 0.0F) }));
    scene.channels.push_back(keyed(3, Path::Magnification, Interpolation::Linear, { glm::vec4(4.0F, 3.0F, 0.0F, 0.0F),
        glm::vec4(8.0F, 6.0F, 0.0F, 0.0F) }));
    scene.channels.push_back(keyed(3, Path::Clipping, Interpolation::Step, { glm::vec4(0.5F, 50.0F, 0.0F, 0.0F),
        glm::vec4(1.0F, 25.0F, 0.0F, 0.0F) }));
    scene.channels.push_back(keyed(4, Path::Colour, Interpolation::Step, { glm::vec4(1.0F, 0.5F, 0.25F, 0.0F),
        glm::vec4(0.25F, 0.5F, 1.0F, 0.0F) }));
    scene.channels.push_back(keyed(4, Path::Intensity, Interpolation::CubicSpline, { glm::vec4(2.0F, 0.0F, 0.0F, 0.0F),
        glm::vec4(4.0F, 0.0F, 0.0F, 0.0F), glm::vec4(1.0F, 0.0F, 0.0F, 0.0F) }));
    scene.channels.push_back(keyed(4, Path::Cone, Interpolation::Linear, { glm::vec4(0.5F, 0.25F, 0.0F, 0.0F),
        glm::vec4(0.75F, 0.5F, 0.0F, 0.0F) }));
    // a distant light has no cone to key
    scene.channels.push_back(keyed(5, Path::Cone, Interpolation::Linear, { glm::vec4(0.5F, 0.25F, 0.0F, 0.0F),
        glm::vec4(0.75F, 0.5F, 0.0F, 0.0F) }));
}

/**
 * A scene of polygons, every kind of attribute on every domain, cameras and lights of each kind,
 * and every part keyed, with what glTF cannot hold beside them.
 **/
Scene everything() {
    Scene scene;
    scene.meshes.push_back(shapeMesh());
    scene.meshes.push_back(plainMesh());
    addNodes(&scene);
    addChannels(&scene);
    return scene;
}

/**
 * Twice the area of a triangle, along a direction.
 **/
float facing(const glm::vec3& first, const glm::vec3& second, const glm::vec3& third, const glm::vec3& along) {
    return glm::dot(glm::cross(second - first, third - first), along);
}

/**
 * Polygons are cut into triangles that keep their winding and cover them, and each triangle's
 * corners carry the values of the polygon's corners they were cut from.
 **/
BOOST_AUTO_TEST_CASE(gltf_writes_polygons_as_triangles_test) {
    const Scene scene = everything();
    const std::vector<std::string> notes = writeFile(scene, writtenPath("every part.gltf"));
    BOOST_REQUIRE(boost::filesystem::exists("written/every part.bin"));
    const Scene back = readFile("written/every part.gltf").scene;
    const Mesh& written = scene.meshes[0];
    BOOST_REQUIRE_EQUAL(back.meshes.size(), 2U);
    const Mesh& read = back.meshes[0];
    BOOST_CHECK_EQUAL(read.name, "shape");
    BOOST_REQUIRE_EQUAL(read.counts.size(), 2U + 4U + 1U);
    BOOST_REQUIRE(read.normals);
    if (!read.normals || !written.normals) {
        return;
    }

    // each triangle is matched to the face whose corners it carries
    const std::vector<std::size_t> faces = facesOf(written);
    std::vector<float> area(written.counts.size(), 0.0F);
    for (std::size_t triangle = 0; triangle < read.counts.size(); triangle++) {
        std::optional<std::size_t> face;
        std::array<glm::vec3, 3> corners{};
        for (std::size_t at = 0; at < 3; at++) {
            const std::size_t corner = (triangle * 3) + at;
            corners.at(at) = read.points[read.indices[corner]];
            const std::vector<float> values = cornerOf(read, corner, triangle);
            std::optional<std::size_t> from;
            for (std::size_t source = 0; source < written.indices.size(); source++) {
                if (same(values, cornerOf(written, source, faces[source]))) {
                    from = source;
                }
            }
            BOOST_REQUIRE_MESSAGE(from, "corner " + std::to_string(corner) + " carries the values of no corner written");
            if (!from) {
                return;
            }
            const std::size_t source = faces[*from];
            BOOST_CHECK(face.value_or(source) == source);
            face = source;
            BOOST_CHECK_SMALL(glm::distance(read.normals->values[read.indices[corner]], written.normals->values[source]), TOLERANCE);
        }
        BOOST_REQUIRE(face);
        if (!face) {
            return;
        }
        const float twice = facing(corners[0], corners[1], corners[2], written.normals->values[*face]);
        BOOST_CHECK_GT(twice, 0.0F);
        area[*face] += twice * 0.5F;
    }
    BOOST_CHECK_CLOSE(area[0], 1.0F, 0.01F);
    BOOST_CHECK_CLOSE(area[1], 3.0F, 0.01F);
    BOOST_CHECK_CLOSE(area[2], 0.5F, 0.01F);

    // the sets keep their order, and the attributes of the mesh's own their names
    BOOST_REQUIRE_EQUAL(read.uvs.size(), 2U);
    BOOST_CHECK_EQUAL(read.uvs[0].name, "TEXCOORD_0");
    BOOST_CHECK_EQUAL(read.uvs[1].name, "TEXCOORD_1");
    BOOST_REQUIRE_EQUAL(read.colors.size(), 1U);
    BOOST_CHECK_EQUAL(read.colors[0].name, "COLOR_0");
    std::vector<std::string> names;
    names.reserve(read.others.size());
    for (const AnyAttribute& other : read.others) {
        names.push_back(std::visit([](const auto& attribute) { return attribute.name; }, other));
    }
    BOOST_CHECK(names == (std::vector<std::string>{ "flag", "count", "weight", "direction", "whole" }));
    BOOST_CHECK(std::holds_alternative<Attribute<float>>(read.others[0]));
    BOOST_CHECK(std::holds_alternative<Attribute<float>>(read.others[1]));
    BOOST_CHECK(std::holds_alternative<Attribute<glm::vec3>>(read.others[3]));
    BOOST_CHECK(std::holds_alternative<Attribute<glm::vec4>>(read.others[4]));

    // a mesh without normals is lit flat
    const Mesh& plain = back.meshes[1];
    BOOST_REQUIRE(plain.normals);
    if (plain.normals) {
        for (const glm::vec3& normal : plain.normals->values) {
            BOOST_CHECK_SMALL(glm::distance(normal, glm::vec3(0.0F, 0.0F, 1.0F)), TOLERANCE);
        }
    }

    BOOST_CHECK(hasNote(notes, "mesh shape has creases"));
    BOOST_CHECK(hasNote(notes, "attribute flag of mesh shape is written as floats"));
    BOOST_CHECK(hasNote(notes, "attribute count of mesh shape is written as floats"));
    BOOST_CHECK(hasNote(notes, "node wire holds curves"));
    BOOST_CHECK(hasNote(notes, "node guide is seen and not rendered"));
    BOOST_CHECK(hasNote(notes, "the keys of node sun"));
    BOOST_CHECK_EQUAL(notes.size(), 6U);
}

/**
 * Nodes, cameras, lights and every channel read back as they were written, the lens and
 * emission keys through KHR_animation_pointer.
 **/
BOOST_AUTO_TEST_CASE(gltf_writes_nodes_cameras_lights_and_keys_test) {
    const Scene scene = everything();
    std::ignore = writeFile(scene, writtenPath("every part.glb"));
    const Imported imported = readFile("written/every part.glb");
    const Scene& back = imported.scene;
    BOOST_CHECK(imported.notes.empty());

    // the reader lists the nodes parents first, each followed by everything beneath it, so they
    // are matched by name
    BOOST_REQUIRE_EQUAL(back.nodes.size(), scene.nodes.size());
    std::vector<std::size_t> written(scene.nodes.size());
    for (std::size_t index = 0; index < scene.nodes.size(); index++) {
        written[index] = nodeNamed(back, scene.nodes[index].name);
    }
    const auto nameOf = [](const auto& list, std::optional<std::size_t> index) { return index ? list.at(*index).name : std::string(); };
    for (std::size_t index = 0; index < scene.nodes.size(); index++) {
        const Node& node = back.nodes[written[index]];
        const Node& wanted = scene.nodes[index];
        BOOST_TEST_CONTEXT(wanted.name) {
            BOOST_CHECK_EQUAL(nameOf(back.nodes, node.parent), nameOf(scene.nodes, wanted.parent));
            BOOST_CHECK_EQUAL(nameOf(back.meshes, node.mesh), nameOf(scene.meshes, wanted.mesh));
            BOOST_CHECK_EQUAL(nameOf(back.cameras, node.camera), nameOf(scene.cameras, wanted.camera));
            BOOST_CHECK_EQUAL(nameOf(back.lights, node.light), nameOf(scene.lights, wanted.light));
            BOOST_CHECK(!node.curves);
            BOOST_CHECK_EQUAL(node.visible, wanted.visible);
            // glTF cannot say that a node is seen and not rendered
            BOOST_CHECK_EQUAL(node.renders, wanted.visible);
            BOOST_CHECK_SMALL(glm::distance(node.placement.position, wanted.placement.position), TOLERANCE);
            BOOST_CHECK_SMALL(glm::distance(node.placement.scale, wanted.placement.scale), TOLERANCE);
            BOOST_CHECK_GT(std::abs(glm::dot(node.placement.rotation, wanted.placement.rotation)), 1.0F - TOLERANCE);
        }
    }

    // cameras and lights are listed as their nodes are met, which is the order they were written
    BOOST_REQUIRE_EQUAL(back.cameras.size(), 2U);
    BOOST_CHECK(back.cameras[0].projection == Camera::Projection::Perspective);
    BOOST_CHECK_EQUAL(back.cameras[0].yfov, 0.75F);
    BOOST_CHECK_EQUAL(back.cameras[0].aspect, 1.5F);
    BOOST_CHECK(back.cameras[0].clipping == glm::vec2(0.125F, 0.0F));
    BOOST_CHECK(back.cameras[1].projection == Camera::Projection::Orthographic);
    BOOST_CHECK(back.cameras[1].magnification == glm::vec2(4.0F, 3.0F));
    BOOST_CHECK(back.cameras[1].clipping == glm::vec2(0.5F, 50.0F));

    BOOST_REQUIRE_EQUAL(back.lights.size(), 3U);
    for (std::size_t index = 0; index < 3; index++) {
        const Light& light = back.lights[index];
        const Light& wanted = scene.lights[index];
        BOOST_CHECK_EQUAL(light.name, wanted.name);
        BOOST_CHECK(light.type == wanted.type);
        BOOST_CHECK(light.colour == wanted.colour);
        checkClose(light.intensity, wanted.intensity);
        BOOST_CHECK_EQUAL(light.outerCone, wanted.outerCone);
        BOOST_CHECK_EQUAL(light.innerCone, wanted.innerCone);
    }

    // every channel but the distant light's cone, which it cannot hold
    BOOST_CHECK_EQUAL(back.channels.size(), scene.channels.size() - 1);
    for (const Channel& channel : scene.channels) {
        if (channel.node != 5) {
            BOOST_TEST_CONTEXT(scene.nodes[channel.node].name) {
                checkSameChannel(channelOf(back, written[channel.node], channel.path), channel);
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(gltf_write_refuses_test) {
    const Scene scene = everything();
    const auto named = v3d::interchange::gltf::write(scene, writtenPath("scene.usda"));
    BOOST_REQUIRE(!named);
    BOOST_CHECK_NE(named.error().reason.find("neither a .glb nor a .gltf"), std::string::npos);
    BOOST_CHECK(!boost::filesystem::exists("written/scene.usda"));
    BOOST_CHECK(!v3d::interchange::gltf::write(scene, "written/no such directory/scene.glb"));
}

};  // namespace
