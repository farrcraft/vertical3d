/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/asset/Manager.h>
#include <api/asset/media/Loaders.h>
#include <api/ecs/component/Transform.h>
#include <api/image/Image.h>
#include <api/render/realtime/lighting/Cascades.h>
#include <api/render/realtime/lighting/ShadowBounds.h>
#include <api/render/realtime/resource/Handle.h>
#include <api/render/realtime/frame/Frame.h>
#include <api/render/realtime/lighting/LitScene.h>
#include <api/render/realtime/lighting/Settings.h>
#include <api/render/realtime/resource/MeshRegistry.h>
#include <api/render/realtime/frame/Pass.h>
#include <api/render/realtime/lighting/Shadow.h>
#include <api/render/realtime/component/Mesh.h>
#include <api/render/realtime/vulkan/frame/Ring.h>
#include <api/render/realtime/frame/RenderTarget.h>
#include <api/type/camera/Camera.h>
#include <api/type/camera/Isometric.h>
#include <api/render/tests/device/support/Headless.h>
#include <api/render/tests/device/support/Shapes.h>
#include <api/render/tests/device/lighting/Stage.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <string>
#include <variant>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/test/unit_test.hpp>
#include <entt/entt.hpp>

using v3d::ecs::component::Transform;
using v3d::render::realtime::frame::Frame;
using v3d::render::realtime::lighting::LitScene;
using v3d::render::realtime::resource::MeshHandle;
using v3d::render::realtime::resource::MeshRegistry;
using v3d::render::realtime::frame::Pass;
using v3d::render::realtime::frame::RenderTarget;
using v3d::test::cube;
using v3d::test::lit::colourFormat;
using v3d::test::lit::compare;
using v3d::test::lit::height;
using v3d::test::lit::Shading;
using v3d::test::lit::Stage;
using v3d::test::lit::width;

namespace lighting = v3d::render::realtime::lighting;

namespace {

/**
 * @return the names of a frame's passes, in the order the frame records them
 **/
std::vector<std::string> recorded(const Frame& frame) {
    std::vector<std::string> names;
    for (const boost::shared_ptr<Pass>& pass : frame.ordered()) {
        names.push_back(pass->name());
    }
    return names;
}

BOOST_AUTO_TEST_SUITE(lit_scene_test)

/**
 * A full-size lit game scene built from the asset suite's fixtures. It holds a ground that casts
 * nothing, two upright figures and ten props at set yaws, under one key light at the defaults of
 * lighting::Settings. It is seen through an orthographic camera at 45 degrees at 1280 by 720.
 * A LitScene draws it: a shadow pass, the lit scene into an sRGB target, and a grade into a
 * target in an sRGB swapchain format. The grade uses the identity table.
 *
 * The pass the grade goes into is created first, as an engine creates its colour pass before a
 * game adds anything. The frame still records the shadow pass, then the lit pass, then the
 * grade, because each names what it reads.
 *
 * Lighting, PCF and filtering are left to the implementation, so there is no reference picture.
 * The case checks that the validation layer reports no errors, here and on lavapipe in CI, and
 * that the frame drew something. data_out/lit_scene.png is for a person to look at.
 **/
BOOST_AUTO_TEST_CASE(full_lit_scene_is_drawn_and_silent) {
    const uint32_t frameWidth = 1280;
    const uint32_t frameHeight = 720;
    const uint32_t mapSize = 2048;
    const VkFormat swapchainFormat = VK_FORMAT_B8G8R8A8_SRGB;

    v3d::test::Headless headless(swapchainFormat, frameWidth, frameHeight);
    const boost::shared_ptr<RenderTarget> output = boost::make_shared<RenderTarget>(*headless.context,
        RenderTarget::Spec{.width = frameWidth, .height = frameHeight, .colour = swapchainFormat});

    const boost::shared_ptr<v3d::asset::Manager> assets = boost::make_shared<v3d::asset::Manager>(V3D_ASSET_FIXTURES, headless.logger);

    v3d::asset::media::registerLoaders(*assets, headless.logger);
    MeshRegistry meshes(headless.logger, headless.context, assets);
    const MeshHandle ground = meshes.add("ground", cube(glm::vec4(0.55F, 0.6F, 0.5F, 1.0F)));
    const MeshHandle figure = meshes.add("figure", cube(glm::vec4(0.8F, 0.3F, 0.2F, 1.0F)));
    const MeshHandle crate = meshes.add("crate", cube(glm::vec4(0.6F, 0.45F, 0.3F, 1.0F)));
    const MeshHandle primitives = meshes.load("models/three_primitives.glb").value().handle;
    const MeshHandle textured = meshes.load("models/embedded_texture.glb").value().handle;
    BOOST_REQUIRE(meshes.resolve(primitives) != nullptr);
    BOOST_REQUIRE(meshes.resolve(textured) != nullptr);

    LitScene lit(*headless.context, LitScene::Spec{.width = frameWidth, .height = frameHeight, .output = swapchainFormat,
        .shadowTexels = mapSize, .clearColour = glm::vec4(0.25F, 0.3F, 0.35F, 1.0F)});

    entt::registry registry;
    const auto stand = [&registry](const MeshHandle& mesh, const glm::vec3& position, float yaw, const glm::vec3& scale,
        bool castsShadow) {
        const entt::entity entity = registry.create();
        Transform transform;
        transform.position = position;
        transform.rotation = v3d::ecs::component::aboutY(yaw);
        transform.scale = scale;
        registry.emplace<Transform>(entity, transform);
        registry.emplace<v3d::render::realtime::component::Mesh>(entity, v3d::render::realtime::component::Mesh{mesh, castsShadow});
    };
    stand(ground, glm::vec3(0.0F, -0.05F, 0.0F), 0.0F, glm::vec3(14.0F, 0.1F, 14.0F), false);
    stand(figure, glm::vec3(-1.0F, 0.9F, 0.5F), 0.3F, glm::vec3(0.6F, 1.8F, 0.4F), true);
    stand(figure, glm::vec3(1.2F, 0.9F, -0.4F), -0.8F, glm::vec3(0.6F, 1.8F, 0.4F), true);
    // ten props, in a ring around the two, each turned its own way
    const MeshHandle props[3] = {crate, primitives, textured};
    for (int prop = 0; prop < 10; prop++) {
        const float around = static_cast<float>(prop) * 0.6283185F;
        const glm::vec3 at(std::cos(around) * 4.0F, 0.5F, std::sin(around) * 4.0F);
        stand(props[prop % 3], at, around * 1.7F, glm::vec3(1.0F), true);
    }

    v3d::type::camera::Isometric orbit;
    orbit.target(glm::vec3(0.0F));
    orbit.zoom(6.0F);
    v3d::type::camera::Camera camera;
    camera.profile().clipping(glm::vec2(0.1F, 100.0F));
    camera.profile().pixelAspect(static_cast<float>(frameWidth) / static_cast<float>(frameHeight));
    orbit.apply(&camera);
    camera.createProjection();
    camera.createView();

    // the default settings, and three metres of margin for a figure's height and its shadow
    const lighting::Settings settings;
    const std::optional<lighting::ShadowBounds> bounds = lighting::fitShadow(registry, {}, {.margin = 3.0F});
    if (!bounds) {
        BOOST_ERROR("a scene with casters gave no fit");
        return;
    }
    Frame frame;
    const boost::shared_ptr<Pass> post = frame.pass("grade");
    post->target(output);
    lit.draw(&frame, post.get(), registry, meshes, {.view = camera.view(), .projection = camera.projection(),
        .settings = settings, .shadows = lighting::shadowLight(settings.light, *bounds)});

    const std::vector<boost::shared_ptr<Pass>> ordered = frame.ordered();
    BOOST_REQUIRE_EQUAL(ordered.size(), 3U);
    BOOST_CHECK_EQUAL(ordered[0]->name(), "lit shadow 0");
    BOOST_CHECK_EQUAL(ordered[1]->name(), "lit");
    BOOST_CHECK_EQUAL(ordered[2]->name(), "grade");

    const boost::shared_ptr<v3d::image::Image> picture = headless.picture(frame, *output, "data_out/lit_scene.png");
    BOOST_REQUIRE(picture);
    BOOST_CHECK(headless.silent());

    // something was drawn: the clear colour is not the whole frame, and neither is any one colour
    const unsigned char* first = picture->data();
    std::size_t differing = 0;
    for (std::size_t texel = 0; texel < static_cast<std::size_t>(frameWidth) * frameHeight; texel++) {
        const unsigned char* at = picture->data() + (texel * 4);
        if (at[0] != first[0] || at[1] != first[1] || at[2] != first[2]) {
            differing++;
        }
    }
    BOOST_TEST_MESSAGE("pixels unlike the corner " << differing);
    BOOST_CHECK_GT(differing, static_cast<std::size_t>(frameWidth) * frameHeight / 4);
}

/**
 * A scene of three cascades draws a shadow pass for each, into the layer of its cascade, ahead
 * of the lit pass and the grade, whatever order the frame was built in.
 **/
BOOST_AUTO_TEST_CASE(a_lit_scene_draws_a_shadow_pass_per_cascade) {
    v3d::test::Headless headless(colourFormat, width, height);
    const Stage stage(&headless);
    LitScene scene(*headless.context, LitScene::Spec{.width = width, .height = height, .output = colourFormat,
        .shadowTexels = 256, .cascades = 3});

    // the isometric camera stands 30 units from what it looks at, so the cascades reach past it
    const std::vector<float> splits = lighting::splitView(0.1F, 60.0F, 3, 0.75F);
    const std::optional<lighting::Cascades> cascades = lighting::fitCascades(
        stage.camera.projection() * stage.camera.view(), splits, lighting::Settings().light, {.texels = 256});
    BOOST_REQUIRE(cascades);

    Frame frame;
    const boost::shared_ptr<Pass> into = frame.pass("grade");
    into->target(stage.output);
    const Pass* drawn = scene.draw(&frame, into.get(), stage.registry, stage.meshes, stage.shot(*cascades));
    BOOST_CHECK_EQUAL(drawn->name(), "lit");

    const std::vector<std::string> expected{"lit shadow 0", "lit shadow 1", "lit shadow 2", "lit", "grade"};
    BOOST_CHECK(recorded(frame) == expected);
    for (uint32_t cascade = 0; cascade < 3; cascade++) {
        BOOST_CHECK_EQUAL(frame.pass("lit shadow " + std::to_string(cascade))->layer(), cascade);
    }

    const boost::shared_ptr<v3d::image::Image> shadowed = headless.picture(frame, *stage.output, "data_out/lit_scene_cascades.png");
    BOOST_REQUIRE(shadowed);

    // the same view with no shadow: the crate's shadow is ground the cascades darkened
    Frame unshadowed;
    const boost::shared_ptr<Pass> plain = unshadowed.pass("grade");
    plain->target(stage.output);
    scene.draw(&unshadowed, plain.get(), stage.registry, stage.meshes, stage.shot(std::monostate()));
    const boost::shared_ptr<v3d::image::Image> lit = headless.picture(unshadowed, *stage.output, "data_out/lit_scene_no_cascades.png");
    BOOST_REQUIRE(lit);
    const Shading shading = compare({.without = lit, .with = shadowed});
    BOOST_TEST_MESSAGE("ground darkened " << shading.darkened);
    BOOST_CHECK_GT(shading.darkened, 0U);
    BOOST_CHECK(headless.silent());
}

/**
 * A frame drawn again with fewer cascades, or with none, records no shadow pass it no longer
 * draws. The frame keeps its passes across a reset, so the scene removes the ones it left.
 **/
BOOST_AUTO_TEST_CASE(a_lit_scene_drops_the_shadow_passes_it_no_longer_draws) {
    v3d::test::Headless headless(colourFormat, width, height);
    const Stage stage(&headless);
    LitScene scene(*headless.context, LitScene::Spec{.width = width, .height = height, .output = colourFormat,
        .shadowTexels = 256, .cascades = 3});

    const std::vector<float> splits = lighting::splitView(0.1F, 60.0F, 3, 0.75F);
    const std::optional<lighting::Cascades> cascades = lighting::fitCascades(
        stage.camera.projection() * stage.camera.view(), splits, lighting::Settings().light, {.texels = 256});
    BOOST_REQUIRE(cascades);

    Frame frame;
    const boost::shared_ptr<Pass> into = frame.pass("grade");
    into->target(stage.output);
    scene.draw(&frame, into.get(), stage.registry, stage.meshes, stage.shot(*cascades));
    BOOST_REQUIRE(headless.picture(frame, *stage.output, "data_out/lit_scene_three_cascades.png"));
    frame.reset();

    lighting::Cascades two = *cascades;
    two.count = 2;
    scene.draw(&frame, into.get(), stage.registry, stage.meshes, stage.shot(two));
    BOOST_CHECK((recorded(frame) == std::vector<std::string>{"lit shadow 0", "lit shadow 1", "lit", "grade"}));
    BOOST_REQUIRE(headless.picture(frame, *stage.output, "data_out/lit_scene_two_cascades.png"));
    frame.reset();

    scene.draw(&frame, into.get(), stage.registry, stage.meshes, stage.shot(std::monostate()));
    BOOST_CHECK((recorded(frame) == std::vector<std::string>{"lit", "grade"}));
    BOOST_REQUIRE(headless.picture(frame, *stage.output, "data_out/lit_scene_no_longer_shadowed.png"));
    BOOST_CHECK(headless.silent());
}

/**
 * A second draw of one scene into a frame not yet submitted is refused. It would add its draws
 * to the first draw's passes and rewrite the scene they name. After the frame is drawn, the
 * scene can be drawn into the next one.
 **/
BOOST_AUTO_TEST_CASE(a_lit_scene_is_drawn_once_a_frame) {
    v3d::test::Headless headless(colourFormat, width, height);
    const Stage stage(&headless);
    LitScene scene(*headless.context, LitScene::Spec{.width = width, .height = height, .output = colourFormat,
        .shadowTexels = 0});

    Frame frame;
    const boost::shared_ptr<Pass> into = frame.pass("grade");
    into->target(stage.output);
    scene.draw(&frame, into.get(), stage.registry, stage.meshes, stage.shot(std::monostate()));
    BOOST_CHECK_THROW(scene.draw(&frame, into.get(), stage.registry, stage.meshes, stage.shot(std::monostate())),
        std::runtime_error);
    BOOST_REQUIRE(headless.picture(frame, *stage.output, "data_out/lit_scene_once.png"));

    Frame next;
    const boost::shared_ptr<Pass> again = next.pass("grade");
    again->target(stage.output);
    BOOST_CHECK_NO_THROW(scene.draw(&next, again.get(), stage.registry, stage.meshes, stage.shot(std::monostate())));
    BOOST_REQUIRE(headless.picture(next, *stage.output, "data_out/lit_scene_next.png"));
    BOOST_CHECK(headless.silent());
}

/**
 * A frame that is skipped, because there was no image to draw into, is never begun. The scene
 * drawn into it can be drawn into the next frame, as when a window is restored from minimised.
 **/
BOOST_AUTO_TEST_CASE(a_lit_scene_is_drawn_after_a_skipped_frame) {
    v3d::test::Headless headless(colourFormat, width, height);
    const Stage stage(&headless);
    LitScene scene(*headless.context, LitScene::Spec{.width = width, .height = height, .output = colourFormat,
        .shadowTexels = 0});

    Frame skipped;
    const boost::shared_ptr<Pass> into = skipped.pass("grade");
    into->target(stage.output);
    scene.draw(&skipped, into.get(), stage.registry, stage.meshes, stage.shot(std::monostate()));
    headless.context->ring()->skip();

    Frame next;
    const boost::shared_ptr<Pass> again = next.pass("grade");
    again->target(stage.output);
    BOOST_CHECK_NO_THROW(scene.draw(&next, again.get(), stage.registry, stage.meshes, stage.shot(std::monostate())));
    BOOST_REQUIRE(headless.picture(next, *stage.output, "data_out/lit_scene_after_skip.png"));
    BOOST_CHECK(headless.silent());
}

/**
 * A scene built with no shadow has no map and draws no shadow pass. A frame that names shadows
 * for it is refused, since there is nowhere to draw them.
 **/
BOOST_AUTO_TEST_CASE(a_lit_scene_with_no_shadow_draws_no_shadow_pass) {
    v3d::test::Headless headless(colourFormat, width, height);
    const Stage stage(&headless);
    LitScene scene(*headless.context, LitScene::Spec{.width = width, .height = height, .output = colourFormat,
        .shadowTexels = 0});

    Frame frame;
    const boost::shared_ptr<Pass> into = frame.pass("grade");
    into->target(stage.output);
    scene.draw(&frame, into.get(), stage.registry, stage.meshes, stage.shot(std::monostate()));
    BOOST_CHECK((recorded(frame) == std::vector<std::string>{"lit", "grade"}));
    BOOST_REQUIRE(headless.picture(frame, *stage.output, "data_out/lit_scene_unshadowed.png"));

    Frame shadowed;
    const boost::shared_ptr<Pass> again = shadowed.pass("grade");
    BOOST_CHECK_THROW(scene.draw(&shadowed, again.get(), stage.registry, stage.meshes, stage.shot(stage.light())),
        std::runtime_error);
    BOOST_CHECK(headless.silent());
}

/**
 * A frame that names more cascades than the map has layers is refused before anything is
 * added to it.
 **/
BOOST_AUTO_TEST_CASE(a_lit_scene_refuses_more_cascades_than_its_map_holds) {
    v3d::test::Headless headless(colourFormat, width, height);
    const Stage stage(&headless);
    LitScene scene(*headless.context, LitScene::Spec{.width = width, .height = height, .output = colourFormat,
        .shadowTexels = 256, .cascades = 2});

    lighting::Cascades three;
    three.count = 3;
    Frame frame;
    const boost::shared_ptr<Pass> into = frame.pass("grade");
    BOOST_CHECK_THROW(scene.draw(&frame, into.get(), stage.registry, stage.meshes, stage.shot(three)), std::runtime_error);
    BOOST_CHECK_EQUAL(frame.ordered().size(), 1U);
    BOOST_CHECK_THROW(LitScene(*headless.context, LitScene::Spec{.width = width, .height = height, .output = colourFormat,
        .cascades = lighting::maximumCascades + 1}), std::runtime_error);
    BOOST_CHECK(headless.silent());
}

/**
 * Two scenes drawn into one frame each have passes of their own, named after the scene, and each
 * grades into a pass of its own, since a grade covers the whole of its pass. Each scene is
 * recorded ahead of the pass that grades it.
 **/
BOOST_AUTO_TEST_CASE(two_lit_scenes_in_one_frame_have_passes_of_their_own) {
    v3d::test::Headless headless(colourFormat, width, height);
    const Stage stage(&headless);
    LitScene near(*headless.context, LitScene::Spec{.name = "near", .width = width, .height = height,
        .output = colourFormat, .shadowTexels = 256});
    LitScene far(*headless.context, LitScene::Spec{.name = "far", .width = width / 2, .height = height / 2,
        .output = colourFormat, .shadowTexels = 0});

    const boost::shared_ptr<RenderTarget> farOutput = boost::make_shared<RenderTarget>(*headless.context,
        RenderTarget::Spec{.width = width, .height = height, .colour = colourFormat});

    Frame frame;
    const boost::shared_ptr<Pass> into = frame.pass("grade");
    into->target(stage.output);
    const boost::shared_ptr<Pass> farInto = frame.pass("grade far");
    farInto->target(farOutput);
    near.draw(&frame, into.get(), stage.registry, stage.meshes, stage.shot(stage.light()));
    far.draw(&frame, farInto.get(), stage.registry, stage.meshes, stage.shot(std::monostate()));

    const std::vector<std::string> names = recorded(frame);
    BOOST_REQUIRE_EQUAL(names.size(), 5U);
    const auto at = [&names](const std::string& name) { return std::find(names.begin(), names.end(), name); };
    BOOST_CHECK(at("near shadow 0") < at("near"));
    BOOST_CHECK(at("near") < at("grade"));
    BOOST_CHECK(at("far") < at("grade far"));
    BOOST_CHECK(at("grade far") != names.end());
    BOOST_REQUIRE(headless.picture(frame, *stage.output, "data_out/lit_scene_two.png"));
    BOOST_CHECK(headless.silent());
}

/**
 * A resized scene draws into a target of the new size, and the grade reads that target. The
 * old one is retired, so a frame that still reads it finishes first.
 **/
BOOST_AUTO_TEST_CASE(a_resized_lit_scene_grades_its_new_target) {
    v3d::test::Headless headless(colourFormat, width, height);
    const Stage stage(&headless);
    LitScene scene(*headless.context, LitScene::Spec{.width = width / 2, .height = height / 2, .output = colourFormat,
        .shadowTexels = 256});

    Frame before;
    const boost::shared_ptr<Pass> first = before.pass("grade");
    first->target(stage.output);
    scene.draw(&before, first.get(), stage.registry, stage.meshes, stage.shot(stage.light()));
    BOOST_REQUIRE(headless.picture(before, *stage.output, "data_out/lit_scene_small.png"));

    scene.resize(width, height);
    BOOST_CHECK_EQUAL(scene.target().extent().width, width);
    BOOST_CHECK_EQUAL(scene.target().extent().height, height);

    Frame after;
    const boost::shared_ptr<Pass> second = after.pass("grade");
    second->target(stage.output);
    scene.draw(&after, second.get(), stage.registry, stage.meshes, stage.shot(stage.light()));
    const boost::shared_ptr<v3d::image::Image> picture = headless.picture(after, *stage.output, "data_out/lit_scene_resized.png");
    BOOST_REQUIRE(picture);
    BOOST_CHECK(headless.silent());

    // the crate is red under the light, at the centre of the view
    const unsigned char* centre = picture->data() + (((static_cast<std::size_t>(height / 2) * width) + (width / 2)) * 4);
    BOOST_CHECK_GT(centre[0], 100);
    BOOST_CHECK_LT(centre[1], 60);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
