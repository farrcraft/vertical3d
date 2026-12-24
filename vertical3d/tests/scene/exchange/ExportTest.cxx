/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Curve.h>
#include <api/brep/Assign.h>
#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/Layer.h>
#include <api/brep/Primitives.h>
#include <api/brep/Slots.h>
#include <api/curve/Curves.h>
#include <api/curve/Poly.h>
#include <api/interchange/Channel.h>
#include <api/interchange/gltf/Gltf.h>
#include <api/interchange/Imported.h>
#include <api/interchange/Mesh.h>
#include <api/interchange/mesh/Attribute.h>
#include <api/interchange/mesh/Crease.h>
#include <api/interchange/mesh/PointCrease.h>
#include <api/interchange/mesh/Slot.h>
#include <api/interchange/Node.h>
#include <api/interchange/Scene.h>
#include <api/interchange/usd/Usd.h>
#include <api/material/Id.h>
#include <api/material/Material.h>
#include <api/material/tests/Required.h>
#include <api/material/Texture.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/exchange/Export.h>
#include <vertical3d/src/scene/exchange/Import.h>
#include <vertical3d/src/scene/item/Camera.h>
#include <vertical3d/src/scene/item/Curve.h>
#include <vertical3d/src/scene/item/Group.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Light.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Properties.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/scene/Units.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <tuple>
#include <variant>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>

#include <glm/ext/quaternion_float.hpp>
#include <glm/geometric.hpp>
#include <glm/mat4x4.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace {

namespace scene = v3d::editor::scene;
namespace item = v3d::editor::scene::item;
using v3d::animation::Curve;
using v3d::interchange::Channel;

const float TOLERANCE = 0.0001F;

void checkVector(const glm::vec4& actual, const glm::vec4& expected) {
    BOOST_CHECK_SMALL(actual.x - expected.x, TOLERANCE);
    BOOST_CHECK_SMALL(actual.y - expected.y, TOLERANCE);
    BOOST_CHECK_SMALL(actual.z - expected.z, TOLERANCE);
    BOOST_CHECK_SMALL(actual.w - expected.w, TOLERANCE);
}

void checkMatrix(const glm::mat4& actual, const glm::mat4& expected) {
    for (glm::length_t column = 0; column < 4; column++) {
        checkVector(actual[column], expected[column]);
    }
}

Curve::Key key(float frame, float value, Curve::Interpolation interpolation) {
    return { .frame = frame, .value = value, .interpolation = interpolation, .in = 0.0F, .out = 0.0F, .automatic = false };
}

Curve::Key bezier(float frame, float value, float in, float out) {
    return { .frame = frame, .value = value, .interpolation = Curve::Interpolation::Bezier, .in = in, .out = out, .automatic = false };
}

/**
 * A channel's value at a time, played as a reader plays it. A rotation's linear keys are
 * blended and normalised, which is close enough to a slerp between keys a frame apart.
 **/
glm::vec4 play(const Channel& channel, float time) {
    if (time <= channel.times.front()) {
        return channel.values.front();
    }
    if (time >= channel.times.back()) {
        return channel.values.back();
    }
    const auto after = static_cast<std::size_t>(std::upper_bound(channel.times.begin(), channel.times.end(), time) - channel.times.begin());
    const std::size_t before = after - 1;
    const float span = channel.times[after] - channel.times[before];
    const float along = (time - channel.times[before]) / span;
    switch (channel.interpolation) {
        case Channel::Interpolation::Step:
            return channel.values[before];
        case Channel::Interpolation::Linear:
            return channel.values[before] + ((channel.values[after] - channel.values[before]) * along);
        case Channel::Interpolation::CubicSpline:
            break;
    }
    const float squared = along * along;
    const float cubed = squared * along;
    return (((2.0F * cubed) - (3.0F * squared) + 1.0F) * channel.values[before]) +
        ((cubed - (2.0F * squared) + along) * span * channel.outTangents[before]) +
        (((-2.0F * cubed) + (3.0F * squared)) * channel.values[after]) + ((cubed - squared) * span * channel.inTangents[after]);
}

const Channel* find(const v3d::interchange::Scene& exported, std::size_t node, Channel::Path path) {
    const auto found = std::ranges::find_if(exported.channels, [node, path](const Channel& each) { return each.node == node && each.path == path; });
    return found == exported.channels.end() ? nullptr : &*found;
}

boost::shared_ptr<item::Item> named(const scene::Scene& scene, const std::string& name) {
    const auto found = std::ranges::find_if(scene.items(), [&name](const boost::shared_ptr<item::Item>& each) { return each->name() == name; });
    return found == scene.items().end() ? boost::shared_ptr<item::Item>() : *found;
}

/**
 * The items an import made, put into a scene of the timeline given, as the import command puts
 * them.
 **/
void putInto(scene::Scene* into, const scene::exchange::Import& imported) {
    std::vector<unsigned int> ids;
    for (std::size_t index = 0; index < imported.items.size(); index++) {
        ids.push_back(into->add(imported.items[index]));
        if (imported.parents[index]) {
            into->parent(ids.back(), ids[*imported.parents[index]]);
        }
        for (const auto& [path, curve] : imported.curves[index]) {
            into->curve(ids.back(), path, curve);
        }
    }
}

/**
 * The creases of a mesh in a fixed order, since an edge's crease is found from either of its
 * half edges.
 **/
std::vector<std::tuple<std::uint32_t, std::uint32_t, float>> creasesOf(const v3d::interchange::Mesh& mesh) {
    std::vector<std::tuple<std::uint32_t, std::uint32_t, float>> found;
    found.reserve(mesh.creases.size());
    for (const v3d::interchange::mesh::Crease& crease : mesh.creases) {
        found.emplace_back(std::min(crease.from, crease.to), std::max(crease.from, crease.to), crease.sharpness);
    }
    std::ranges::sort(found);
    return found;
}

BOOST_AUTO_TEST_SUITE(export_test)

/**
 * Each item becomes one node of its kind, parents first, keeping its name, its flags and its
 * rotation order. Items that share a geometry name one mesh.
 **/
BOOST_AUTO_TEST_CASE(items_become_nodes) {
    scene::Scene made;
    const boost::shared_ptr<v3d::brep::BRep> cube = v3d::brep::cube();
    const auto rig = boost::make_shared<item::Group>();
    rig->name("rig");
    const auto left = boost::make_shared<item::Mesh>(cube);
    left->name("left");
    left->order(item::Item::Order::ZXY);
    left->shown({ .views = true, .renders = false });
    const auto right = boost::make_shared<item::Mesh>(cube);
    right->name("right");
    const auto shot = boost::make_shared<item::Camera>();
    shot->name("shot");
    const auto lamp = boost::make_shared<item::Light>();
    lamp->name("lamp");
    const auto path = boost::make_shared<v3d::curve::Curves>();
    std::ignore = path->add({ .shape = v3d::curve::Poly{ { glm::vec3(0, 0, 0), glm::vec3(1, 0, 0) } } });
    const auto line = boost::make_shared<item::Curve>(path);
    line->name("line");
    line->style({ .renders = true, .width = 0.5F });
    // the rig is added last, so its children are in the scene before it
    const unsigned int leftId = made.add(left);
    const unsigned int rightId = made.add(right);
    made.add(shot);
    made.add(lamp);
    made.add(line);
    const unsigned int rigId = made.add(rig);
    made.parent(leftId, rigId);
    made.parent(rightId, rigId);

    const scene::exchange::Export exported = scene::exchange::exportScene(made, {});

    const v3d::interchange::Scene& written = exported.scene;
    BOOST_REQUIRE_EQUAL(written.nodes.size(), 6U);
    for (std::size_t index = 0; index < written.nodes.size(); index++) {
        BOOST_CHECK(!written.nodes[index].parent || *written.nodes[index].parent < index);
    }
    std::vector<std::string> names;
    names.reserve(written.nodes.size());
    for (const v3d::interchange::Node& node : written.nodes) {
        names.push_back(node.name);
    }
    BOOST_CHECK((names == std::vector<std::string>{ "shot", "lamp", "line", "rig", "left", "right" }));
    BOOST_CHECK(written.nodes[0].camera.has_value());
    BOOST_CHECK(written.nodes[1].light.has_value());
    BOOST_REQUIRE(written.nodes[2].curves.has_value());
    BOOST_CHECK_EQUAL(written.curves[*written.nodes[2].curves].curves.size(), 1U);
    BOOST_CHECK_EQUAL(written.curves[*written.nodes[2].curves].width, 0.5F);
    BOOST_CHECK(!written.nodes[3].mesh && !written.nodes[3].camera && !written.nodes[3].light && !written.nodes[3].curves);
    BOOST_CHECK_EQUAL(*written.nodes[4].parent, 3U);
    BOOST_CHECK_EQUAL(*written.nodes[5].parent, 3U);
    BOOST_CHECK(written.nodes[4].order == v3d::interchange::Node::Order::ZXY);
    BOOST_CHECK(written.nodes[5].order == v3d::interchange::Node::Order::XYZ);
    BOOST_CHECK(written.nodes[4].visible && !written.nodes[4].renders);
    BOOST_CHECK(written.nodes[5].visible && written.nodes[5].renders);
    // the cube is written once, and both nodes name it
    BOOST_REQUIRE_EQUAL(written.meshes.size(), 1U);
    BOOST_CHECK_EQUAL(*written.nodes[4].mesh, 0U);
    BOOST_CHECK_EQUAL(*written.nodes[5].mesh, 0U);
    BOOST_CHECK(exported.notes.empty());
}

/**
 * A mesh has its geometry's slots, each with the scene's material that the item wears in it, and
 * each face its slot's number. Items that show one geometry share a mesh where they wear the same
 * materials, and each other choice of materials is a mesh of its own.
 **/
BOOST_AUTO_TEST_CASE(a_mesh_keeps_its_slots_and_their_materials) {
    const boost::shared_ptr<v3d::brep::BRep> cube = v3d::brep::cube();
    BOOST_REQUIRE(v3d::brep::addSlot(*cube, "body").has_value());
    BOOST_REQUIRE(v3d::brep::addSlot(*cube, "trim").has_value());
    BOOST_REQUIRE(v3d::brep::setSlot(*cube, { 0 }, 1).has_value());
    BOOST_REQUIRE(v3d::brep::setSlot(*cube, { 1 }, 0).has_value());
    scene::Scene made;
    v3d::material::Material paint = v3d::material::Material::make("Paint");
    v3d::material::test::required(paint.surface).inputs.emplace("base_color", v3d::material::Texture{ .file = "textures/paint.png" });
    const v3d::material::Material brass = v3d::material::Material::make("Brass");
    made.add(paint);
    made.add(brass);
    const auto place = [&made, &cube](const char* name, const v3d::material::Id& body, const v3d::material::Id& trim) {
        const boost::shared_ptr<item::Mesh> mesh = boost::make_shared<item::Mesh>(cube);
        mesh->name(name);
        mesh->materials({ { "body", body }, { "trim", trim } });
        made.add(mesh);
    };
    place("One", paint.id, brass.id);
    place("Two", brass.id, brass.id);
    place("Three", paint.id, brass.id);

    const scene::exchange::Export exported = scene::exchange::exportScene(made, {});

    BOOST_CHECK(exported.notes.empty());
    const v3d::interchange::Scene& written = exported.scene;
    BOOST_REQUIRE_EQUAL(written.materials.size(), 2U);
    // the scene keeps its materials in the order of their names
    BOOST_CHECK_EQUAL(written.materials[1].name, "Paint");
    const auto& texture = std::get<v3d::material::Texture>(v3d::material::test::required(written.materials[1].surface).inputs.at("base_color"));
    BOOST_CHECK_EQUAL(texture.file, boost::filesystem::absolute("textures/paint.png").generic_string());
    BOOST_REQUIRE_EQUAL(written.meshes.size(), 2U);
    using Slot = v3d::interchange::mesh::Slot;
    BOOST_CHECK((written.meshes[0].slots == std::vector<Slot>{ { "body", 1U }, { "trim", 0U } }));
    BOOST_CHECK((written.meshes[1].slots == std::vector<Slot>{ { "body", 0U }, { "trim", 0U } }));
    const std::int32_t none = v3d::interchange::Mesh::NO_SLOT;
    BOOST_CHECK((written.meshes[0].faceSlots == std::vector<std::int32_t>{ 1, 0, none, none, none, none }));
    BOOST_CHECK(written.meshes[0].others.empty());
    BOOST_CHECK(written.nodes[0].mesh == 0U && written.nodes[1].mesh == 1U && written.nodes[2].mesh == 0U);
}

/**
 * A mesh's faces are wound counter-clockwise, so each one's normal points out of the cube. Its
 * corners carry the normals they are lit by and its UVs, and a colour stays on the points that
 * hold it. The creases are on their edges and points. Any other layer is carried on its part, and
 * a layer on edges that is not a crease is noted.
 **/
BOOST_AUTO_TEST_CASE(a_mesh_keeps_its_attributes) {
    const boost::shared_ptr<v3d::brep::BRep> cube = v3d::brep::cube();
    std::ignore = v3d::brep::setColor(*cube, v3d::brep::Domain::Point, { 0 }, glm::vec4(1, 0, 0, 1));
    std::ignore = v3d::brep::setCrease(*cube, v3d::brep::Domain::Edge, { 0 }, 2.0F);
    std::ignore = v3d::brep::setCrease(*cube, v3d::brep::Domain::Point, { 1 }, 3.0F);
    std::ignore = cube->attributes().add("weight", v3d::brep::Domain::Point, v3d::brep::Type::Float, cube->vertexCount());
    std::ignore = cube->attributes().add("marked", v3d::brep::Domain::Face, v3d::brep::Type::Bool, cube->faceCount());
    std::ignore = cube->attributes().add("seam", v3d::brep::Domain::Edge, v3d::brep::Type::Bool, cube->fullEdgeCount());
    scene::Scene made;
    made.add(boost::make_shared<item::Mesh>(cube));

    const scene::exchange::Export exported = scene::exchange::exportScene(made, {});

    BOOST_REQUIRE_EQUAL(exported.scene.meshes.size(), 1U);
    const v3d::interchange::Mesh& mesh = exported.scene.meshes.front();
    BOOST_CHECK_EQUAL(mesh.points.size(), cube->vertexCount());
    BOOST_CHECK_EQUAL(mesh.counts.size(), cube->faceCount());
    glm::vec3 centre(0.0F);
    for (const glm::vec3& point : mesh.points) {
        centre += point / static_cast<float>(mesh.points.size());
    }
    BOOST_REQUIRE(mesh.normals);
    const v3d::interchange::mesh::Attribute<glm::vec3>& normals = *mesh.normals;
    BOOST_CHECK(normals.domain == v3d::interchange::mesh::Domain::Corner);
    BOOST_REQUIRE_EQUAL(normals.values.size(), mesh.indices.size());
    std::size_t corner = 0;
    for (const std::uint32_t count : mesh.counts) {
        const glm::vec3 first = mesh.points[mesh.indices[corner]];
        const glm::vec3 second = mesh.points[mesh.indices[corner + 1]];
        const glm::vec3 third = mesh.points[mesh.indices[corner + 2]];
        const glm::vec3 out = glm::normalize(glm::cross(second - first, third - first));
        BOOST_CHECK_GT(glm::dot(out, first - centre), 0.0F);
        // a primitive's faces are flat, so each corner is lit by its face's normal
        for (std::uint32_t each = 0; each < count; each++) {
            BOOST_CHECK_SMALL(glm::length(normals.values[corner + each] - out), TOLERANCE);
        }
        corner += count;
    }
    BOOST_REQUIRE_EQUAL(mesh.uvs.size(), 1U);
    BOOST_CHECK_EQUAL(mesh.uvs.front().name, "uv");
    BOOST_CHECK(mesh.uvs.front().domain == v3d::interchange::mesh::Domain::Corner);
    BOOST_CHECK_EQUAL(mesh.uvs.front().values.size(), mesh.indices.size());
    BOOST_REQUIRE_EQUAL(mesh.colors.size(), 1U);
    BOOST_CHECK(mesh.colors.front().domain == v3d::interchange::mesh::Domain::Point);
    BOOST_CHECK(mesh.colors.front().values.front() == glm::vec4(1, 0, 0, 1));
    BOOST_REQUIRE_EQUAL(mesh.creases.size(), 1U);
    BOOST_CHECK_EQUAL(mesh.creases.front().sharpness, 2.0F);
    BOOST_REQUIRE_EQUAL(mesh.pointCreases.size(), 1U);
    BOOST_CHECK(mesh.pointCreases.front() == (v3d::interchange::mesh::PointCrease{ .point = 1, .sharpness = 3.0F }));
    BOOST_REQUIRE_EQUAL(mesh.others.size(), 2U);
    const auto* weight = std::get_if<v3d::interchange::mesh::Attribute<float>>(mesh.others.data());
    BOOST_REQUIRE(weight);
    BOOST_CHECK_EQUAL(weight->name, "weight");
    BOOST_CHECK(weight->domain == v3d::interchange::mesh::Domain::Point);
    BOOST_CHECK_EQUAL(weight->values.size(), mesh.points.size());
    const auto* marked = std::get_if<v3d::interchange::mesh::Attribute<bool>>(&mesh.others[1]);
    BOOST_REQUIRE(marked);
    BOOST_CHECK(marked->domain == v3d::interchange::mesh::Domain::Face);
    BOOST_CHECK_EQUAL(marked->values.size(), mesh.counts.size());
    BOOST_REQUIRE_EQUAL(exported.notes.size(), 1U);
    BOOST_CHECK(exported.notes.front().find("seam") != std::string::npos);
}

/**
 * Curves that a channel can hold exactly are written as their keys. Step keys are a step channel
 * and linear keys a linear one. A mix of linear and Bezier keys is a cubic spline, which plays as
 * the curves do between the keys.
 **/
BOOST_AUTO_TEST_CASE(keys_are_kept_when_a_channel_holds_them) {
    scene::Scene made;
    const auto box = boost::make_shared<item::Mesh>(v3d::brep::cube());
    box->name("box");
    const auto lamp = boost::make_shared<item::Light>();
    lamp->name("lamp");
    lamp->emission({ .type = item::Light::Type::Spot });
    const unsigned int boxId = made.add(box);
    const unsigned int lampId = made.add(lamp);
    made.curve(boxId, "translation.x", Curve({ key(1, 0, Curve::Interpolation::Linear), key(11, 5, Curve::Interpolation::Linear) }));
    made.curve(boxId, "translation.y", Curve({ key(1, 2, Curve::Interpolation::Linear), key(11, -2, Curve::Interpolation::Linear) }));
    // a curve of one key holds its value, which any channel holds
    made.curve(boxId, "translation.z", Curve({ key(4, 7, Curve::Interpolation::Bezier) }));
    made.curve(boxId, "scale.x", Curve({ key(1, 1, Curve::Interpolation::Step), key(5, 2, Curve::Interpolation::Step), key(9, 3, Curve::Interpolation::Step) }));
    made.curve(lampId, "emission.cone", Curve({ bezier(1, 0.5F, 0.0F, 0.02F), key(7, 0.8F, Curve::Interpolation::Linear), bezier(13, 0.6F, -0.01F, 0.0F) }));
    made.curve(lampId, "emission.delta", Curve({ key(1, 0.1F, Curve::Interpolation::Linear), bezier(7, 0.2F, 0.005F, -0.01F), key(13, 0.1F, Curve::Interpolation::Linear) }));
    made.curve(lampId, "emission.intensity", Curve({ bezier(1, 1.0F, 0.0F, 0.5F), bezier(7, 4.0F, 0.0F, 0.0F) }));

    const scene::exchange::Export exported = scene::exchange::exportScene(made, {});

    const float rate = made.timeline().rate;
    const Channel* move = find(exported.scene, 0, Channel::Path::Translation);
    BOOST_REQUIRE(move != nullptr);
    BOOST_CHECK(move->interpolation == Channel::Interpolation::Linear);
    BOOST_REQUIRE_EQUAL(move->times.size(), 2U);
    BOOST_CHECK_SMALL(move->times[0] - (1.0F / rate), TOLERANCE);
    BOOST_CHECK_SMALL(move->times[1] - (11.0F / rate), TOLERANCE);
    checkVector(move->values[0], glm::vec4(0, 2, 7, 0));
    checkVector(move->values[1], glm::vec4(5, -2, 7, 0));
    const Channel* grow = find(exported.scene, 0, Channel::Path::Scale);
    BOOST_REQUIRE(grow != nullptr);
    BOOST_CHECK(grow->interpolation == Channel::Interpolation::Step);
    BOOST_CHECK_EQUAL(grow->times.size(), 3U);
    BOOST_CHECK(find(exported.scene, 0, Channel::Path::Rotation) == nullptr);

    const Channel* cone = find(exported.scene, 1, Channel::Path::Cone);
    const Channel* power = find(exported.scene, 1, Channel::Path::Intensity);
    BOOST_REQUIRE(cone != nullptr);
    BOOST_REQUIRE(power != nullptr);
    BOOST_CHECK(cone->interpolation == Channel::Interpolation::CubicSpline);
    BOOST_CHECK_EQUAL(cone->times.size(), 3U);
    BOOST_CHECK(power->interpolation == Channel::Interpolation::CubicSpline);
    // between the keys and beyond them, each channel plays as the curves it is made from
    for (int quarter = 0; quarter <= 56; quarter++) {
        const float frame = static_cast<float>(quarter) / 4.0F;
        const scene::Pose placed = made.evaluate(frame).pose(*box);
        const scene::Pose lit = made.evaluate(frame).pose(*lamp);
        checkVector(play(*move, frame / rate), glm::vec4(placed.placement.position, 0.0F));
        checkVector(play(*grow, frame / rate), glm::vec4(placed.placement.scale, 0.0F));
        checkVector(play(*cone, frame / rate), glm::vec4(lit.emission.cone, lit.emission.cone - lit.emission.delta, 0, 0));
        BOOST_CHECK_SMALL(play(*power, frame / rate).x - lit.emission.intensity, TOLERANCE);
    }
}

/**
 * A channel whose curves are keyed on different frames, or by a step and a line on one segment,
 * is the part's value on every frame from its first key to its last. Every rotation is sampled
 * too, as a quaternion.
 **/
BOOST_AUTO_TEST_CASE(other_keys_are_sampled_on_every_frame) {
    scene::Scene made;
    const auto box = boost::make_shared<item::Mesh>(v3d::brep::cube());
    const unsigned int boxId = made.add(box);
    made.curve(boxId, "translation.x", Curve({ key(1, 0, Curve::Interpolation::Linear), key(5, 4, Curve::Interpolation::Linear) }));
    made.curve(boxId, "translation.y", Curve({ key(1, 0, Curve::Interpolation::Bezier), key(9, 4, Curve::Interpolation::Bezier) }));
    made.curve(boxId, "scale.x", Curve({ key(1, 1, Curve::Interpolation::Step), key(5, 2, Curve::Interpolation::Step) }));
    made.curve(boxId, "scale.y", Curve({ key(1, 1, Curve::Interpolation::Linear), key(5, 2, Curve::Interpolation::Linear) }));
    made.curve(boxId, "rotation.y", Curve({ key(2, 0, Curve::Interpolation::Linear), key(6, 270, Curve::Interpolation::Linear) }));

    const scene::exchange::Export exported = scene::exchange::exportScene(made, {});

    const float rate = made.timeline().rate;
    const Channel* move = find(exported.scene, 0, Channel::Path::Translation);
    BOOST_REQUIRE(move != nullptr);
    BOOST_CHECK(move->interpolation == Channel::Interpolation::Linear);
    BOOST_CHECK_EQUAL(move->times.size(), 9U);
    const Channel* grow = find(exported.scene, 0, Channel::Path::Scale);
    BOOST_REQUIRE(grow != nullptr);
    BOOST_CHECK_EQUAL(grow->times.size(), 5U);
    const Channel* turn = find(exported.scene, 0, Channel::Path::Rotation);
    BOOST_REQUIRE(turn != nullptr);
    BOOST_CHECK(turn->interpolation == Channel::Interpolation::Linear);
    BOOST_REQUIRE_EQUAL(turn->times.size(), 5U);
    for (std::size_t index = 0; index < turn->times.size(); index++) {
        const float frame = 2.0F + static_cast<float>(index);
        BOOST_CHECK_SMALL(turn->times[index] - (frame / rate), TOLERANCE);
        const glm::quat expected = made.evaluate(frame).pose(*box).placement.rotation;
        const glm::vec4& value = turn->values[index];
        BOOST_CHECK_SMALL(std::fabs(glm::dot(glm::quat(value.w, value.x, value.y, value.z), expected)) - 1.0F, TOLERANCE);
        // each sample is on the side of its neighbour, so the rotation turns the short way
        if (index > 0) {
            BOOST_CHECK_GT(glm::dot(value, turn->values[index - 1]), 0.0F);
        }
    }
}

/**
 * The angle of a camera is written from bottom to top. That is the editor's angle for a picture
 * as wide as it is tall or wider, and no sum of it for a taller one. Its keys are kept only for
 * the first.
 **/
BOOST_AUTO_TEST_CASE(a_lens_angle_is_from_bottom_to_top) {
    for (const glm::uvec2 size : { glm::uvec2(640, 480), glm::uvec2(480, 640) }) {
        scene::Scene made;
        made.renderSettings({ .size = size });
        const auto shot = boost::make_shared<item::Camera>();
        const unsigned int shotId = made.add(shot);
        made.curve(shotId, "lens.fov", Curve({ key(1, 30, Curve::Interpolation::Linear), key(4, 60, Curve::Interpolation::Linear) }));

        const scene::exchange::Export exported = scene::exchange::exportScene(made, {});

        const float aspect = static_cast<float>(size.x) / static_cast<float>(size.y);
        BOOST_REQUIRE_EQUAL(exported.scene.cameras.size(), 1U);
        BOOST_CHECK_SMALL(exported.scene.cameras.front().aspect - aspect, TOLERANCE);
        BOOST_CHECK_SMALL(exported.scene.cameras.front().magnification.x - aspect, TOLERANCE);
        const Channel* angle = find(exported.scene, 0, Channel::Path::Yfov);
        BOOST_REQUIRE(angle != nullptr);
        BOOST_CHECK_EQUAL(angle->times.size(), aspect >= 1.0F ? 2U : 4U);
        for (std::size_t index = 0; index < angle->times.size(); index++) {
            const float fov = made.evaluate(angle->times[index] * made.timeline().rate).pose(*shot).lens.fov;
            BOOST_CHECK_SMALL(angle->values[index].x - item::vertical(glm::radians(fov), aspect), TOLERANCE);
        }
    }
}

/**
 * Every length is put into metres from the scene's unit.
 **/
BOOST_AUTO_TEST_CASE(lengths_are_in_metres) {
    scene::Scene made;
    made.length(scene::Length::Centimetre);
    const auto box = boost::make_shared<item::Mesh>(v3d::brep::cube());
    box->placement({ .position = glm::vec3(100, 0, 0) });
    const unsigned int boxId = made.add(box);
    made.curve(boxId, "translation.y", Curve({ key(1, 0, Curve::Interpolation::Linear), key(5, 200, Curve::Interpolation::Linear) }));
    const auto shot = boost::make_shared<item::Camera>();
    made.add(shot);

    const scene::exchange::Export exported = scene::exchange::exportScene(made, {});

    const v3d::interchange::Scene& written = exported.scene;
    BOOST_CHECK_SMALL(written.nodes[0].placement.position.x - 1.0F, TOLERANCE);
    const glm::vec3 corner = box->geometry()->vertex(0)->point();
    BOOST_CHECK_SMALL(glm::length(written.meshes[0].points[0] - (corner * 0.01F)), TOLERANCE);
    const Channel* move = find(written, 0, Channel::Path::Translation);
    BOOST_REQUIRE(move != nullptr);
    BOOST_CHECK_SMALL(move->values[1].y - 2.0F, TOLERANCE);
    BOOST_CHECK_SMALL(written.cameras[0].clipping.x - (item::Camera::defaultNear * 0.01F), TOLERANCE);
}

/**
 * A scene in centimetres at 30 frames a second. A camera sits between a rotated parent and a
 * child, with keys on each and on its angle, near distance and extent. A spot light is keyed on
 * its colour, intensity, cone and soft edge. A smooth, painted, creased cylinder is shared by
 * two items.
 **/
void fillRoundTrip(scene::Scene* into) {
    scene::Scene& made = *into;
    made.length(scene::Length::Centimetre);
    made.timeline({ .rate = 30.0F, .start = 1, .end = 24, .frame = 1 });

    const boost::shared_ptr<v3d::brep::BRep> cylinder = v3d::brep::cylinder();
    std::vector<v3d::brep::Index> faces(cylinder->faceCount());
    for (v3d::brep::Index face = 0; face < faces.size(); face++) {
        faces[face] = face;
    }
    std::ignore = v3d::brep::setFlat(*cylinder, faces, false);
    std::ignore = v3d::brep::setColor(*cylinder, v3d::brep::Domain::Face, { 0, 2 }, glm::vec4(0, 1, 0, 1));
    std::ignore = v3d::brep::setCrease(*cylinder, v3d::brep::Domain::Edge, { 1, 3 }, 4.0F);

    const auto rig = boost::make_shared<item::Group>();
    rig->name("rig");
    rig->order(item::Item::Order::ZYX);
    rig->placement({ .position = glm::vec3(10, 0, -5), .rotation = scene::fromEuler(glm::vec3(10, 20, 30), item::Item::Order::ZYX) });
    const auto shot = boost::make_shared<item::Camera>();
    shot->name("shot");
    shot->placement({ .position = glm::vec3(0, 50, 0) });
    const auto held = boost::make_shared<item::Mesh>(cylinder);
    held->name("held");
    held->placement({ .position = glm::vec3(0, 0, 30), .scale = glm::vec3(2, 1, 1) });
    const auto twin = boost::make_shared<item::Mesh>(cylinder);
    twin->name("twin");
    const auto lamp = boost::make_shared<item::Light>();
    lamp->name("lamp");
    lamp->emission({ .type = item::Light::Type::Spot, .colour = glm::vec3(1, 0.5F, 0.25F), .intensity = 3.0F });

    const unsigned int rigId = made.add(rig);
    const unsigned int shotId = made.add(shot);
    const unsigned int heldId = made.add(held);
    made.add(twin);
    const unsigned int lampId = made.add(lamp);
    made.parent(shotId, rigId);
    made.parent(heldId, shotId);
    made.curve(shotId, "rotation.y", Curve({ key(1, 0, Curve::Interpolation::Linear), key(12, 90, Curve::Interpolation::Linear) }));
    made.curve(shotId, "lens.fov", Curve({ bezier(1, 40, 0, 1), bezier(24, 60, 0.5F, 0) }));
    made.curve(heldId, "translation.x", Curve({ bezier(1, 0, 0, 3), key(10, 20, Curve::Interpolation::Linear), bezier(20, 5, -1, 0) }));
    made.curve(heldId, "translation.z", Curve({ key(1, 30, Curve::Interpolation::Linear), bezier(10, 40, 2, -2), key(20, 30, Curve::Interpolation::Linear) }));
    made.curve(lampId, "emission.green", Curve({ key(4, 0.5F, Curve::Interpolation::Step), key(8, 1.0F, Curve::Interpolation::Step) }));
    made.curve(lampId, "emission.intensity", Curve({ key(1, 3, Curve::Interpolation::Linear), key(24, 6, Curve::Interpolation::Linear) }));
    made.curve(lampId, "emission.cone", Curve({ bezier(2, 0.4F, 0, 0.01F), bezier(20, 0.7F, 0, 0) }));
    made.curve(lampId, "emission.delta", Curve({ bezier(2, 0.05F, 0, 0), bezier(20, 0.2F, 0.01F, 0) }));
    made.curve(shotId, "lens.near", Curve({ key(1, 1, Curve::Interpolation::Linear), key(12, 5, Curve::Interpolation::Linear) }));
    made.curve(shotId, "lens.extent", Curve({ key(1, 2, Curve::Interpolation::Step), key(6, 3, Curve::Interpolation::Step) }));
}

/**
 * Every item of a scene read back is where it was at every half frame, or every frame, with its
 * lens and its emission.
 *
 * @param extent whether the lens's extent is compared, which glTF cannot key on a perspective
 *        camera
 * @param halves whether half frames are compared too, which a file that samples its keys on
 *        each frame cannot give back
 **/
void checkPlayedAlike(const scene::Scene& made, const scene::Scene& back, bool extent, bool halves = true) {
    BOOST_REQUIRE_EQUAL(back.items().size(), made.items().size());
    for (int half = 0; half <= 50; half += halves ? 1 : 2) {
        const float frame = static_cast<float>(half) / 2.0F;
        const scene::evaluation::Evaluation was = made.evaluate(frame);
        const scene::evaluation::Evaluation now = back.evaluate(frame);
        for (const boost::shared_ptr<item::Item>& each : made.items()) {
            const boost::shared_ptr<item::Item> again = named(back, each->name());
            BOOST_REQUIRE(again);
            BOOST_TEST_CONTEXT(each->name() << " at frame " << frame) {
                checkMatrix(now.placed(again->id()).world, was.placed(each->id()).world);
                BOOST_CHECK_SMALL(now.pose(*again).lens.fov - was.pose(*each).lens.fov, TOLERANCE * 10.0F);
                BOOST_CHECK_SMALL(now.pose(*again).lens.clipping.x - was.pose(*each).lens.clipping.x, TOLERANCE);
                if (extent) {
                    BOOST_CHECK_SMALL(now.pose(*again).lens.extent - was.pose(*each).lens.extent, TOLERANCE);
                }
                BOOST_CHECK_SMALL(now.pose(*again).emission.cone - was.pose(*each).emission.cone, TOLERANCE);
                BOOST_CHECK_SMALL(now.pose(*again).emission.delta - was.pose(*each).emission.delta, TOLERANCE);
                checkVector(glm::vec4(now.pose(*again).emission.colour, now.pose(*again).emission.intensity),
                    glm::vec4(was.pose(*each).emission.colour, was.pose(*each).emission.intensity));
            }
        }
    }
}

/**
 * A scene exported and imported again is the same scene. Each item is where it was at every
 * frame, with its rotation order, its lens and its emission. Each geometry keeps its attributes,
 * which a second export writes as the first did.
 **/
BOOST_AUTO_TEST_CASE(an_exported_scene_imports_as_it_was) {
    scene::Scene made;
    fillRoundTrip(&made);
    const scene::exchange::Export exported = scene::exchange::exportScene(made, {});
    BOOST_CHECK(exported.notes.empty());
    const scene::exchange::Import imported = scene::exchange::importScene(exported.scene, { .rate = 30.0F, .metres = scene::metres(scene::Length::Centimetre) });
    BOOST_CHECK(imported.notes.empty());
    scene::Scene back;
    back.length(scene::Length::Centimetre);
    back.timeline(made.timeline());
    putInto(&back, imported);

    BOOST_CHECK(named(back, "rig")->order() == item::Item::Order::ZYX);
    checkPlayedAlike(made, back, true);

    // the geometry is shared again, and written again as it was
    BOOST_CHECK(item::as<item::Mesh>(named(back, "held"))->geometry() == item::as<item::Mesh>(named(back, "twin"))->geometry());
    const scene::exchange::Export again = scene::exchange::exportScene(back, {});
    BOOST_REQUIRE_EQUAL(again.scene.meshes.size(), 1U);
    const v3d::interchange::Mesh& first = exported.scene.meshes.front();
    const v3d::interchange::Mesh& second = again.scene.meshes.front();
    BOOST_CHECK(second.points.size() == first.points.size());
    BOOST_CHECK(second.counts == first.counts);
    // a build numbers the points in the order the faces name them, so each corner is compared by
    // where it is
    BOOST_REQUIRE_EQUAL(second.indices.size(), first.indices.size());
    for (std::size_t corner = 0; corner < first.indices.size(); corner++) {
        BOOST_CHECK_SMALL(glm::length(second.points[second.indices[corner]] - first.points[first.indices[corner]]), TOLERANCE);
    }
    BOOST_CHECK(first.normals && second.normals);
    const std::vector<glm::vec3> before = first.normals ? first.normals->values : std::vector<glm::vec3>();
    const std::vector<glm::vec3> after = second.normals ? second.normals->values : std::vector<glm::vec3>();
    BOOST_REQUIRE_EQUAL(after.size(), before.size());
    for (std::size_t corner = 0; corner < before.size(); corner++) {
        BOOST_CHECK_SMALL(glm::length(after[corner] - before[corner]), TOLERANCE);
    }
    BOOST_CHECK(second.uvs == first.uvs);
    BOOST_CHECK(second.colors == first.colors);
    BOOST_CHECK(creasesOf(second) == creasesOf(first));
}

/**
 * The same scene written as glTF and read back plays as it did, and its geometry is shared
 * again. glTF holds no crease, no rotation order and no extent of a perspective camera, and the
 * writer says so.
 **/
BOOST_AUTO_TEST_CASE(an_exported_scene_reads_back_from_gltf) {
    scene::Scene made;
    fillRoundTrip(&made);
    const scene::exchange::Export exported = scene::exchange::exportScene(made, {});
    boost::filesystem::create_directories("written");
    const auto written = v3d::interchange::gltf::write(exported.scene, "written/round trip.glb");
    BOOST_REQUIRE_MESSAGE(written, (written ? std::string() : written.error().describe()));
    BOOST_CHECK_EQUAL(written->size(), 2U);
    BOOST_CHECK(std::ranges::any_of(*written, [](const std::string& note) { return note.find("has creases") != std::string::npos; }));
    BOOST_CHECK(std::ranges::any_of(*written, [](const std::string& note) { return note.find("the keys of node shot") != std::string::npos; }));
    const v3d::interchange::Read read = v3d::interchange::gltf::read("written/round trip.glb", {});
    BOOST_REQUIRE_MESSAGE(read, (read ? std::string() : read.error().describe()));
    BOOST_CHECK(read->notes.empty());
    const scene::exchange::Import imported = scene::exchange::importScene(read->scene, { .rate = 30.0F, .metres = scene::metres(scene::Length::Centimetre) });
    BOOST_CHECK(imported.notes.empty());
    scene::Scene back;
    back.length(scene::Length::Centimetre);
    back.timeline(made.timeline());
    putInto(&back, imported);

    checkPlayedAlike(made, back, false);

    // every corner written again carries a position, a normal, a UV and a colour a corner had
    // before, and the faces cover the same area
    BOOST_CHECK(item::as<item::Mesh>(named(back, "held"))->geometry() == item::as<item::Mesh>(named(back, "twin"))->geometry());
    const scene::exchange::Export again = scene::exchange::exportScene(back, {});
    BOOST_REQUIRE_EQUAL(again.scene.meshes.size(), 1U);
    const v3d::interchange::Mesh& first = exported.scene.meshes.front();
    const v3d::interchange::Mesh& second = again.scene.meshes.front();
    BOOST_REQUIRE(first.normals && second.normals);
    BOOST_REQUIRE_EQUAL(second.uvs.size(), 1U);
    BOOST_REQUIRE_EQUAL(second.colors.size(), 1U);
    const auto cornerOf = [](const v3d::interchange::Mesh& mesh, std::size_t corner, std::size_t face) {
        const auto colourOf = [&](const v3d::interchange::mesh::Attribute<glm::vec4>& colours) {
            switch (colours.domain) {
                case v3d::interchange::mesh::Domain::Face:
                    return colours.values[face];
                case v3d::interchange::mesh::Domain::Point:
                    return colours.values[mesh.indices[corner]];
                case v3d::interchange::mesh::Domain::Corner:
                    return colours.values[corner];
                case v3d::interchange::mesh::Domain::Mesh:
                    break;
            }
            return colours.values.front();
        };
        const glm::vec3 point = mesh.points[mesh.indices[corner]];
        const glm::vec3 normal = mesh.normals->values[corner];
        const glm::vec2 uv = mesh.uvs.front().values[corner];
        const glm::vec4 colour = colourOf(mesh.colors.front());
        return std::vector<float>{ point.x, point.y, point.z, normal.x, normal.y, normal.z, uv.x, uv.y, colour.r, colour.g, colour.b, colour.a };
    };
    const auto cornersOf = [&cornerOf](const v3d::interchange::Mesh& mesh) {
        std::vector<std::vector<float>> corners;
        std::size_t corner = 0;
        for (std::size_t face = 0; face < mesh.counts.size(); face++) {
            for (std::uint32_t each = 0; each < mesh.counts[face]; each++) {
                corners.push_back(cornerOf(mesh, corner, face));
                corner++;
            }
        }
        return corners;
    };
    const std::vector<std::vector<float>> before = cornersOf(first);
    for (const std::vector<float>& after : cornersOf(second)) {
        BOOST_CHECK(std::ranges::any_of(before, [&after](const std::vector<float>& was) {
            return std::ranges::equal(was, after, [](float one, float other) { return std::abs(one - other) < TOLERANCE; });
        }));
    }
    const auto areaOf = [](const v3d::interchange::Mesh& mesh) {
        float area = 0.0F;
        std::size_t start = 0;
        for (const std::uint32_t count : mesh.counts) {
            for (std::uint32_t corner = 1; corner + 1 < count; corner++) {
                const glm::vec3 first = mesh.points[mesh.indices[start]];
                area += glm::length(glm::cross(mesh.points[mesh.indices[start + corner]] - first,
                    mesh.points[mesh.indices[start + corner + 1]] - first)) * 0.5F;
            }
            start += count;
        }
        return area;
    };
    BOOST_CHECK_CLOSE(areaOf(second), areaOf(first), 0.01F);
}

/**
 * The same scene written as USD in centimetres and read back plays as it did on every frame,
 * where the stage samples its keys. Its geometry is shared again and written again as it was,
 * creases included, and the rig keeps its rotation order. A perspective camera's stage holds
 * no extent, and the writer says so.
 **/
BOOST_AUTO_TEST_CASE(an_exported_scene_reads_back_from_usd) {
    scene::Scene made;
    fillRoundTrip(&made);
    const scene::exchange::Export exported = scene::exchange::exportScene(made, {});
    boost::filesystem::create_directories("written");
    const auto written = v3d::interchange::usd::write(exported.scene, "written/round trip.usda", 0.01);
    BOOST_REQUIRE_MESSAGE(written, (written ? std::string() : written.error().describe()));
    BOOST_REQUIRE_EQUAL(written->size(), 1U);
    BOOST_CHECK(written->front().find("camera shot") != std::string::npos);
    const v3d::interchange::Read read = v3d::interchange::usd::read("written/round trip.usda", {});
    BOOST_REQUIRE_MESSAGE(read, (read ? std::string() : read.error().describe()));
    BOOST_CHECK(read->notes.empty());
    const scene::exchange::Import imported = scene::exchange::importScene(read->scene, { .rate = 30.0F, .metres = scene::metres(scene::Length::Centimetre) });
    BOOST_CHECK(imported.notes.empty());
    scene::Scene back;
    back.length(scene::Length::Centimetre);
    back.timeline(made.timeline());
    putInto(&back, imported);

    BOOST_CHECK(named(back, "rig")->order() == item::Item::Order::ZYX);
    checkPlayedAlike(made, back, false, false);

    BOOST_CHECK(item::as<item::Mesh>(named(back, "held"))->geometry() == item::as<item::Mesh>(named(back, "twin"))->geometry());
    const scene::exchange::Export again = scene::exchange::exportScene(back, {});
    BOOST_REQUIRE_EQUAL(again.scene.meshes.size(), 1U);
    const v3d::interchange::Mesh& first = exported.scene.meshes.front();
    const v3d::interchange::Mesh& second = again.scene.meshes.front();
    BOOST_CHECK(second.counts == first.counts);
    BOOST_REQUIRE_EQUAL(second.indices.size(), first.indices.size());
    for (std::size_t corner = 0; corner < first.indices.size(); corner++) {
        BOOST_CHECK_SMALL(glm::length(second.points[second.indices[corner]] - first.points[first.indices[corner]]), TOLERANCE);
    }
    BOOST_CHECK(first.normals && second.normals);
    const std::vector<glm::vec3> before = first.normals ? first.normals->values : std::vector<glm::vec3>();
    const std::vector<glm::vec3> after = second.normals ? second.normals->values : std::vector<glm::vec3>();
    BOOST_REQUIRE_EQUAL(after.size(), before.size());
    for (std::size_t corner = 0; corner < before.size(); corner++) {
        BOOST_CHECK_SMALL(glm::length(after[corner] - before[corner]), TOLERANCE);
    }
    BOOST_CHECK(second.uvs == first.uvs);
    BOOST_CHECK(second.colors == first.colors);
    BOOST_CHECK(creasesOf(second) == creasesOf(first));
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
