/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/asset/Manager.h>
#include <api/asset/media/Loaders.h>
#include <api/ecs/component/Emitter.h>
#include <api/image/Compare.h>
#include <api/image/Image.h>
#include <api/render/realtime/resource/Handle.h>
#include <api/render/realtime/canvas/DepthOrder.h>
#include <api/render/realtime/frame/Frame.h>
#include <api/render/realtime/lighting/Settings.h>
#include <api/render/realtime/resource/MeshRegistry.h>
#include <api/render/realtime/entity/Particles.h>
#include <api/render/realtime/entity/Meshes.h>
#include <api/render/realtime/frame/Pass.h>
#include <api/render/realtime/lighting/SceneUniforms.h>
#include <api/render/realtime/canvas/World.h>
#include <api/render/realtime/component/Particles.h>
#include <api/render/realtime/frame/RenderTarget.h>
#include <api/render/realtime/renderer/Lit.h>
#include <api/render/realtime/renderer/World.h>
#include <api/animation/Track.h>
#include <api/type/camera/Camera.h>
#include <api/type/camera/Isometric.h>
#include <api/ecs/effect/Weather.h>
#include <api/render/tests/device/support/Headless.h>
#include <api/render/tests/device/support/Shapes.h>
#include <api/render/tests/device/lighting/Stage.h>

#include <cstddef>
#include <string>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/test/unit_test.hpp>
#include <entt/entt.hpp>

using v3d::render::realtime::frame::Frame;
using v3d::render::realtime::resource::MeshHandle;
using v3d::render::realtime::resource::MeshRegistry;
using v3d::render::realtime::frame::Pass;
using v3d::render::realtime::frame::RenderTarget;
using v3d::render::realtime::renderer::Lit;
using v3d::render::realtime::renderer::World;
using v3d::test::cube;
using v3d::test::lit::colourFormat;
using v3d::test::lit::height;
using v3d::test::lit::place;
using v3d::test::lit::width;

namespace lighting = v3d::render::realtime::lighting;

namespace {


BOOST_AUTO_TEST_SUITE(lit_scene_test)

/**
 * World quads drawn in the lit pass after its meshes are depth-tested against them. A green
 * ground quad under a red cube, submitted after the cube, is hidden where the cube stands and
 * seen everywhere else. A world quad drawn without the scene's depth would cover the cube's top
 * face at the centre of the picture. The quads go through a World built against the scene
 * target's own formats, as particles in a lit scene do.
 *
 * The picture is written to data_out/lit_world_quads.png for a person to look at.
 **/
BOOST_AUTO_TEST_CASE(world_quads_are_hidden_by_a_lit_scene) {
    v3d::test::Headless headless(colourFormat, width, height);
    const boost::shared_ptr<RenderTarget> target = boost::make_shared<RenderTarget>(*headless.context,
        RenderTarget::Spec{.width = width, .height = height, .colour = colourFormat, .depth = true});

    const boost::shared_ptr<v3d::asset::Manager> assets = boost::make_shared<v3d::asset::Manager>(V3D_ASSET_FIXTURES, headless.logger);

    v3d::asset::media::registerLoaders(*assets, headless.logger);
    MeshRegistry meshes(headless.logger, headless.context, assets);
    const MeshHandle crate = meshes.add("crate", cube(glm::vec4(1.0F, 0.0F, 0.0F, 1.0F)));

    Lit lit(headless.context->services(), Lit::Spec{.colour = colourFormat, .depth = target->depthFormat(), .shadow = VK_FORMAT_UNDEFINED});
    World world(headless.context->services(), World::Spec{.colour = colourFormat, .depth = target->depthFormat()});

    entt::registry registry;
    place(&registry, crate, glm::vec3(0.0F), glm::vec3(1.0F), false);

    // the first case's camera, whose centre ray meets the cube's top face
    v3d::type::camera::Isometric orbit;
    orbit.target(glm::vec3(0.0F));
    orbit.zoom(1.5F);
    orbit.elevation(1.0471976F);
    v3d::type::camera::Camera camera;
    camera.profile().clipping(glm::vec2(0.1F, 100.0F));
    orbit.apply(&camera);
    camera.createProjection();
    camera.createView();

    lighting::Settings settings;
    settings.outline = 0.0F;

    v3d::render::realtime::canvas::World ground;
    ground.quad({glm::vec3(-8.0F, -1.0F, -8.0F), glm::vec3(8.0F, -1.0F, -8.0F), glm::vec3(8.0F, -1.0F, 8.0F),
        glm::vec3(-8.0F, -1.0F, 8.0F)}, glm::vec4(0.0F, 1.0F, 0.0F, 1.0F));

    Frame frame;
    const boost::shared_ptr<Pass> pass = frame.pass("lit");
    pass->target(target);
    pass->depth(true);
    pass->clearColour(glm::vec4(0.0F, 0.0F, 1.0F, 1.0F));
    pass->camera(camera.view(), camera.projection());
    pass->scene(lit.scene(lighting::pack(settings, glm::mat4(1.0F), 0.0F)));
    v3d::render::realtime::entity::meshes(registry, 1.0F, meshes, &lit, settings.outline, pass.get());
    world.submit(ground, pass.get());

    const boost::shared_ptr<v3d::image::Image> picture = headless.picture(frame, *target, "data_out/lit_world_quads.png");

    BOOST_CHECK(headless.silent());
    BOOST_REQUIRE(picture);
    const unsigned char* centre = picture->data() + (((static_cast<std::size_t>(height / 2) * width) + (width / 2)) * 4);
    BOOST_TEST_MESSAGE("centre " << int(centre[0]) << "," << int(centre[1]) << "," << int(centre[2]));
    BOOST_CHECK_GT(centre[0], 200);
    BOOST_CHECK_LT(centre[1], 10);

    const unsigned char* corner = picture->data() + (((static_cast<std::size_t>(4) * width) + 4) * 4);
    BOOST_TEST_MESSAGE("corner " << int(corner[0]) << "," << int(corner[1]) << "," << int(corner[2]));
    BOOST_CHECK_LT(corner[0], 10);
    BOOST_CHECK_GT(corner[1], 200);
}

/**
 * Rain in a lit scene under a blue light at night. A shower falls over the look of a red cube on
 * a white ground. It is drawn as streaks along each drop's velocity and added to the scene in the
 * lit pass. A streak's appearance depends on filtering and blending, which differ between
 * conformant drivers, so there is no reference picture. The case checks that the validation
 * layer reports no errors and that the rain moves between frames. The frames go to
 * data_out/rain_*.png for a person to look at.
 **/
BOOST_AUTO_TEST_CASE(rain_falls_in_a_lit_scene) {
    v3d::test::Headless headless(colourFormat, width, height);
    const boost::shared_ptr<v3d::asset::Manager> assets = boost::make_shared<v3d::asset::Manager>(V3D_ASSET_FIXTURES, headless.logger);
    v3d::asset::media::registerLoaders(*assets, headless.logger);
    MeshRegistry meshes(headless.logger, headless.context, assets);
    const MeshHandle crate = meshes.add("crate", cube(glm::vec4(1.0F, 0.0F, 0.0F, 1.0F)));
    const MeshHandle ground = meshes.add("ground", cube(glm::vec4(1.0F)));

    entt::registry registry;
    place(&registry, crate, glm::vec3(0.0F, 0.5F, 0.0F), glm::vec3(1.0F), false);
    place(&registry, ground, glm::vec3(0.0F, -0.05F, 0.0F), glm::vec3(6.0F, 0.1F, 6.0F), false);

    v3d::type::camera::Isometric orbit;
    orbit.target(glm::vec3(0.0F));
    orbit.zoom(3.0F);
    v3d::type::camera::Camera camera;
    camera.profile().clipping(glm::vec2(0.1F, 100.0F));
    orbit.apply(&camera);
    camera.createProjection();
    camera.createView();

    lighting::Settings settings;
    settings.outline = 0.0F;
    settings.colour = glm::vec3(0.45F, 0.55F, 0.9F);
    settings.shadowColour = glm::vec3(0.3F, 0.3F, 0.6F);

    const entt::entity shower = registry.create();
    v3d::ecs::component::Emitter& rain = registry.emplace<v3d::ecs::component::Emitter>(shower, 21U);
    rain.description.direction = glm::vec3(0.0F, -1.0F, 0.0F);
    rain.description.speedMin = 7.0F;
    rain.description.speedMax = 9.0F;
    rain.description.lifeMin = 10.0F;
    rain.description.lifeMax = 10.0F;
    rain.description.cap = 4000;
    rain.description.size = v3d::animation::Track<float>(0.03F);
    rain.description.colour = v3d::animation::Track<glm::vec4>(glm::vec4(0.6F, 0.7F, 0.9F, 0.5F));
    v3d::render::realtime::component::Particles look;
    look.facing = v3d::render::realtime::component::Particles::Facing::Velocity;
    look.blend = v3d::render::realtime::canvas::World::Blend::Additive;
    look.stretch = 0.04F;
    registry.emplace<v3d::render::realtime::component::Particles>(shower, look);

    v3d::ecs::effect::Weather weather;
    weather.density = 6.0F;
    weather.intensity = 1.0F;
    weather.target = 1.0F;
    weather.wind = glm::vec3(1.5F, 0.0F, 0.0F);

    std::vector<boost::shared_ptr<v3d::image::Image>> frames;
    for (int shot = 0; shot < 3; shot++) {
        for (int stepped = 0; stepped < 30; stepped++) {
            v3d::ecs::effect::fall(rain.description, &weather, &rain.state, glm::vec3(-3.0F, 0.0F, -3.0F),
                glm::vec3(3.0F, 6.0F, 3.0F), 1.0F / 60.0F);
        }

        const boost::shared_ptr<RenderTarget> target = boost::make_shared<RenderTarget>(*headless.context,
            RenderTarget::Spec{.width = width, .height = height, .colour = colourFormat, .depth = true});
        Lit lit(headless.context->services(),
            Lit::Spec{.colour = colourFormat, .depth = target->depthFormat(), .shadow = VK_FORMAT_UNDEFINED});
        World world(headless.context->services(), World::Spec{.colour = colourFormat, .depth = target->depthFormat()});

        v3d::render::realtime::canvas::DepthOrder order;
        const glm::vec3 forward = camera.profile().direction();
        v3d::render::realtime::entity::particles(registry, 1.0F, {.right = camera.profile().right(), .up = camera.profile().up(), .depthAxis = forward}, &order);
        v3d::render::realtime::canvas::World drops;
        order.into(&drops);

        Frame frame;
        const boost::shared_ptr<Pass> pass = frame.pass("lit");
        pass->target(target);
        pass->depth(true);
        pass->clearColour(glm::vec4(0.02F, 0.02F, 0.05F, 1.0F));
        pass->camera(camera.view(), camera.projection());
        pass->scene(lit.scene(lighting::pack(settings, glm::mat4(1.0F), 0.0F)));
        v3d::render::realtime::entity::meshes(registry, 1.0F, meshes, &lit, settings.outline, pass.get());
        world.submit(drops, pass.get());

        frames.push_back(headless.picture(frame, *target, "data_out/rain_" + std::to_string(shot) + ".png"));
        BOOST_REQUIRE(frames.back());
    }
    BOOST_CHECK(headless.silent());
    BOOST_CHECK(!v3d::image::compare(*frames[0], *frames[1], 0).match);
    BOOST_CHECK(!v3d::image::compare(*frames[1], *frames[2], 0).match);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
