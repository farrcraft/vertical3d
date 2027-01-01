/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/curve/Curve.h>
#include <api/curve/Bezier.h>
#include <api/curve/Nurbs.h>
#include <api/interchange/Rescale.h>
#include <api/interchange/Camera.h>
#include <api/interchange/Channel.h>
#include <api/interchange/clip/Clip.h>
#include <api/interchange/Light.h>
#include <api/interchange/Node.h>
#include <api/interchange/Scene.h>
#include <api/interchange/tests/Looks.h>
#include <api/material/Material.h>
#include <api/material/OpenPbr.h>
#include <api/material/Output.h>
#include <api/material/Shader.h>
#include <api/material/Texture.h>
#include <api/material/tests/Required.h>

#include <string>
#include <variant>

#include <boost/test/unit_test.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace {

BOOST_AUTO_TEST_SUITE(rescale_test)

/**
 * Every length is multiplied by the factor, and what is not a length is kept: a rotation, a
 * scale, a rotation channel, a NURBS curve's weights and a light's power.
 **/
BOOST_AUTO_TEST_CASE(every_length_is_scaled_and_nothing_else) {
    v3d::interchange::Scene scene;
    scene.meshes.push_back({ .name = "box", .points = { glm::vec3(1.0F, 2.0F, 3.0F) }, .counts = {}, .indices = {}, .triangulated = false });
    scene.meshes[0].targets = { { .name = "Smile", .points = { glm::vec3(0.5F) }, .normals = { glm::vec3(0.25F) } } };
    scene.meshes[0].pointKeys = { { .time = 2.0F, .points = { glm::vec3(1.5F) }, .normals = { glm::vec3(1.0F) } } };
    v3d::interchange::Node node;
    node.placement.position = glm::vec3(4.0F, 0.0F, 0.0F);
    node.placement.scale = glm::vec3(2.0F);
    node.placement.rotation = glm::angleAxis(0.5F, glm::vec3(0.0F, 1.0F, 0.0F));
    scene.nodes.push_back(node);
    v3d::interchange::Channel moved;
    moved.path = v3d::interchange::Channel::Path::Translation;
    moved.values = { glm::vec4(1.0F, 1.0F, 1.0F, 7.0F) };
    moved.inTangents = { glm::vec4(2.0F) };
    moved.outTangents = { glm::vec4(3.0F) };
    v3d::interchange::Channel turned;
    turned.path = v3d::interchange::Channel::Path::Rotation;
    turned.values = { glm::vec4(0.0F, 0.0F, 0.0F, 1.0F) };
    scene.channels = { moved, turned };
    scene.clips = { { .name = "walk", .channels = { turned, moved }, .weightKeys = { { .times = { 0.0F }, .values = { 0.5F } } } } };
    v3d::curve::Nurbs nurbs;
    nurbs.points = { glm::vec3(1.0F) };
    nurbs.weights = { 0.5F };
    v3d::curve::Bezier bezier;
    bezier.points.push_back({ .position = glm::vec3(1.0F), .left = glm::vec3(2.0F), .right = glm::vec3(3.0F) });
    scene.curves.push_back({ .name = "path", .curves = { { .shape = nurbs, .closed = false }, { .shape = bezier, .closed = false } }, .width = 0.1F });
    v3d::interchange::Camera camera;
    camera.clipping = glm::vec2(0.1F, 100.0F);
    camera.magnification = glm::vec2(5.0F, 4.0F);
    scene.cameras.push_back(camera);
    v3d::interchange::Light light;
    light.intensity = 30.0F;
    scene.lights.push_back(light);

    scene.skins = { { .name = "rig", .joints = { { .node = 0, .inverseBind = glm::translate(glm::scale(glm::mat4(1.0F), glm::vec3(2.0F)), glm::vec3(0.5F, 1.0F, 0.0F)) } } } };

    v3d::interchange::rescale(&scene, 100.0F);

    // a bind keeps its turn and its scale, and only what it moves by is a length
    BOOST_CHECK(scene.skins[0].joints[0].inverseBind == glm::translate(glm::scale(glm::mat4(1.0F), glm::vec3(2.0F)), glm::vec3(50.0F, 100.0F, 0.0F)));
    BOOST_CHECK(scene.meshes[0].points[0] == glm::vec3(100.0F, 200.0F, 300.0F));
    BOOST_CHECK(scene.meshes[0].targets[0].points[0] == glm::vec3(50.0F));
    BOOST_CHECK(scene.meshes[0].targets[0].normals[0] == glm::vec3(0.25F));
    BOOST_CHECK_EQUAL(scene.meshes[0].pointKeys[0].time, 2.0F);
    BOOST_CHECK(scene.meshes[0].pointKeys[0].points[0] == glm::vec3(150.0F));
    BOOST_CHECK(scene.meshes[0].pointKeys[0].normals[0] == glm::vec3(1.0F));
    BOOST_CHECK(scene.nodes[0].placement.position == glm::vec3(400.0F, 0.0F, 0.0F));
    BOOST_CHECK(scene.nodes[0].placement.scale == glm::vec3(2.0F));
    BOOST_CHECK(scene.nodes[0].placement.rotation == node.placement.rotation);
    BOOST_CHECK(scene.channels[0].values[0] == glm::vec4(100.0F, 100.0F, 100.0F, 7.0F));
    BOOST_CHECK(scene.channels[0].inTangents[0] == glm::vec4(200.0F, 200.0F, 200.0F, 2.0F));
    BOOST_CHECK(scene.channels[0].outTangents[0] == glm::vec4(300.0F, 300.0F, 300.0F, 3.0F));
    BOOST_CHECK(scene.channels[1].values[0] == glm::vec4(0.0F, 0.0F, 0.0F, 1.0F));
    // a clip's lengths are those of the scene's own channels
    BOOST_CHECK(scene.clips[0].channels[0] == scene.channels[1]);
    BOOST_CHECK(scene.clips[0].channels[1] == scene.channels[0]);
    BOOST_CHECK_EQUAL(scene.clips[0].weightKeys[0].values[0], 0.5F);
    const auto& scaledNurbs = std::get<v3d::curve::Nurbs>(scene.curves[0].curves[0].shape);
    BOOST_CHECK(scaledNurbs.points[0] == glm::vec3(100.0F));
    BOOST_CHECK_EQUAL(scaledNurbs.weights[0], 0.5F);
    const auto& scaledBezier = std::get<v3d::curve::Bezier>(scene.curves[0].curves[1].shape);
    BOOST_CHECK(scaledBezier.points[0].left == glm::vec3(200.0F));
    BOOST_CHECK(scaledBezier.points[0].right == glm::vec3(300.0F));
    BOOST_CHECK_CLOSE(scene.curves[0].width, 10.0F, 0.001F);
    BOOST_CHECK_CLOSE(scene.cameras[0].clipping.x, 10.0F, 0.001F);
    BOOST_CHECK_CLOSE(scene.cameras[0].clipping.y, 10000.0F, 0.001F);
    BOOST_CHECK(scene.cameras[0].magnification == glm::vec2(500.0F, 400.0F));
    BOOST_CHECK_EQUAL(scene.lights[0].intensity, 30.0F);
}

/**
 * A material's lengths are scaled where a value or a texture gives them, and its other inputs and
 * a length a pattern gives are kept. A length left at a default of one is set.
 **/
BOOST_AUTO_TEST_CASE(a_materials_lengths_are_scaled) {
    using v3d::interchange::test::channel;
    using v3d::interchange::test::number;
    using v3d::interchange::test::same;
    using v3d::material::Texture;
    using v3d::material::test::required;
    const std::string surface(v3d::material::kOpenPbrSurface);

    v3d::material::Material glass;
    glass.surface = v3d::material::Shader { .definition = surface,
        .inputs = { { "transmission_depth", number(0.5F) }, { "specular_ior", number(1.4F) },
            { "subsurface_radius", channel("depth.png", Texture::Channel::Red, { .scale = 2.0F, .bias = 1.0F }) } } };
    glass.displacement = v3d::material::Shader { .definition = "ND_displacement_float", .inputs = { { "displacement", number(3.0F) } } };
    v3d::material::Material wax;
    wax.surface = v3d::material::Shader { .definition = surface,
        .inputs = { { "subsurface_weight", number(0.5F) }, { "transmission_depth", v3d::material::Output { .node = "Deep", .output = {} } } } };
    v3d::interchange::Scene scene;
    scene.materials = { glass, wax };

    v3d::interchange::rescale(&scene, 100.0F);

    const auto& clear = required(scene.materials[0].surface).inputs;
    BOOST_CHECK(same(clear.at("transmission_depth"), number(50.0F)));
    BOOST_CHECK(same(clear.at("specular_ior"), number(1.4F)));
    BOOST_CHECK(same(clear.at("subsurface_radius"), channel("depth.png", Texture::Channel::Red, { .scale = 200.0F, .bias = 100.0F })));
    const auto& raised = required(scene.materials[0].displacement).inputs;
    BOOST_CHECK(same(raised.at("displacement"), number(3.0F)));
    BOOST_CHECK(same(raised.at("scale"), number(100.0F)));
    const auto& waxy = required(scene.materials[1].surface).inputs;
    BOOST_CHECK(same(waxy.at("subsurface_radius"), number(100.0F)));
    BOOST_CHECK(waxy.at("transmission_depth") == required(wax.surface).inputs.at("transmission_depth"));
    BOOST_CHECK_EQUAL(waxy.size(), 3U);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
