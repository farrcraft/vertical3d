/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/constraint/Ik.h>
#include <api/curve/Bezier.h>
#include <api/curve/BezierPoint.h>
#include <api/curve/CatmullRom.h>
#include <api/curve/Curve.h>
#include <api/curve/Nurbs.h>
#include <api/curve/Poly.h>
#include <api/interchange/Camera.h>
#include <api/interchange/Channel.h>
#include <api/interchange/Curves.h>
#include <api/interchange/gltf/Gltf.h>
#include <api/interchange/Imported.h>
#include <api/interchange/Light.h>
#include <api/interchange/Mesh.h>
#include <api/interchange/mesh/Attribute.h>
#include <api/interchange/Node.h>
#include <api/interchange/Scene.h>
#include <api/interchange/usd/Usd.h>
#include <api/type/Transform.h>
#include <pxr/base/gf/vec3f.h>
#include <pxr/base/tf/token.h>
#include <pxr/base/vt/array.h>
#include <pxr/base/vt/value.h>
#include <pxr/usd/sdf/layer.h>
#include <pxr/usd/sdf/path.h>
#include <pxr/usd/usd/prim.h>
#include <pxr/usd/usd/primRange.h>
#include <pxr/usd/usd/stage.h>
#include <pxr/usd/usdGeom/mesh.h>
#include <pxr/usd/usdGeom/metrics.h>
#include <pxr/usd/usdGeom/primvar.h>
#include <pxr/usd/usdGeom/primvarsAPI.h>
#include <pxr/usd/usdGeom/tokens.h>
#include <pxr/usd/usdGeom/xformable.h>
#include <pxr/usd/usdGeom/xformOp.h>
#include <pxr/usd/usdLux/distantLight.h>
#include <pxr/usd/usdShade/material.h>
#include <pxr/usd/usdShade/materialBindingAPI.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

#include "Validate.h"

#include <boost/filesystem/operations.hpp>
#include <boost/make_shared.hpp>
#include <boost/test/unit_test.hpp>

#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/mat4x4.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace {

using v3d::interchange::Camera;
using v3d::interchange::Channel;
using v3d::interchange::Curves;
using v3d::interchange::Imported;
using v3d::interchange::Light;
using v3d::interchange::mesh::AnyAttribute;
using v3d::interchange::mesh::Attribute;
using v3d::interchange::mesh::Domain;
using v3d::interchange::Mesh;
using v3d::interchange::Node;
using v3d::interchange::Scene;

const float TOLERANCE = 0.0005F;

std::string writtenPath(const std::string& name) {
    boost::filesystem::create_directories("written");
    return "written/" + name;
}

/** A stage's root layer as text. **/
std::string textOf(const std::string& path) {
    std::string text;
    BOOST_REQUIRE(pxr::UsdStage::Open(path)->GetRootLayer()->ExportToString(&text));
    return text;
}

bool hasNote(const std::vector<std::string>& notes, const std::string& text) {
    return std::ranges::any_of(notes, [&text](const std::string& note) { return note.find(text) != std::string::npos; });
}

void checkClose(float actual, float expected) {
    BOOST_CHECK_SMALL(actual - expected, TOLERANCE * std::max(1.0F, std::abs(expected)));
}

template <typename T>
void checkClose(const T& actual, const T& expected) {
    for (glm::length_t index = 0; index < T::length(); index++) {
        checkClose(actual[index], expected[index]);
    }
}

void checkClose(const glm::mat4& actual, const glm::mat4& expected) {
    for (glm::length_t column = 0; column < 4; column++) {
        checkClose(actual[column], expected[column]);
    }
}

Imported readFile(const std::string& path) {
    const v3d::interchange::Read read = v3d::interchange::usd::read(path, V3D_MATERIALX_LIBRARIES);
    BOOST_REQUIRE_MESSAGE(read, (read ? std::string() : read.error().describe()));
    return *read;
}

std::vector<std::string> writeFile(const Scene& scene, const std::string& path, double metresPerUnit = 1.0) {
    const auto written = v3d::interchange::usd::write(scene, path, metresPerUnit);
    BOOST_REQUIRE_MESSAGE(written, (written ? std::string() : written.error().describe()));
    v3d::interchange::usd::test::validate(path);
    return *written;
}

/**
 * A node's names from the root down, which a stage keeps where every name is one USD takes.
 **/
std::string pathOf(const Scene& scene, std::size_t node) {
    std::vector<std::string> names{ scene.nodes[node].name };
    for (std::optional<std::size_t> above = scene.nodes[node].parent; above; above = scene.nodes[*above].parent) {
        names.push_back(scene.nodes[*above].name);
    }
    std::string path;
    for (auto name = names.rbegin(); name != names.rend(); ++name) {
        path += (path.empty() ? "" : "/") + *name;
    }
    return path;
}

std::size_t nodeAt(const Scene& scene, const std::string& path) {
    for (std::size_t index = 0; index < scene.nodes.size(); index++) {
        if (pathOf(scene, index) == path) {
            return index;
        }
    }
    BOOST_FAIL("no node is at " + path);
    return 0;
}

const Channel* channelOf(const Scene& scene, std::size_t node, Channel::Path path) {
    const auto found = std::ranges::find_if(scene.channels, [node, path](const Channel& each) { return each.node == node && each.path == path; });
    return found == scene.channels.end() ? nullptr : &*found;
}

/**
 * A node's placement at a time, as its channels play.
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters)
glm::mat4 localAt(const Scene& scene, std::size_t node, float time) {
    v3d::type::Transform placement = scene.nodes[node].placement;
    if (const Channel* moved = channelOf(scene, node, Channel::Path::Translation)) {
        placement.position = glm::vec3(v3d::interchange::sample(*moved, time));
    }
    if (const Channel* turned = channelOf(scene, node, Channel::Path::Rotation)) {
        const glm::vec4 value = v3d::interchange::sample(*turned, time);
        placement.rotation = glm::quat(value.w, value.x, value.y, value.z);
    }
    if (const Channel* scaled = channelOf(scene, node, Channel::Path::Scale)) {
        placement.scale = glm::vec3(v3d::interchange::sample(*scaled, time));
    }
    return placement.matrix();
}

glm::mat4 worldAt(const Scene& scene, std::size_t node, float time) {
    glm::mat4 matrix = localAt(scene, node, time);
    for (std::optional<std::size_t> above = scene.nodes[node].parent; above; above = scene.nodes[*above].parent) {
        matrix = localAt(scene, *above, time) * matrix;
    }
    return matrix;
}

/**
 * A part of a node's camera or light at a time: its channel's value, or rest when it has none.
 * Only the numbers the part uses are kept, and the others are zero.
 **/
glm::vec4 partAt(const Scene& scene, std::size_t node, Channel::Path path, const glm::vec4& rest, float time) {
    const Channel* channel = channelOf(scene, node, path);
    const glm::vec4 value = channel != nullptr ? v3d::interchange::sample(*channel, time) : rest;
    switch (path) {
        case Channel::Path::Yfov:
        case Channel::Path::Intensity:
            return { value.x, 0.0F, 0.0F, 0.0F };
        case Channel::Path::Colour:
            return { value.x, value.y, value.z, 0.0F };
        default:
            break;
    }
    return { value.x, value.y, 0.0F, 0.0F };
}

/**
 * The value an attribute gives a corner, whatever its domain.
 **/
template <typename T>
T cornerValue(const Mesh& mesh, const Attribute<T>& attribute, std::size_t corner) {
    switch (attribute.domain) {
        case Domain::Mesh:
            return attribute.values.front();
        case Domain::Point:
            return attribute.values[mesh.indices[corner]];
        case Domain::Corner:
            return attribute.values[corner];
        case Domain::Face:
            break;
    }
    std::size_t face = 0;
    for (std::size_t start = 0; face < mesh.counts.size(); face++) {
        start += mesh.counts[face];
        if (corner < start) {
            break;
        }
    }
    return attribute.values[face];
}

template <typename T>
void checkAttribute(const Mesh& actual, const Attribute<T>& read, const Mesh& expected, const Attribute<T>& written) {
    for (std::size_t corner = 0; corner < expected.indices.size(); corner++) {
        if constexpr (std::is_same_v<T, bool> || std::is_same_v<T, std::int32_t>) {
            BOOST_CHECK_EQUAL(cornerValue(actual, read, corner), cornerValue(expected, written, corner));
        } else {
            checkClose(cornerValue(actual, read, corner), cornerValue(expected, written, corner));
        }
    }
}

void checkMesh(const Mesh& actual, const Mesh& expected) {
    BOOST_REQUIRE_EQUAL(actual.points.size(), expected.points.size());
    for (std::size_t point = 0; point < expected.points.size(); point++) {
        checkClose(actual.points[point], expected.points[point]);
    }
    BOOST_CHECK(actual.counts == expected.counts);
    BOOST_REQUIRE(actual.indices == expected.indices);
    BOOST_REQUIRE_EQUAL(actual.normals.has_value(), expected.normals.has_value());
    if (expected.normals) {
        checkAttribute(actual, *actual.normals, expected, *expected.normals);
    }
    BOOST_REQUIRE_EQUAL(actual.uvs.size(), expected.uvs.size());
    for (std::size_t set = 0; set < expected.uvs.size(); set++) {
        checkAttribute(actual, actual.uvs[set], expected, expected.uvs[set]);
    }
    BOOST_REQUIRE_EQUAL(actual.colors.size(), expected.colors.size());
    for (std::size_t set = 0; set < expected.colors.size(); set++) {
        checkAttribute(actual, actual.colors[set], expected, expected.colors[set]);
    }
    BOOST_REQUIRE_EQUAL(actual.others.size(), expected.others.size());
    for (const AnyAttribute& written : expected.others) {
        std::visit(
            [&](const auto& attribute) {
                using Kind = std::decay_t<decltype(attribute)>;
                const auto found = std::ranges::find_if(actual.others, [&attribute](const AnyAttribute& read) {
                    return std::holds_alternative<Kind>(read) && std::get<Kind>(read).name == attribute.name;
                });
                BOOST_REQUIRE_MESSAGE(found != actual.others.end(), "no attribute " + attribute.name + " of its type was read");
                checkAttribute(actual, std::get<Kind>(*found), expected, attribute);
            },
            written);
    }
    BOOST_CHECK(actual.creases == expected.creases);
    BOOST_CHECK(actual.pointCreases == expected.pointCreases);
}

void checkCurves(const Curves& actual, const Curves& expected) {
    BOOST_REQUIRE_EQUAL(actual.curves.size(), expected.curves.size());
    checkClose(actual.width, expected.width);
    // a curve may come back as another kind that runs the same way. Each is compared by where
    // it runs, and matched to the first written curve not yet matched that runs the same
    std::vector<bool> matched(expected.curves.size(), false);
    for (const v3d::curve::Curve& read : actual.curves) {
        const std::vector<glm::vec3> along = v3d::curve::evaluate(read, 8);
        bool found = false;
        for (std::size_t index = 0; index < expected.curves.size() && !found; index++) {
            const std::vector<glm::vec3> written = v3d::curve::evaluate(expected.curves[index], 8);
            if (matched[index] || written.size() != along.size()) {
                continue;
            }
            bool same = true;
            for (std::size_t at = 0; at < written.size() && same; at++) {
                same = glm::length(written[at] - along[at]) < TOLERANCE;
            }
            if (same) {
                matched[index] = true;
                found = true;
            }
        }
        BOOST_CHECK_MESSAGE(found, "a curve read back runs as no curve written");
    }
}

/**
 * Check that a scene read back from a stage is the scene written. Every node is at the same
 * path, placed the same at rest and on every frame, and shown the same. It carries the same
 * mesh, camera, light and curves, keyed the same on every frame.
 **/
void checkScene(const Scene& actual, const Scene& expected, const std::vector<float>& times) {
    BOOST_REQUIRE_EQUAL(actual.nodes.size(), expected.nodes.size());
    for (std::size_t written = 0; written < expected.nodes.size(); written++) {
        const std::size_t read = nodeAt(actual, pathOf(expected, written));
        const Node& before = expected.nodes[written];
        const Node& after = actual.nodes[read];
        BOOST_TEST_CONTEXT(pathOf(expected, written)) {
            BOOST_CHECK_EQUAL(after.visible, before.visible);
            BOOST_CHECK_EQUAL(after.renders, before.renders);
            BOOST_CHECK(after.order == before.order);
            checkClose(actual.nodes[read].placement.matrix(), before.placement.matrix());
            for (const float time : times) {
                checkClose(worldAt(actual, read, time), worldAt(expected, written, time));
            }
            BOOST_REQUIRE_EQUAL(after.mesh.has_value(), before.mesh.has_value());
            if (before.mesh) {
                checkMesh(actual.meshes[*after.mesh], expected.meshes[*before.mesh]);
            }
            BOOST_REQUIRE_EQUAL(after.curves.has_value(), before.curves.has_value());
            if (before.curves) {
                checkCurves(actual.curves[*after.curves], expected.curves[*before.curves]);
            }
            BOOST_REQUIRE_EQUAL(after.camera.has_value(), before.camera.has_value());
            if (before.camera) {
                const Camera& lens = actual.cameras[*after.camera];
                const Camera& wanted = expected.cameras[*before.camera];
                BOOST_CHECK(lens.projection == wanted.projection);
                if (wanted.aspect > 0.0F) {
                    checkClose(lens.aspect, wanted.aspect);
                }
                for (const float time : times) {
                    const auto rest = [](float x, float y) { return glm::vec4(x, y, 0.0F, 0.0F); };
                    checkClose(partAt(actual, read, Channel::Path::Clipping, rest(lens.clipping.x, lens.clipping.y), time),
                        partAt(expected, written, Channel::Path::Clipping, rest(wanted.clipping.x, wanted.clipping.y), time));
                    if (wanted.projection == Camera::Projection::Perspective) {
                        checkClose(partAt(actual, read, Channel::Path::Yfov, rest(lens.yfov, 0.0F), time),
                            partAt(expected, written, Channel::Path::Yfov, rest(wanted.yfov, 0.0F), time));
                    } else {
                        checkClose(partAt(actual, read, Channel::Path::Magnification, rest(lens.magnification.x, lens.magnification.y), time),
                            partAt(expected, written, Channel::Path::Magnification, rest(wanted.magnification.x, wanted.magnification.y), time));
                    }
                }
            }
            BOOST_REQUIRE_EQUAL(after.light.has_value(), before.light.has_value());
            if (before.light) {
                const Light& light = actual.lights[*after.light];
                const Light& wanted = expected.lights[*before.light];
                BOOST_CHECK(light.type == wanted.type);
                for (const float time : times) {
                    checkClose(partAt(actual, read, Channel::Path::Colour, glm::vec4(light.colour, 0.0F), time),
                        partAt(expected, written, Channel::Path::Colour, glm::vec4(wanted.colour, 0.0F), time));
                    checkClose(partAt(actual, read, Channel::Path::Intensity, glm::vec4(light.intensity, 0.0F, 0.0F, 0.0F), time),
                        partAt(expected, written, Channel::Path::Intensity, glm::vec4(wanted.intensity, 0.0F, 0.0F, 0.0F), time));
                    checkClose(partAt(actual, read, Channel::Path::Cone, glm::vec4(light.outerCone, light.innerCone, 0.0F, 0.0F), time),
                        partAt(expected, written, Channel::Path::Cone, glm::vec4(wanted.outerCone, wanted.innerCone, 0.0F, 0.0F), time));
                }
            }
        }
    }
}

/**
 * The times of every frame a stage written from a scene samples.
 **/
std::vector<float> framesOf(const Scene& scene) {
    const float rate = scene.timeline.rate > 0.0F ? scene.timeline.rate : 24.0F;
    float start = scene.timeline.start;
    float end = scene.timeline.end;
    for (const Channel& channel : scene.channels) {
        start = std::min(start, channel.times.front());
        end = std::max(end, channel.times.back());
    }
    const auto first = static_cast<int>(std::floor(start * rate));
    const auto last = static_cast<int>(std::ceil(end * rate));
    std::vector<float> times;
    for (int frame = first; frame <= last; frame++) {
        times.push_back(static_cast<float>(frame) / rate);
    }
    return times;
}

/**
 * Read a fixture, write it in each form, and read each back as the scene read first.
 **/
void roundTrip(const Scene& scene, const std::string& name) {
    for (const std::string extension : { ".usda", ".usdc", ".usdz" }) {
        BOOST_TEST_CONTEXT(name + extension) {
            const std::string path = writtenPath(name + extension);
            writeFile(scene, path);
            checkScene(readFile(path).scene, scene, framesOf(scene));
        }
    }
}

BOOST_AUTO_TEST_CASE(usd_writes_every_usd_fixture_back_as_it_read_test) {
    for (const std::string fixture : { "scene", "attributes", "primvars", "visibility", "keyed_root", "curves" }) {
        roundTrip(readFile("data/" + fixture + ".usda").scene, fixture);
    }
}

BOOST_AUTO_TEST_CASE(usd_writes_a_gltf_fixture_back_as_it_read_test) {
    const v3d::interchange::Read read = v3d::interchange::gltf::read("data/scene.glb", V3D_MATERIALX_LIBRARIES);
    BOOST_REQUIRE(read);
    roundTrip(read->scene, "scene_from_gltf");
}

Node nodeOf(const std::string& name, std::optional<std::size_t> parent, const glm::vec3& position) {
    Node node;
    node.name = name;
    node.parent = parent;
    node.placement.position = position;
    return node;
}

/**
 * A quad and a triangle sharing an edge, with values on every domain.
 **/
Mesh attributeMesh() {
    Mesh mesh;
    mesh.name = "Panel";
    mesh.points = { { 0.0F, 0.0F, 0.0F }, { 1.0F, 0.0F, 0.0F }, { 1.0F, 1.0F, 0.0F }, { 0.0F, 1.0F, 0.0F }, { 2.0F, 0.5F, 0.0F } };
    mesh.counts = { 4, 3 };
    mesh.indices = { 0, 1, 2, 3, 1, 4, 2 };
    // every corner of a point holds the same normal, which is written on the points
    mesh.normals = Attribute<glm::vec3>{ .name = "normals", .domain = Domain::Corner,
        .values = { { 0.0F, 0.0F, 1.0F }, { 0.0F, 0.6F, 0.8F }, { 0.6F, 0.0F, 0.8F }, { 0.0F, 0.0F, 1.0F }, { 0.0F, 0.6F, 0.8F },
            { 0.0F, 0.0F, 1.0F }, { 0.6F, 0.0F, 0.8F } } };
    mesh.uvs.push_back({ .name = "st", .domain = Domain::Corner,
        .values = { { 0.0F, 0.0F }, { 0.5F, 0.0F }, { 0.5F, 1.0F }, { 0.0F, 1.0F }, { 0.5F, 0.0F }, { 1.0F, 0.5F }, { 0.5F, 1.0F } } });
    mesh.uvs.push_back({ .name = "Detail map", .domain = Domain::Point, .values = { { 0.0F, 0.0F }, { 1.0F, 0.0F }, { 1.0F, 1.0F }, { 0.0F, 1.0F }, { 2.0F, 0.5F } } });
    mesh.colors.push_back({ .name = "displayColor", .domain = Domain::Corner,
        .values = { { 1.0F, 0.0F, 0.0F, 0.5F }, { 0.0F, 1.0F, 0.0F, 1.0F }, { 0.0F, 0.0F, 1.0F, 1.0F }, { 1.0F, 1.0F, 0.0F, 0.25F },
            { 0.0F, 1.0F, 0.0F, 1.0F }, { 1.0F, 1.0F, 1.0F, 1.0F }, { 0.0F, 0.0F, 1.0F, 1.0F } } });
    mesh.colors.push_back({ .name = "Wash", .domain = Domain::Face, .values = { { 0.5F, 0.5F, 0.5F, 1.0F }, { 0.1F, 0.2F, 0.3F, 0.4F } } });
    mesh.others.emplace_back(Attribute<bool>{ .name = "sharp", .domain = Domain::Face, .values = { true, false } });
    mesh.others.emplace_back(Attribute<std::int32_t>{ .name = "group", .domain = Domain::Point, .values = { 1, 2, 3, 4, 5 } });
    mesh.others.emplace_back(Attribute<float>{ .name = "weight", .domain = Domain::Corner, .values = { 0.1F, 0.2F, 0.3F, 0.4F, 0.5F, 0.6F, 0.7F } });
    mesh.others.emplace_back(Attribute<glm::vec2>{ .name = "flow", .domain = Domain::Mesh, .values = { { 1.0F, 2.0F } } });
    mesh.others.emplace_back(Attribute<glm::vec3>{ .name = "rest", .domain = Domain::Point, .values = mesh.points });
    mesh.others.emplace_back(Attribute<glm::vec4>{ .name = "tint", .domain = Domain::Face, .values = { glm::vec4(1.0F), glm::vec4(0.5F) } });
    mesh.creases = { { .from = 0, .to = 1, .sharpness = 2.5F }, { .from = 2, .to = 4, .sharpness = 10.0F } };
    mesh.pointCreases = { { .point = 3, .sharpness = 4.0F } };
    return mesh;
}

Channel channelOf(std::size_t node, Channel::Path path, Channel::Interpolation interpolation, std::vector<float> times, std::vector<glm::vec4> values) {
    Channel channel;
    channel.node = node;
    channel.path = path;
    channel.interpolation = interpolation;
    channel.times = std::move(times);
    channel.values = std::move(values);
    return channel;
}

glm::vec4 turn(float angle, const glm::vec3& axis) {
    const glm::quat rotation = glm::angleAxis(angle, glm::normalize(axis));
    return { rotation.x, rotation.y, rotation.z, rotation.w };
}

/**
 * A scene of every node the writer writes. It holds groups, a shared mesh and a mesh with
 * children. It holds a camera and a light of every kind, curves of every form, a hidden node and
 * a guide, and keys on every path.
 **/
Scene everything() {
    Scene scene;
    scene.timeline = { .rate = 30.0F, .start = 0.0F, .end = 1.0F };
    scene.meshes.push_back(attributeMesh());
    Mesh plain;
    plain.name = "Plain";
    plain.points = { { 0.0F, 0.0F, 0.0F }, { 1.0F, 0.0F, 0.0F }, { 0.0F, 0.0F, -1.0F } };
    plain.counts = { 3 };
    plain.indices = { 0, 1, 2 };
    scene.meshes.push_back(plain);

    scene.nodes.push_back(nodeOf("Group", std::nullopt, { 1.0F, 2.0F, 3.0F }));
    scene.nodes.back().order = Node::Order::ZXY;
    scene.nodes.back().placement.rotation = glm::angleAxis(0.4F, glm::normalize(glm::vec3(1.0F, 2.0F, 3.0F)));
    scene.nodes.back().placement.scale = { 2.0F, 1.0F, 0.5F };
    // the panel is shared by two nodes, one of which has a child
    scene.nodes.push_back(nodeOf("Left", 0, { -1.0F, 0.0F, 0.0F }));
    scene.nodes.back().mesh = 0;
    scene.nodes.push_back(nodeOf("Right", 0, { 1.0F, 0.0F, 0.0F }));
    scene.nodes.back().mesh = 0;
    scene.nodes.push_back(nodeOf("Beneath", 2, { 0.0F, 1.0F, 0.0F }));
    scene.nodes.back().mesh = 1;
    scene.nodes.back().visible = false;
    scene.nodes.back().renders = false;
    scene.nodes.push_back(nodeOf("Guide", 0, { 0.0F, 0.0F, 4.0F }));
    scene.nodes.back().renders = false;

    scene.cameras.push_back({ .name = "Lens", .projection = Camera::Projection::Perspective, .yfov = 0.7F, .aspect = 16.0F / 9.0F,
        .magnification = glm::vec2(0.0F), .clipping = { 0.1F, 0.0F } });
    scene.cameras.push_back({ .name = "Plan", .projection = Camera::Projection::Orthographic, .yfov = 0.0F, .aspect = 0.0F,
        .magnification = { 4.0F, 3.0F }, .clipping = { 0.5F, 50.0F } });
    scene.nodes.push_back(nodeOf("Shot", std::nullopt, { 0.0F, 1.0F, 10.0F }));
    scene.nodes.back().camera = 0;
    scene.nodes.back().order = Node::Order::YXZ;
    scene.nodes.push_back(nodeOf("Above", std::nullopt, { 0.0F, 20.0F, 0.0F }));
    scene.nodes.back().camera = 1;

    scene.lights.push_back({ .name = "Bulb", .type = Light::Type::Point, .colour = { 1.0F, 0.9F, 0.8F }, .intensity = 25.0F });
    scene.lights.push_back({ .name = "Spot", .type = Light::Type::Spot, .colour = glm::vec3(1.0F), .intensity = 40.0F, .outerCone = 0.6F, .innerCone = 0.45F });
    scene.lights.push_back({ .name = "Sun", .type = Light::Type::Distant, .colour = { 1.0F, 1.0F, 0.9F }, .intensity = 3.0F });
    for (std::size_t light = 0; light < 3; light++) {
        scene.nodes.push_back(nodeOf(scene.lights[light].name + "Light", std::nullopt, { static_cast<float>(light), 5.0F, 0.0F }));
        scene.nodes.back().light = light;
    }

    Curves curves;
    curves.name = "Wires";
    curves.width = 0.05F;
    const std::vector<glm::vec3> square{ { 0.0F, 0.0F, 0.0F }, { 1.0F, 0.0F, 0.0F }, { 1.0F, 1.0F, 0.0F }, { 0.0F, 1.0F, 0.0F } };
    curves.curves.push_back({ .shape = v3d::curve::Poly{ square } });
    curves.curves.push_back({ .shape = v3d::curve::Poly{ square }, .closed = true });
    v3d::curve::Bezier bezier;
    for (const glm::vec3& point : square) {
        bezier.points.push_back({ .position = point, .left = point - glm::vec3(0.2F, 0.0F, 0.1F), .right = point + glm::vec3(0.2F, 0.0F, 0.1F),
            .leftType = v3d::curve::Handle::Free, .rightType = v3d::curve::Handle::Free });
    }
    curves.curves.push_back({ .shape = bezier });
    curves.curves.push_back({ .shape = bezier, .closed = true });
    curves.curves.push_back({ .shape = v3d::curve::CatmullRom{ square }, .closed = true });
    v3d::curve::Nurbs nurbs;
    nurbs.points = square;
    nurbs.weights = { 1.0F, 2.0F, 2.0F, 1.0F };
    curves.curves.push_back({ .shape = nurbs });
    v3d::curve::Nurbs loop;
    loop.points = square;
    curves.curves.push_back({ .shape = loop, .closed = true });
    scene.curves.push_back(curves);
    scene.nodes.push_back(nodeOf("Wiring", std::nullopt, { 0.0F, 0.0F, -3.0F }));
    scene.nodes.back().curves = 0;

    const std::size_t group = 0;
    const std::size_t shot = 5;
    const std::size_t plan = 6;
    const std::size_t spot = 8;
    const std::size_t bulb = 7;
    const std::size_t sun = 9;
    scene.channels.push_back(channelOf(group, Channel::Path::Translation, Channel::Interpolation::Linear, { 0.0F, 1.0F },
        { { 1.0F, 2.0F, 3.0F, 0.0F }, { 4.0F, 2.0F, 3.0F, 0.0F } }));
    scene.channels.push_back(channelOf(group, Channel::Path::Rotation, Channel::Interpolation::Linear, { 0.0F, 0.5F, 1.0F },
        { turn(0.4F, { 1.0F, 2.0F, 3.0F }), turn(2.5F, { 0.0F, 1.0F, 0.0F }), turn(-2.0F, { 1.0F, 0.0F, 1.0F }) }));
    scene.channels.push_back(channelOf(group, Channel::Path::Scale, Channel::Interpolation::Step, { 0.0F, 0.5F },
        { { 2.0F, 1.0F, 0.5F, 0.0F }, { 1.0F, 1.0F, 1.0F, 0.0F } }));
    Channel spline = channelOf(shot, Channel::Path::Yfov, Channel::Interpolation::CubicSpline, { 0.0F, 1.0F }, { glm::vec4(0.7F), glm::vec4(0.3F) });
    spline.inTangents = { glm::vec4(0.0F), glm::vec4(0.5F) };
    spline.outTangents = { glm::vec4(-0.5F), glm::vec4(0.0F) };
    scene.channels.push_back(spline);
    scene.channels.push_back(channelOf(shot, Channel::Path::Clipping, Channel::Interpolation::Linear, { 0.0F, 1.0F },
        { { 0.1F, 0.0F, 0.0F, 0.0F }, { 0.3F, 0.0F, 0.0F, 0.0F } }));
    scene.channels.push_back(channelOf(plan, Channel::Path::Magnification, Channel::Interpolation::Linear, { 0.0F, 1.0F },
        { { 4.0F, 3.0F, 0.0F, 0.0F }, { 8.0F, 6.0F, 0.0F, 0.0F } }));
    scene.channels.push_back(channelOf(spot, Channel::Path::Cone, Channel::Interpolation::Linear, { 0.0F, 1.0F },
        { { 0.6F, 0.45F, 0.0F, 0.0F }, { 0.3F, 0.1F, 0.0F, 0.0F } }));
    scene.channels.push_back(channelOf(bulb, Channel::Path::Colour, Channel::Interpolation::Linear, { 0.0F, 1.0F },
        { { 1.0F, 0.9F, 0.8F, 0.0F }, { 0.2F, 0.4F, 1.0F, 0.0F } }));
    scene.channels.push_back(channelOf(sun, Channel::Path::Intensity, Channel::Interpolation::Step, { 0.0F, 0.5F },
        { { 3.0F, 0.0F, 0.0F, 0.0F }, { 6.0F, 0.0F, 0.0F, 0.0F } }));
    return scene;
}

/**
 * Every node, mesh attribute, camera, light, curve and key reads back as it was written, in
 * every form, and every stage passes OpenUSD's validators.
 **/
BOOST_AUTO_TEST_CASE(usd_writes_every_part_of_a_scene_test) {
    roundTrip(everything(), "everything");
}

/**
 * Half a turn is written as 180 degrees in every order, whichever way the quaternion's rounding
 * falls. The other end of the range, -180, is the same turn, and a file that took it on one
 * processor and not on another would differ between them.
 **/
BOOST_AUTO_TEST_CASE(usd_writes_half_a_turn_as_a_positive_angle_test) {
    const float rounding = 4.0e-8F;
    Scene scene;
    for (const Node::Order order : { Node::Order::XYZ, Node::Order::XZY, Node::Order::YXZ, Node::Order::YZX, Node::Order::ZXY, Node::Order::ZYX }) {
        for (const float w : { -rounding, rounding }) {
            for (const float x : { -rounding, rounding }) {
                for (const float z : { -rounding, rounding }) {
                    Node node = nodeOf("Half" + std::to_string(scene.nodes.size()), std::nullopt, glm::vec3(0.0F));
                    node.order = order;
                    node.placement.rotation = glm::quat(w, x, 1.0F, z);
                    scene.nodes.push_back(node);
                }
            }
        }
    }
    const std::string path = writtenPath("half_turns.usda");
    writeFile(scene, path);

    const pxr::UsdStageRefPtr stage = pxr::UsdStage::Open(path);
    BOOST_REQUIRE(stage);
    for (const Node& node : scene.nodes) {
        BOOST_TEST_CONTEXT(node.name) {
            const pxr::UsdGeomXformable turned(stage->GetPrimAtPath(pxr::SdfPath("/root/" + node.name)));
            BOOST_REQUIRE(turned);
            bool resets = false;
            const std::vector<pxr::UsdGeomXformOp> operations = turned.GetOrderedXformOps(&resets);
            BOOST_REQUIRE_EQUAL(operations.size(), 3U);
            pxr::GfVec3f angles;
            BOOST_REQUIRE(operations[1].Get(&angles));
            for (std::size_t axis = 0; axis < 3; axis++) {
                BOOST_CHECK_GT(angles[axis], -179.0F);
            }
        }
    }
}

/**
 * A shared mesh is written once, beneath Prototypes, and each node that holds it holds an
 * instance of it in a marked child. It reads back once, and both nodes name it.
 **/
BOOST_AUTO_TEST_CASE(usd_writes_a_shared_mesh_once_as_instances_test) {
    const std::string path = writtenPath("shared.usda");
    writeFile(everything(), path);

    const pxr::UsdStageRefPtr stage = pxr::UsdStage::Open(path);
    BOOST_REQUIRE(stage);
    BOOST_CHECK(stage->GetPrimAtPath(pxr::SdfPath("/Prototypes")).IsAbstract());
    BOOST_CHECK(stage->GetPrimAtPath(pxr::SdfPath("/Prototypes/Panel/Panel")).IsA<pxr::UsdGeomMesh>());
    const pxr::UsdPrim left = stage->GetPrimAtPath(pxr::SdfPath("/root/Group/Left/Panel"));
    BOOST_REQUIRE(left);
    BOOST_CHECK(left.IsInstance());
    BOOST_CHECK(stage->GetPrimAtPath(pxr::SdfPath("/root/Group/Right/Panel")).IsInstance());
    BOOST_CHECK(stage->GetPrimAtPath(pxr::SdfPath("/root/Group/Right/Beneath")).IsA<pxr::UsdGeomMesh>());
    BOOST_CHECK_EQUAL(stage->GetDefaultPrim().GetPath().GetString(), "/root");

    const Scene scene = readFile(path).scene;
    const Node& leftNode = scene.nodes[nodeAt(scene, "Group/Left")];
    const Node& rightNode = scene.nodes[nodeAt(scene, "Group/Right")];
    BOOST_REQUIRE(leftNode.mesh && rightNode.mesh);
    BOOST_CHECK_EQUAL(*leftNode.mesh, *rightNode.mesh);
    BOOST_CHECK_EQUAL(scene.meshes.size(), 2U);
    BOOST_CHECK_EQUAL(scene.meshes[*leftNode.mesh].name, "Panel");
}

/**
 * A distant light is written with no angle, as the editor's has none, so its intensity is the
 * irradiance it gives and a renderer does not spread it over the sun's disc.
 **/
BOOST_AUTO_TEST_CASE(usd_writes_a_distant_light_with_no_angle_test) {
    const std::string path = writtenPath("distant.usda");
    writeFile(everything(), path);
    const pxr::UsdStageRefPtr stage = pxr::UsdStage::Open(path);
    BOOST_REQUIRE(stage);
    const pxr::UsdLuxDistantLight sun(stage->GetPrimAtPath(pxr::SdfPath("/root/SunLight")));
    BOOST_REQUIRE(sun);
    BOOST_CHECK(sun.GetAngleAttr().HasAuthoredValue());
    float angle = -1.0F;
    BOOST_REQUIRE(sun.GetAngleAttr().Get(&angle));
    BOOST_CHECK_EQUAL(angle, 0.0F);
    float intensity = 0.0F;
    BOOST_REQUIRE(sun.GetIntensityAttr().Get(&intensity));
    BOOST_CHECK_EQUAL(intensity, 3.0F);
}

/**
 * A scene with no materials is a stage with none, and binds nothing.
 **/
BOOST_AUTO_TEST_CASE(usd_a_scene_without_materials_has_no_surface_test) {
    const std::string path = writtenPath("bare.usda");
    writeFile(everything(), path);
    const pxr::UsdStageRefPtr stage = pxr::UsdStage::Open(path);
    BOOST_REQUIRE(stage);
    for (const pxr::UsdPrim& prim : stage->TraverseAll()) {
        BOOST_CHECK_MESSAGE(!prim.IsA<pxr::UsdShadeMaterial>() && !prim.HasAPI<pxr::UsdShadeMaterialBindingAPI>(), prim.GetPath().GetString());
    }
}

/**
 * Normals every corner of a point agrees on are written on the points. The first UV set is st
 * and the first colour displayColor with displayOpacity, and a set on the corners is indexed. The
 * mesh is not subdivided, and is seen from both sides.
 **/
BOOST_AUTO_TEST_CASE(usd_writes_primvars_as_usd_names_them_test) {
    const std::string path = writtenPath("primvars_written.usda");
    writeFile(everything(), path);
    const pxr::UsdStageRefPtr stage = pxr::UsdStage::Open(path);
    BOOST_REQUIRE(stage);
    const pxr::UsdGeomMesh mesh(stage->GetPrimAtPath(pxr::SdfPath("/Prototypes/Panel/Panel")));
    BOOST_REQUIRE(mesh);
    BOOST_CHECK(mesh.GetNormalsInterpolation() == pxr::UsdGeomTokens->vertex);
    const pxr::UsdGeomPrimvarsAPI primvars(mesh.GetPrim());
    const pxr::UsdGeomPrimvar st = primvars.GetPrimvar(pxr::TfToken("st"));
    BOOST_REQUIRE(st);
    BOOST_CHECK(st.IsIndexed());
    BOOST_CHECK(st.GetInterpolation() == pxr::UsdGeomTokens->faceVarying);
    BOOST_CHECK(primvars.GetPrimvar(pxr::TfToken("Detail_map")).GetInterpolation() == pxr::UsdGeomTokens->vertex);
    BOOST_CHECK(primvars.GetPrimvar(pxr::TfToken("displayColor")));
    BOOST_CHECK(primvars.GetPrimvar(pxr::TfToken("displayOpacity")));
    pxr::TfToken scheme;
    mesh.GetSubdivisionSchemeAttr().Get(&scheme);
    BOOST_CHECK(scheme == pxr::UsdGeomTokens->none);
    bool doubleSided = false;
    mesh.GetDoubleSidedAttr().Get(&doubleSided);
    BOOST_CHECK(doubleSided);
}

/**
 * Names USD refuses are made ones it takes, and siblings of the same name are told apart.
 **/
BOOST_AUTO_TEST_CASE(usd_writes_names_usd_takes_test) {
    Scene scene;
    for (const std::string name : { "Box 1", "Box 1", "1st", "", "Déjà" }) {
        scene.nodes.push_back(nodeOf(name, std::nullopt, glm::vec3(0.0F)));
    }
    const std::string path = writtenPath("names.usda");
    writeFile(scene, path);
    const Scene read = readFile(path).scene;
    BOOST_REQUIRE_EQUAL(read.nodes.size(), 5U);
    std::vector<std::string> names;
    names.reserve(read.nodes.size());
    for (const Node& node : read.nodes) {
        names.push_back(node.name);
    }
    for (const std::string name : { "Box_1", "Box_1_1", "_1st", "node", "Déjà" }) {
        BOOST_CHECK_MESSAGE(std::ranges::find(names, name) != names.end(), "no node is named " + name);
    }
}

/**
 * A stage measured in centimetres holds every length a hundred times larger, and reads back in
 * metres as it was written.
 **/
BOOST_AUTO_TEST_CASE(usd_writes_in_the_unit_given_test) {
    const Scene scene = everything();
    const std::string path = writtenPath("centimetres.usda");
    writeFile(scene, path, 0.01);

    const pxr::UsdStageRefPtr stage = pxr::UsdStage::Open(path);
    BOOST_REQUIRE(stage);
    BOOST_CHECK_CLOSE(pxr::UsdGeomGetStageMetersPerUnit(stage), 0.01, 0.0001);
    BOOST_CHECK(pxr::UsdGeomGetStageUpAxis(stage) == pxr::UsdGeomTokens->y);
    BOOST_CHECK_CLOSE(stage->GetTimeCodesPerSecond(), 30.0, 0.0001);
    BOOST_CHECK_CLOSE(stage->GetEndTimeCode(), 30.0, 0.0001);
    pxr::VtVec3fArray points;
    pxr::UsdGeomMesh(stage->GetPrimAtPath(pxr::SdfPath("/Prototypes/Panel/Panel"))).GetPointsAttr().Get(&points);
    BOOST_REQUIRE_EQUAL(points.size(), 5U);
    BOOST_CHECK_CLOSE(points[4][0], 200.0F, 0.0001F);

    const Scene read = readFile(path).scene;
    checkScene(read, scene, framesOf(scene));
    checkClose(read.timeline.rate, 30.0F);
    checkClose(read.timeline.end, 1.0F);
}

/**
 * A timeline from frame 1 to frame 49 at 24 frames a second starts at code 1 and ends at code
 * 49. It is given in seconds, and 49 / 24 as a float is not 49 when multiplied by 24 again.
 **/
BOOST_AUTO_TEST_CASE(usd_writes_a_timeline_on_its_own_frames_test) {
    Scene scene = everything();
    scene.timeline = { .rate = 24.0F, .start = 1.0F / 24.0F, .end = 49.0F / 24.0F };
    const std::string path = writtenPath("frames.usda");
    writeFile(scene, path);
    const pxr::UsdStageRefPtr stage = pxr::UsdStage::Open(path);
    BOOST_REQUIRE(stage);
    BOOST_CHECK_EQUAL(stage->GetStartTimeCode(), 1.0);
    BOOST_CHECK_EQUAL(stage->GetEndTimeCode(), 49.0);
}

/**
 * What a stage cannot hold is noted. That is a closed NURBS curve that is not a uniform cubic
 * B-spline, and keys on a camera the node does not have. A node that holds a camera beside its
 * mesh is noted too.
 **/
BOOST_AUTO_TEST_CASE(usd_notes_what_it_cannot_write_test) {
    Scene scene = everything();
    v3d::curve::Nurbs rational;
    rational.points = { glm::vec3(0.0F), glm::vec3(1.0F, 0.0F, 0.0F), glm::vec3(1.0F, 1.0F, 0.0F), glm::vec3(0.0F, 1.0F, 0.0F) };
    rational.weights = { 1.0F, 2.0F, 1.0F, 2.0F };
    scene.curves[0].curves.push_back({ .shape = rational, .closed = true });
    scene.channels.push_back(channelOf(1, Channel::Path::Yfov, Channel::Interpolation::Linear, { 0.0F }, { glm::vec4(1.0F) }));
    scene.nodes[1].camera = 0;
    const std::vector<std::string> notes = writeFile(scene, writtenPath("notes.usda"));
    BOOST_CHECK(hasNote(notes, "closed NURBS"));
    BOOST_CHECK(hasNote(notes, "node Left holds a camera beside another"));

    Scene keyed = everything();
    keyed.channels.push_back(channelOf(0, Channel::Path::Intensity, Channel::Interpolation::Linear, { 0.0F }, { glm::vec4(1.0F) }));
    BOOST_CHECK(hasNote(writeFile(keyed, writtenPath("keyed.usda")), "node Group is keyed on a camera or light it does not have"));
}

/**
 * A stage has one timeline, so each clip is left out with a note, and the scene's own keys are
 * written as they are with no clip.
 **/
BOOST_AUTO_TEST_CASE(usd_leaves_clips_out_test) {
    Scene scene = everything();
    BOOST_CHECK(!hasNote(writeFile(scene, writtenPath("clips_none.usda")), "the clip"));
    // the second lasts longer than the scene, and keys a node that the timeline does not
    scene.clips = { { .name = "Walk", .channels = scene.channels },
        { .name = "Turn", .channels = { channelOf(0, Channel::Path::Translation, Channel::Interpolation::Linear, { 0.0F, 90.0F }, { glm::vec4(0.0F), glm::vec4(1.0F) }) } } };

    const std::vector<std::string> notes = writeFile(scene, writtenPath("clips.usda"));

    BOOST_CHECK(hasNote(notes, "the clip Walk is left out, since a stage has one timeline"));
    BOOST_CHECK(hasNote(notes, "the clip Turn is left out"));
    BOOST_CHECK_EQUAL(textOf(writtenPath("clips.usda")), textOf(writtenPath("clips_none.usda")));
}

/**
 * A stage holds no constraints, so each is left out with a note and the rest of the stage is the
 * same.
 **/
BOOST_AUTO_TEST_CASE(usd_leaves_constraints_out_test) {
    Scene scene = everything();
    BOOST_CHECK(!hasNote(writeFile(scene, writtenPath("constraints_none.usda")), "the constraint"));
    scene.constraints = { .joints = { 0, 1 },
        .solvers = { boost::make_shared<const v3d::animation::constraint::Ik>(v3d::animation::constraint::Ik::Settings{ .name = "leg", .first = 0, .target = 1 }) } };

    const std::vector<std::string> notes = writeFile(scene, writtenPath("constraints.usda"));

    BOOST_CHECK(hasNote(notes, "the constraint leg is left out, since a stage holds none"));
    BOOST_CHECK_EQUAL(textOf(writtenPath("constraints.usda")), textOf(writtenPath("constraints_none.usda")));
}

BOOST_AUTO_TEST_CASE(usd_refuses_what_it_cannot_write_test) {
    const auto wrongExtension = v3d::interchange::usd::write(Scene{}, writtenPath("scene.obj"));
    BOOST_REQUIRE(!wrongExtension);
    BOOST_CHECK_NE(wrongExtension.error().describe().find(".usda"), std::string::npos);
    BOOST_CHECK(!v3d::interchange::usd::write(Scene{}, writtenPath("scene.usda"), 0.0));
}

/**
 * The root the writer makes is marked as its own, and is not read as a node. It has no mark of
 * Blender's, since Blender's importer drops a root with one and leaves the stage unturned.
 **/
BOOST_AUTO_TEST_CASE(usd_marks_its_root_as_made_by_the_writer_test) {
    const std::string path = writtenPath("root.usda");
    writeFile(everything(), path);
    const pxr::UsdStageRefPtr stage = pxr::UsdStage::Open(path);
    BOOST_REQUIRE(stage);
    const pxr::UsdPrim root = stage->GetPrimAtPath(pxr::SdfPath("/root"));
    const pxr::VtValue mark = root.GetCustomDataByKey(pxr::TfToken("vertical3d:generated"));
    BOOST_CHECK(mark.IsHolding<bool>() && mark.UncheckedGet<bool>());
    BOOST_CHECK(!root.HasCustomDataKey(pxr::TfToken("Blender:generated")));
    const Scene read = readFile(path).scene;
    BOOST_CHECK(std::ranges::none_of(read.nodes, [](const Node& node) { return node.name == "root"; }));
}

};  // namespace
