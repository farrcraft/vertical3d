/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/asset/Manager.h>
#include <api/asset/media/Loaders.h>
#include <api/ecs/component/Transform.h>
#include <api/image/Image.h>
#include <api/image/reader/Png.h>
#include <api/render/realtime/resource/Handle.h>
#include <api/render/realtime/frame/Frame.h>
#include <api/render/realtime/lighting/Settings.h>
#include <api/render/realtime/resource/MeshRegistry.h>
#include <api/render/realtime/entity/Meshes.h>
#include <api/render/realtime/frame/Pass.h>
#include <api/render/realtime/lighting/SceneUniforms.h>
#include <api/render/realtime/component/Mesh.h>
#include <api/render/realtime/vulkan/frame/Capture.h>
#include <api/render/realtime/vulkan/frame/DepthBuffer.h>
#include <api/render/realtime/frame/RenderTarget.h>
#include <api/render/realtime/renderer/Lit.h>
#include <api/type/camera/Camera.h>
#include <api/type/camera/Isometric.h>
#include <api/type/camera/Profile.h>
#include <api/render/tests/device/support/Headless.h>
#include <api/render/tests/device/support/Shapes.h>
#include <api/render/tests/device/lighting/Stage.h>

#include <cstddef>
#include <cstdint>
#include <string>

#include <boost/make_shared.hpp>
#include <boost/test/unit_test.hpp>
#include <entt/entt.hpp>

using v3d::ecs::component::Transform;
using v3d::render::realtime::frame::Frame;
using v3d::render::realtime::resource::MeshHandle;
using v3d::render::realtime::resource::MeshRegistry;
using v3d::render::realtime::frame::Pass;
using v3d::render::realtime::vulkan::frame::Capture;
using v3d::render::realtime::frame::RenderTarget;
using v3d::render::realtime::renderer::Lit;
using v3d::test::cube;
using v3d::test::twoCubes;
using v3d::test::lit::colourFormat;
using v3d::test::lit::height;
using v3d::test::lit::place;
using v3d::test::lit::width;

namespace lighting = v3d::render::realtime::lighting;

namespace {

/**
 * A lit red cube, outlined, drawn through the recorder from an entity, and the checks the
 * picture has to pass. The pixel at the centre lands on the cube's top face, which faces the
 * key light and so is in the lit band of the cube's own colour. The same pixel checks the
 * winding. With the outline's faces the wrong way round, the near side of its hull covers the
 * pixel in black. With the cel pass's faces the wrong way round, the inside of the bottom face
 * shows there instead.
 *
 * @param hand the camera's hand
 * @param front the front face Lit is built with
 * @param path where the picture is written, for a person to look at
 **/
void drawLitCube(v3d::test::Headless* headless, v3d::type::camera::Profile::Hand hand, VkFrontFace front,
    const std::string& path) {
    const boost::shared_ptr<RenderTarget> target = boost::make_shared<RenderTarget>(*headless->context,
        RenderTarget::Spec{.width = width, .height = height, .colour = colourFormat, .depth = true});

    const boost::shared_ptr<v3d::asset::Manager> assets = boost::make_shared<v3d::asset::Manager>(V3D_ASSET_FIXTURES, headless->logger);

    v3d::asset::media::registerLoaders(*assets, headless->logger);
    MeshRegistry meshes(headless->logger, headless->context, assets);
    const MeshHandle crate = meshes.add("crate", cube(glm::vec4(1.0F, 0.0F, 0.0F, 1.0F)));

    Lit lit(headless->context->services(),
        Lit::Spec{.colour = colourFormat, .depth = target->depthFormat(), .shadow = VK_FORMAT_UNDEFINED, .front = front});

    entt::registry registry;
    const entt::entity entity = registry.create();
    registry.emplace<Transform>(entity);
    registry.emplace<v3d::render::realtime::component::Mesh>(entity, v3d::render::realtime::component::Mesh{crate, true});

    // type::camera's orthographic camera, which builds Vulkan clip space and so decides which
    // way round a face is on screen. Steeper than its default 45 degrees, so that the ray
    // through the centre of the picture meets the top face rather than an edge
    v3d::type::camera::Isometric orbit;
    orbit.target(glm::vec3(0.0F));
    orbit.zoom(1.5F);
    orbit.elevation(1.0471976F);
    orbit.hand(hand);
    v3d::type::camera::Camera camera;
    camera.profile().clipping(glm::vec2(0.1F, 100.0F));
    orbit.apply(&camera);
    camera.createProjection();
    camera.createView();

    // thicker than the default, which at this zoom is under a pixel and can cover no pixel
    // centre at all
    lighting::Settings settings;
    settings.outline = 0.1F;

    // the frame is built before it is begun, as an engine builds one during its tick. A scene
    // waits for its slot to be free, and a begun frame's fence is not signalled until it is
    // submitted
    Frame frame;
    const boost::shared_ptr<Pass> pass = frame.pass("lit");
    pass->target(target);
    pass->depth(true);
    pass->clearColour(glm::vec4(0.0F, 0.0F, 1.0F, 1.0F));
    pass->camera(camera.view(), camera.projection());
    pass->scene(lit.scene(lighting::pack(settings, glm::mat4(1.0F), 0.0F)));
    v3d::render::realtime::entity::meshes(registry, 1.0F, meshes, &lit, settings.outline, pass.get());

    // the pass names its own target, so draw() gives the frame no image
    Capture capture(headless->device, headless->context->ring(), headless->logger);
    headless->draw(frame, *target, &capture);

    BOOST_CHECK(headless->silent());
    BOOST_REQUIRE(capture.write(path));

    v3d::image::reader::Png png;
    const boost::shared_ptr<v3d::image::Image> picture = png.read(path).value_or(nullptr);
    BOOST_REQUIRE(picture);
    const unsigned char* centre = picture->data() + (((static_cast<std::size_t>(height / 2) * width) + (width / 2)) * 4);
    BOOST_TEST_MESSAGE("centre " << int(centre[0]) << "," << int(centre[1]) << "," << int(centre[2]));
    BOOST_CHECK_GT(centre[0], 200);
    BOOST_CHECK_LT(centre[1], 10);
    BOOST_CHECK_LT(centre[2], 10);

    // the outline is black and nothing else in the picture is, so a black pixel is one
    std::size_t outlined = 0;
    for (std::size_t texel = 0; texel < static_cast<std::size_t>(width) * height; texel++) {
        const unsigned char* at = picture->data() + (texel * 4);
        if (at[0] == 0 && at[1] == 0 && at[2] == 0) {
            outlined++;
        }
    }
    BOOST_TEST_MESSAGE("outline pixels " << outlined);
    BOOST_CHECK_GT(outlined, 0U);
}

BOOST_AUTO_TEST_SUITE(lit_scene_test)

/**
 * A lit cube, outlined, drawn through the recorder from an entity under the default camera.
 * Lighting arithmetic is left to the implementation, so there is no reference picture. The case
 * checks that the validation layer reports no errors, and checks the pixels drawLitCube names.
 *
 * The picture is always written to data_out/lit_cube.png for a person to look at.
 **/
BOOST_AUTO_TEST_CASE(a_lit_entity_is_drawn_and_silent) {
    v3d::test::Headless headless(colourFormat, width, height);
    drawLitCube(&headless, v3d::type::camera::Profile::Hand::UpCrossDirection, VK_FRONT_FACE_CLOCKWISE,
        "data_out/lit_cube.png");
}

/**
 * The same cube under a camera on the mirrored hand, which glm::lookAt builds, drawn by a Lit
 * whose front face is counter clockwise. The image is mirrored, so a Lit left at clockwise would
 * cull the faces that face the camera and draw the outline hull's near side.
 *
 * The picture is written to data_out/lit_cube_mirrored.png for a person to look at.
 **/
BOOST_AUTO_TEST_CASE(a_lit_entity_is_drawn_under_the_mirrored_hand) {
    v3d::test::Headless headless(colourFormat, width, height);
    drawLitCube(&headless, v3d::type::camera::Profile::Hand::DirectionCrossUp, VK_FRONT_FACE_COUNTER_CLOCKWISE,
        "data_out/lit_cube_mirrored.png");
}

/**
 * Creating Lit's pipelines leaves the validation layer with nothing to say, at warning severity
 * as well as at error. A pipeline that declares a vertex attribute its shader does not read is
 * a warning, not an error, so a case that counts errors alone passes over it. Every pipeline is
 * built here, the shadow casters included, in both the plain and the skinned form.
 **/
BOOST_AUTO_TEST_CASE(lit_pipelines_are_created_without_a_warning) {
    const v3d::test::Headless headless(colourFormat, width, height);
    BOOST_REQUIRE(headless.instance->validating());
    const uint32_t before = headless.instance->warnings();

    const VkFormat depth = v3d::render::realtime::vulkan::frame::DepthBuffer::chooseFormat(headless.device->physical());
    const Lit lit(headless.context->services(),
        Lit::Spec{.colour = colourFormat, .depth = depth, .shadow = depth, .front = VK_FRONT_FACE_CLOCKWISE});

    BOOST_CHECK_EQUAL(headless.instance->warnings() - before, 0U);
    BOOST_CHECK(headless.silent());
}

/**
 * A pass that turns depth writing off reaches only the pipelines that allow it. A near red cube
 * is drawn first and a far green one after it, straight behind it, in a pass with depth writing
 * off. Lit's pipelines write depth whatever the pass says, so the near cube still hides the far
 * one and the centre is red. Were the pass to reach them, the far cube would pass the depth test
 * against the clear value and draw over the near one.
 *
 * The two cubes are submitted from two registries, one after the other, so the near one is
 * drawn first whatever order a registry iterates its entities in.
 **/
BOOST_AUTO_TEST_CASE(a_pass_without_depth_writes_leaves_lit_writing) {
    v3d::test::Headless headless(colourFormat, width, height);
    const boost::shared_ptr<RenderTarget> target = boost::make_shared<RenderTarget>(*headless.context,
        RenderTarget::Spec{.width = width, .height = height, .colour = colourFormat, .depth = true});

    const boost::shared_ptr<v3d::asset::Manager> assets = boost::make_shared<v3d::asset::Manager>(V3D_ASSET_FIXTURES, headless.logger);
    v3d::asset::media::registerLoaders(*assets, headless.logger);
    MeshRegistry meshes(headless.logger, headless.context, assets);
    const MeshHandle red = meshes.add("red", cube(glm::vec4(1.0F, 0.0F, 0.0F, 1.0F)));
    const MeshHandle green = meshes.add("green", cube(glm::vec4(0.0F, 1.0F, 0.0F, 1.0F)));

    Lit lit(headless.context->services(), Lit::Spec{.colour = colourFormat, .depth = target->depthFormat(), .shadow = VK_FORMAT_UNDEFINED});

    v3d::type::camera::Isometric orbit;
    orbit.target(glm::vec3(0.0F));
    orbit.zoom(3.0F);
    v3d::type::camera::Camera camera;
    camera.profile().clipping(glm::vec2(0.1F, 100.0F));
    orbit.apply(&camera);
    camera.createProjection();
    camera.createView();

    // the far cube is three units further along the view, so an orthographic camera draws it
    // exactly behind the near one
    entt::registry nearer;
    entt::registry farther;
    place(&nearer, red, glm::vec3(0.0F), glm::vec3(1.0F), false);
    place(&farther, green, camera.profile().direction() * 3.0F, glm::vec3(1.0F), false);

    lighting::Settings settings;
    settings.outline = 0.0F;

    Frame frame;
    const boost::shared_ptr<Pass> pass = frame.pass("lit");
    pass->target(target);
    pass->depth(true);
    pass->depthWrite(false);
    pass->clearColour(glm::vec4(0.0F, 0.0F, 1.0F, 1.0F));
    pass->camera(camera.view(), camera.projection());
    pass->scene(lit.scene(lighting::pack(settings, glm::mat4(1.0F), 0.0F)));
    v3d::render::realtime::entity::meshes(nearer, 1.0F, meshes, &lit, settings.outline, pass.get());
    v3d::render::realtime::entity::meshes(farther, 1.0F, meshes, &lit, settings.outline, pass.get());

    const boost::shared_ptr<v3d::image::Image> picture = headless.picture(frame, *target, "data_out/lit_unwritten_pass.png");
    BOOST_REQUIRE(picture);
    BOOST_CHECK(headless.silent());

    const unsigned char* centre = picture->data() + (((static_cast<std::size_t>(height / 2) * width) + (width / 2)) * 4);
    BOOST_TEST_MESSAGE("centre " << int(centre[0]) << "," << int(centre[1]) << "," << int(centre[2]));
    BOOST_CHECK_GT(centre[0], 0);
    BOOST_CHECK_EQUAL(centre[1], 0);
}

/**
 * An entity whose mesh was released is skipped rather than drawn from a stale entry, so
 * meshes() submits nothing for it and nothing for its outline.
 **/
BOOST_AUTO_TEST_CASE(a_released_mesh_is_not_walked) {
    const v3d::test::Headless headless(colourFormat, width, height);
    const boost::shared_ptr<v3d::asset::Manager> assets = boost::make_shared<v3d::asset::Manager>(V3D_ASSET_FIXTURES, headless.logger);
    v3d::asset::media::registerLoaders(*assets, headless.logger);
    MeshRegistry meshes(headless.logger, headless.context, assets);
    Lit lit(headless.context->services(),
        Lit::Spec{.colour = colourFormat,
            .depth = v3d::render::realtime::vulkan::frame::DepthBuffer::chooseFormat(headless.device->physical()),
            .shadow = VK_FORMAT_UNDEFINED});

    entt::registry registry;
    const MeshHandle kept = meshes.add("kept", cube(glm::vec4(1.0F)));
    const MeshHandle released = meshes.add("released", cube(glm::vec4(1.0F)));
    for (const MeshHandle& handle : {kept, released}) {
        const entt::entity entity = registry.create();
        registry.emplace<Transform>(entity);
        registry.emplace<v3d::render::realtime::component::Mesh>(entity, v3d::render::realtime::component::Mesh{handle, true});
    }
    BOOST_REQUIRE(meshes.release(released));

    // meshes() adds each draw's object to the frame's scene, so the scene is written first
    Pass pass("lit");
    pass.scene(lit.scene(lighting::pack(lighting::Settings(), glm::mat4(1.0F), 0.0F)));
    v3d::render::realtime::entity::meshes(registry, 1.0F, meshes, &lit, 0.1F, &pass);

    // an outline and a surface for the one that is left
    BOOST_CHECK_EQUAL(pass.items().size(), 2U);
}

/**
 * A model of two parts is drawn a part at a time, each with its own base colour: one model of a
 * red cube and a green one, side by side. The lit band of each colour appears. It would not if
 * meshes() drew the whole model with one part's colour.
 *
 * The picture is written to data_out/lit_parts.png.
 **/
BOOST_AUTO_TEST_CASE(a_model_is_drawn_a_part_at_a_time) {
    v3d::test::Headless headless(colourFormat, width, height);
    const boost::shared_ptr<RenderTarget> target = boost::make_shared<RenderTarget>(*headless.context,
        RenderTarget::Spec{.width = width, .height = height, .colour = colourFormat, .depth = true});

    const boost::shared_ptr<v3d::asset::Manager> assets = boost::make_shared<v3d::asset::Manager>(V3D_ASSET_FIXTURES, headless.logger);

    v3d::asset::media::registerLoaders(*assets, headless.logger);
    MeshRegistry meshes(headless.logger, headless.context, assets);
    const MeshHandle pair = meshes.add("pair", twoCubes());

    Lit lit(headless.context->services(), Lit::Spec{.colour = colourFormat, .depth = target->depthFormat(), .shadow = VK_FORMAT_UNDEFINED});

    entt::registry registry;
    place(&registry, pair, glm::vec3(0.0F), glm::vec3(1.0F), false);

    v3d::type::camera::Isometric orbit;
    orbit.target(glm::vec3(0.0F));
    orbit.zoom(2.5F);
    orbit.elevation(1.0471976F);
    v3d::type::camera::Camera camera;
    camera.profile().clipping(glm::vec2(0.1F, 100.0F));
    orbit.apply(&camera);
    camera.createProjection();
    camera.createView();

    lighting::Settings settings;
    settings.outline = 0.0F;

    Frame frame;
    const boost::shared_ptr<Pass> pass = frame.pass("lit");
    pass->target(target);
    pass->depth(true);
    pass->clearColour(glm::vec4(0.0F, 0.0F, 1.0F, 1.0F));
    pass->camera(camera.view(), camera.projection());
    pass->scene(lit.scene(lighting::pack(settings, glm::mat4(1.0F), 0.0F)));
    v3d::render::realtime::entity::meshes(registry, 1.0F, meshes, &lit, settings.outline, pass.get());

    const boost::shared_ptr<v3d::image::Image> picture = headless.picture(frame, *target, "data_out/lit_parts.png");
    BOOST_REQUIRE(picture);
    BOOST_CHECK(headless.silent());

    // the lit band of each part's own colour, which is pure in its channel
    std::size_t red = 0;
    std::size_t green = 0;
    for (std::size_t texel = 0; texel < static_cast<std::size_t>(width) * height; texel++) {
        const unsigned char* at = picture->data() + (texel * 4);
        if (at[0] > 200 && at[1] < 10 && at[2] < 10) {
            red++;
        }
        if (at[1] > 200 && at[0] < 10 && at[2] < 10) {
            green++;
        }
    }
    BOOST_TEST_MESSAGE("red " << red << ", green " << green);
    BOOST_CHECK_GT(red, 0U);
    BOOST_CHECK_GT(green, 0U);
}

/**
 * The light's colour multiplies the lit band. The top face of a white cube faces the key and so
 * is in the lit band. It is white under a white light and red under a red one. The lit band's
 * multiplier is one and the colours are whole, so both are exact.
 **/
BOOST_AUTO_TEST_CASE(the_light_has_a_colour) {
    v3d::test::Headless headless(colourFormat, width, height);
    const boost::shared_ptr<v3d::asset::Manager> assets = boost::make_shared<v3d::asset::Manager>(V3D_ASSET_FIXTURES, headless.logger);
    v3d::asset::media::registerLoaders(*assets, headless.logger);
    MeshRegistry meshes(headless.logger, headless.context, assets);
    const MeshHandle crate = meshes.add("crate", cube(glm::vec4(1.0F)));

    entt::registry registry;
    place(&registry, crate, glm::vec3(0.0F), glm::vec3(1.0F), false);

    v3d::type::camera::Isometric orbit;
    orbit.target(glm::vec3(0.0F));
    orbit.zoom(1.5F);
    orbit.elevation(1.0471976F);
    v3d::type::camera::Camera camera;
    camera.profile().clipping(glm::vec2(0.1F, 100.0F));
    orbit.apply(&camera);
    camera.createProjection();
    camera.createView();

    for (const glm::vec3& colour : {glm::vec3(1.0F), glm::vec3(1.0F, 0.0F, 0.0F)}) {
        const boost::shared_ptr<RenderTarget> target = boost::make_shared<RenderTarget>(*headless.context,
            RenderTarget::Spec{.width = width, .height = height, .colour = colourFormat, .depth = true});
        Lit lit(headless.context->services(),
            Lit::Spec{.colour = colourFormat, .depth = target->depthFormat(), .shadow = VK_FORMAT_UNDEFINED});

        lighting::Settings settings;
        settings.outline = 0.0F;
        settings.colour = colour;

        Frame frame;
        const boost::shared_ptr<Pass> pass = frame.pass("lit");
        pass->target(target);
        pass->depth(true);
        pass->clearColour(glm::vec4(0.0F, 0.0F, 1.0F, 1.0F));
        pass->camera(camera.view(), camera.projection());
        pass->scene(lit.scene(lighting::pack(settings, glm::mat4(1.0F), 0.0F)));
        v3d::render::realtime::entity::meshes(registry, 1.0F, meshes, &lit, settings.outline, pass.get());

        const boost::shared_ptr<v3d::image::Image> picture = headless.picture(frame, *target, "data_out/lit_coloured.png");
        BOOST_REQUIRE(picture);

        const unsigned char* centre = picture->data() + (((static_cast<std::size_t>(height / 2) * width) + (width / 2)) * 4);
        BOOST_TEST_MESSAGE("centre " << int(centre[0]) << "," << int(centre[1]) << "," << int(centre[2]));
        BOOST_CHECK_EQUAL(static_cast<int>(centre[0]), 255);
        BOOST_CHECK_EQUAL(static_cast<int>(centre[1]), colour.g > 0.0F ? 255 : 0);
        BOOST_CHECK_EQUAL(static_cast<int>(centre[2]), colour.b > 0.0F ? 255 : 0);
    }
    BOOST_CHECK(headless.silent());
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
