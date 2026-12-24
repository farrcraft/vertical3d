/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Pose.h>
#include <api/animation/Skeleton.h>
#include <api/animation/Solved.h>
#include <api/animation/constraint/Ik.h>
#include <api/animation/constraint/Physics.h>
#include <api/asset/Manager.h>
#include <api/asset/media/Loaders.h>
#include <api/asset/media/kind/Model.h>
#include <api/ecs/Previous.h>
#include <api/ecs/component/Mixer.h>
#include <api/ecs/component/Transform.h>
#include <api/image/Image.h>
#include <api/image/reader/Png.h>
#include <api/render/realtime/frame/Frame.h>
#include <api/render/realtime/resource/Handle.h>
#include <api/render/realtime/lighting/Settings.h>
#include <api/render/realtime/resource/MeshRegistry.h>
#include <api/render/realtime/entity/Meshes.h>
#include <api/render/realtime/frame/Pass.h>
#include <api/render/realtime/entity/Poses.h>
#include <api/render/realtime/lighting/SceneUniforms.h>
#include <api/render/realtime/lighting/Shadow.h>
#include <api/render/realtime/component/Mesh.h>
#include <api/render/realtime/vulkan/frame/Capture.h>
#include <api/render/realtime/vulkan/frame/DepthBuffer.h>
#include <api/render/realtime/frame/Recorder.h>
#include <api/render/realtime/frame/RenderTarget.h>
#include <api/render/realtime/renderer/Lit.h>
#include <api/model/Model.h>
#include <api/type/camera/Camera.h>
#include <api/type/camera/Isometric.h>
#include <api/render/tests/device/support/Headless.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <optional>
#include <string>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/test/unit_test.hpp>
#include <entt/entt.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>

using v3d::ecs::component::Mixer;
using v3d::ecs::component::Transform;
using v3d::render::realtime::frame::Frame;
using v3d::render::realtime::resource::MeshHandle;
using v3d::render::realtime::resource::MeshRegistry;
using v3d::render::realtime::frame::Pass;
using v3d::render::realtime::entity::Poses;
using v3d::render::realtime::vulkan::frame::Capture;
using v3d::render::realtime::frame::Recorder;
using v3d::render::realtime::frame::RenderTarget;
using v3d::render::realtime::renderer::Lit;

namespace lighting = v3d::render::realtime::lighting;

namespace {

const VkFormat colourFormat = VK_FORMAT_R8G8B8A8_SRGB;
const uint32_t width = 128;
const uint32_t height = 128;

// a strip bound to three joints, with a bend among its clips, made by
// api/asset/tests/generators/make_skin_fixture.ts
const char* const STRIP = "skins/bending_strip.glb";

boost::shared_ptr<v3d::asset::Manager> assets(const v3d::test::Headless& headless) {
    boost::shared_ptr<v3d::asset::Manager> manager =
        boost::make_shared<v3d::asset::Manager>(V3D_ASSET_FIXTURES, headless.logger);
    v3d::asset::media::registerLoaders(*manager, headless.logger);
    return manager;
}

/**
 * The strip as its file has it, to be given constraints.
 **/
v3d::model::Model skinned(const boost::shared_ptr<v3d::asset::Manager>& manager) {
    const boost::shared_ptr<v3d::asset::media::kind::Model> loaded =
        manager->load<v3d::asset::media::kind::Model>(STRIP).value_or(nullptr);
    BOOST_REQUIRE(loaded && loaded->model());
    return *loaded->model();
}

/**
 * Where a joint stands in the skeleton's space at rest.
 **/
glm::vec3 restOf(const v3d::animation::Skeleton& skeleton, std::size_t joint) {
    v3d::animation::Solved solved;
    solved.start(skeleton, v3d::animation::rest(skeleton));
    return glm::vec3(solved.world(joint)[3]);
}

/**
 * The strip as a static model: the same vertices, parts and materials with its skin taken off.
 **/
v3d::model::Model stripped(const boost::shared_ptr<v3d::asset::Manager>& manager) {
    v3d::model::Model model = skinned(manager);
    model.skeleton() = v3d::animation::Skeleton();
    model.influences().clear();
    model.clips().clear();
    return model;
}

/**
 * An entity drawing a mesh, laid on its back: a quarter turn about x takes the strip's +z face
 * to +y, towards a camera looking down at it.
 **/
entt::entity lay(entt::registry* registry, const MeshHandle& mesh) {
    const entt::entity entity = registry->create();
    Transform transform;
    transform.rotation = glm::angleAxis(-glm::half_pi<float>(), glm::vec3(1.0F, 0.0F, 0.0F));
    registry->emplace<Transform>(entity, transform);
    registry->emplace<v3d::render::realtime::component::Mesh>(entity, v3d::render::realtime::component::Mesh{mesh, false});
    return entity;
}

/**
 * Draw a registry's lit entities into a picture, posed, outlined, from above, and read it back.
 **/
boost::shared_ptr<v3d::image::Image> draw(v3d::test::Headless* headless, const entt::registry& registry,
    const MeshRegistry& meshes, Lit* lit, const boost::shared_ptr<RenderTarget>& target, const std::string& path) {
    v3d::type::camera::Isometric orbit;
    // the strip lies from z = 0 to z = -3 once laid down
    orbit.target(glm::vec3(0.0F, 0.0F, -1.5F));
    orbit.zoom(4.0F);
    orbit.elevation(1.0471976F);
    v3d::type::camera::Camera camera;
    camera.profile().clipping(glm::vec2(0.1F, 100.0F));
    orbit.apply(&camera);
    camera.createProjection();
    camera.createView();

    lighting::Settings settings;
    settings.outline = 0.05F;

    const Poses poses = v3d::render::realtime::entity::poses(registry, 1.0F, meshes);
    Frame frame;
    const boost::shared_ptr<Pass> pass = frame.pass("lit");
    pass->target(target);
    pass->depth(true);
    pass->clearColour(glm::vec4(0.0F, 0.0F, 1.0F, 1.0F));
    pass->camera(camera.view(), camera.projection());
    pass->scene(lit->scene(lighting::pack(settings, glm::mat4(1.0F), 0.0F),
        v3d::render::realtime::resource::TextureHandle(), poses.palette()));
    v3d::render::realtime::entity::meshes(registry, 1.0F, meshes, lit, settings.outline, pass.get(), poses);

    Capture capture(headless->device, headless->context->ring(), headless->logger);
    headless->draw(frame, *target, &capture);
    if (!capture.write(path)) {
        return boost::shared_ptr<v3d::image::Image>();
    }
    v3d::image::reader::Png png;
    return png.read(path).value_or(nullptr);
}

/**
 * How many pixels are not the clear colour, so that two blank pictures are not taken for two
 * that agree.
 **/
std::size_t covered(v3d::image::Image& picture) {
    std::size_t count = 0;
    for (std::size_t texel = 0; texel < static_cast<std::size_t>(picture.width()) * picture.height(); texel++) {
        const unsigned char* at = picture.data() + (texel * 4);
        if (at[0] != 0 || at[1] != 0 || at[2] != 255) {
            count++;
        }
    }
    return count;
}

std::size_t differing(v3d::image::Image& first, v3d::image::Image& second) {
    std::size_t count = 0;
    for (std::size_t texel = 0; texel < static_cast<std::size_t>(first.width()) * first.height(); texel++) {
        if (std::memcmp(first.data() + (texel * 4), second.data() + (texel * 4), 4) != 0) {
            count++;
        }
    }
    return count;
}

Lit makeLit(v3d::test::Headless* headless, const boost::shared_ptr<RenderTarget>& target, VkFormat shadow) {
    return Lit(headless->context->services(), Lit::Spec{.colour = colourFormat, .depth = target->depthFormat(), .shadow = shadow});
}

BOOST_AUTO_TEST_SUITE(skin_test)

/**
 * Two entities drawing the strip are posed one after the other, each palette as long as the
 * skeleton, and a static entity is not posed at all.
 **/
BOOST_AUTO_TEST_CASE(poses_are_laid_end_to_end) {
    const v3d::test::Headless headless(colourFormat, width, height);
    const boost::shared_ptr<v3d::asset::Manager> manager = assets(headless);
    MeshRegistry meshes(headless.logger, headless.context, manager);
    const MeshHandle strip = meshes.load(STRIP).value().handle;
    const MeshHandle still = meshes.add("still", stripped(manager));

    entt::registry registry;
    const entt::entity first = lay(&registry, strip);
    const entt::entity second = lay(&registry, strip);
    const entt::entity unskinned = lay(&registry, still);

    const Poses poses = v3d::render::realtime::entity::poses(registry, 1.0F, meshes);
    BOOST_CHECK_EQUAL(poses.palette().size(), 6U);
    BOOST_REQUIRE(poses.firstJoint(first) && poses.firstJoint(second));
    BOOST_CHECK_EQUAL(*poses.firstJoint(first) + *poses.firstJoint(second), 3U);
    BOOST_CHECK(!poses.firstJoint(unskinned));
    BOOST_CHECK(headless.silent());
}

/**
 * An entity with no mixer, and one playing nothing, stand in the rest pose, whose palette
 * is the identity. An entity whose mesh was released is not posed.
 **/
BOOST_AUTO_TEST_CASE(an_entity_with_nothing_playing_stands_at_rest) {
    const v3d::test::Headless headless(colourFormat, width, height);
    MeshRegistry meshes(headless.logger, headless.context, assets(headless));
    const MeshHandle strip = meshes.load(STRIP).value().handle;
    const MeshHandle doomed = meshes.add("doomed", *assets(headless)->load<v3d::asset::media::kind::Model>(STRIP).value_or(nullptr)->model());

    entt::registry registry;
    lay(&registry, strip);
    const entt::entity idle = lay(&registry, strip);
    registry.emplace<Mixer>(idle);
    const entt::entity released = lay(&registry, doomed);
    BOOST_REQUIRE(meshes.release(doomed));

    const Poses poses = v3d::render::realtime::entity::poses(registry, 1.0F, meshes);
    BOOST_CHECK(!poses.firstJoint(released));
    BOOST_REQUIRE_EQUAL(poses.palette().size(), 6U);
    for (const glm::mat4& matrix : poses.palette()) {
        BOOST_CHECK(matrix == glm::mat4(1.0F));
    }
    BOOST_CHECK(headless.silent());
}

/**
 * At its rest pose a skin draws the picture its unskinned mesh draws, byte for byte: the rest
 * palette is exactly the identity and every weight is exact, so skinning changes no vertex.
 * The case fails on a wrong stride, a joint read from the wrong attribute, a wrong first joint,
 * or a palette that never reached the set.
 *
 * The pictures are written to data_out/skinned_rest.png and data_out/unskinned_rest.png.
 **/
BOOST_AUTO_TEST_CASE(a_skin_at_rest_draws_its_unskinned_mesh) {
    v3d::test::Headless headless(colourFormat, width, height);
    const boost::shared_ptr<RenderTarget> target = boost::make_shared<RenderTarget>(*headless.context,
        RenderTarget::Spec{.width = width, .height = height, .colour = colourFormat, .depth = true});
    const boost::shared_ptr<v3d::asset::Manager> manager = assets(headless);
    MeshRegistry meshes(headless.logger, headless.context, manager);
    Lit lit = makeLit(&headless, target, VK_FORMAT_UNDEFINED);

    entt::registry posedOnes;
    lay(&posedOnes, meshes.load(STRIP).value().handle);
    entt::registry unskinned;
    lay(&unskinned, meshes.add("stripped", stripped(manager)));

    const boost::shared_ptr<v3d::image::Image> posed = draw(&headless, posedOnes, meshes, &lit, target, "data_out/skinned_rest.png");
    const boost::shared_ptr<v3d::image::Image> still = draw(&headless, unskinned, meshes, &lit, target, "data_out/unskinned_rest.png");
    BOOST_REQUIRE(posed && still);
    BOOST_CHECK(headless.silent());

    BOOST_TEST_MESSAGE("covered " << covered(*still) << ", differing " << differing(*posed, *still));
    BOOST_CHECK_GT(covered(*still), 500U);
    BOOST_CHECK_EQUAL(differing(*posed, *still), 0U);
}

/**
 * The strip bent half way through its clip is drawn, silently, and is not the strip at rest.
 *
 * The picture is written to data_out/skinned_bend.png for a person to look at.
 **/
BOOST_AUTO_TEST_CASE(a_bent_strip_is_drawn_and_silent) {
    v3d::test::Headless headless(colourFormat, width, height);
    const boost::shared_ptr<RenderTarget> target = boost::make_shared<RenderTarget>(*headless.context,
        RenderTarget::Spec{.width = width, .height = height, .colour = colourFormat, .depth = true});
    MeshRegistry meshes(headless.logger, headless.context, assets(headless));
    Lit lit = makeLit(&headless, target, VK_FORMAT_UNDEFINED);
    const MeshHandle strip = meshes.load(STRIP).value().handle;
    const std::optional<uint32_t> bend = meshes.clip(strip, "bend");
    BOOST_REQUIRE(bend);
    BOOST_CHECK(!meshes.clip(strip, "no such clip"));

    entt::registry registry;
    const entt::entity entity = lay(&registry, strip);
    const boost::shared_ptr<v3d::image::Image> rested = draw(&headless, registry, meshes, &lit, target, "data_out/skinned_rest.png");

    Mixer playing;
    playing.mixer.play(0, {.clip = *bend, .end = meshes.resolve(strip)->skin->clips[*bend].duration});
    v3d::ecs::component::advance(&playing, 0.5F);
    registry.emplace<Mixer>(entity, playing);
    const boost::shared_ptr<v3d::image::Image> bent = draw(&headless, registry, meshes, &lit, target, "data_out/skinned_bend.png");
    BOOST_REQUIRE(rested && bent);
    BOOST_CHECK(headless.silent());

    BOOST_TEST_MESSAGE("bending moved " << differing(*rested, *bent) << " pixels");
    BOOST_CHECK_GT(differing(*rested, *bent), 100U);
}

/**
 * A rig Blender built and exported - make_blender_fixture.py - drawn at the start of its bend
 * and a third and two thirds through. Each frame is silent, and each moves the strip from the
 * one before. The strip bends towards the camera here, so the change is foreshortening.
 *
 * The pictures are written to data_out/blender_bend_0.png, _1 and _2 for a person to look at.
 **/
BOOST_AUTO_TEST_CASE(an_exported_rig_is_drawn_mid_clip) {
    v3d::test::Headless headless(colourFormat, width, height);
    const boost::shared_ptr<RenderTarget> target = boost::make_shared<RenderTarget>(*headless.context,
        RenderTarget::Spec{.width = width, .height = height, .colour = colourFormat, .depth = true});
    MeshRegistry meshes(headless.logger, headless.context, assets(headless));
    Lit lit = makeLit(&headless, target, VK_FORMAT_UNDEFINED);
    const MeshHandle rig = meshes.load("skins/blender_strip.glb").value().handle;
    const std::optional<uint32_t> bend = meshes.clip(rig, "bend");
    BOOST_REQUIRE(bend);
    const float duration = meshes.resolve(rig)->skin->clips[*bend].duration;

    entt::registry registry;
    const entt::entity entity = lay(&registry, rig);
    Mixer playing;
    playing.mixer.play(0, {.clip = *bend, .end = duration});
    registry.emplace<Mixer>(entity, playing);

    std::vector<boost::shared_ptr<v3d::image::Image>> pictures;
    for (int third = 0; third < 3; third++) {
        pictures.push_back(draw(&headless, registry, meshes, &lit, target, "data_out/blender_bend_" + std::to_string(third) + ".png"));
        BOOST_REQUIRE(pictures.back());
        v3d::ecs::component::advance(registry, duration / 3.0F);
    }
    BOOST_CHECK(headless.silent());

    BOOST_CHECK_GT(covered(*pictures[0]), 500U);
    for (std::size_t frame = 1; frame < pictures.size(); frame++) {
        BOOST_TEST_MESSAGE("frame " << frame << " moved " << differing(*pictures[frame - 1], *pictures[frame]) << " pixels");
        BOOST_CHECK_GT(differing(*pictures[frame - 1], *pictures[frame]), 50U);
    }
}

/**
 * A strip whose middle joint is aimed at a target by IK is drawn bent with nothing playing. With
 * the constraint's weight at 0 it draws the picture the strip without a constraint draws.
 *
 * The picture is written to data_out/skinned_aimed.png for a person to look at.
 **/
BOOST_AUTO_TEST_CASE(a_constrained_strip_is_drawn_as_its_constraint_poses_it) {
    v3d::test::Headless headless(colourFormat, width, height);
    const boost::shared_ptr<RenderTarget> target = boost::make_shared<RenderTarget>(*headless.context,
        RenderTarget::Spec{.width = width, .height = height, .colour = colourFormat, .depth = true});
    const boost::shared_ptr<v3d::asset::Manager> manager = assets(headless);
    MeshRegistry meshes(headless.logger, headless.context, manager);
    Lit lit = makeLit(&headless, target, VK_FORMAT_UNDEFINED);
    v3d::model::Model aimed = skinned(manager);
    const glm::vec3 middle = restOf(aimed.skeleton(), 1);
    // a joint no vertex follows, level with the middle joint and to one side
    v3d::animation::Skeleton::Joint aim;
    aim.translation = middle + glm::vec3(1.0F, 0.0F, 0.0F);
    aimed.skeleton().joints.push_back(aim);
    const uint16_t followed = 3;
    const auto constrained = [&aimed](float weight) {
        v3d::model::Model model = aimed;
        model.skeleton().constraints = {boost::make_shared<v3d::animation::constraint::Ik>(
            v3d::animation::constraint::Ik::Settings{.name = "aim", .first = 1, .target = followed, .weight = weight})};
        return model;
    };

    entt::registry plain;
    lay(&plain, meshes.load(STRIP).value().handle);
    entt::registry off;
    lay(&off, meshes.add("off", constrained(0.0F)));
    entt::registry on;
    lay(&on, meshes.add("on", constrained(1.0F)));

    // a point above the middle joint is carried round to the target
    const Poses poses = v3d::render::realtime::entity::poses(on, 1.0F, meshes);
    BOOST_REQUIRE_EQUAL(poses.palette().size(), 4U);
    const glm::vec3 carried(poses.palette()[1] * glm::vec4(middle + glm::vec3(0.0F, 1.0F, 0.0F), 1.0F));
    BOOST_CHECK_SMALL(glm::distance(carried, aim.translation), 1e-4F);

    const boost::shared_ptr<v3d::image::Image> rested = draw(&headless, plain, meshes, &lit, target, "data_out/skinned_rest.png");
    const boost::shared_ptr<v3d::image::Image> unmoved = draw(&headless, off, meshes, &lit, target, "data_out/skinned_unaimed.png");
    const boost::shared_ptr<v3d::image::Image> bent = draw(&headless, on, meshes, &lit, target, "data_out/skinned_aimed.png");
    BOOST_REQUIRE(rested && unmoved && bent);
    BOOST_CHECK(headless.silent());
    BOOST_CHECK_GT(covered(*rested), 500U);
    BOOST_CHECK_EQUAL(differing(*rested, *unmoved), 0U);
    BOOST_TEST_MESSAGE("aiming moved " << differing(*rested, *bent) << " pixels");
    BOOST_CHECK_GT(differing(*rested, *bent), 100U);
}

/**
 * A strip whose end springs is posed by its entity's springs, part of the way between the last two
 * steps.
 **/
BOOST_AUTO_TEST_CASE(a_spring_is_posed_between_steps) {
    const v3d::test::Headless headless(colourFormat, width, height);
    const boost::shared_ptr<v3d::asset::Manager> manager = assets(headless);
    MeshRegistry meshes(headless.logger, headless.context, manager);
    v3d::model::Model springy = skinned(manager);
    springy.skeleton().constraints = {boost::make_shared<v3d::animation::constraint::Physics>(
        v3d::animation::constraint::Physics::Settings{.name = "end", .joint = 2})};
    const MeshHandle strip = meshes.add("springy", springy);

    entt::registry registry;
    const entt::entity entity = lay(&registry, strip);
    registry.emplace<Mixer>(entity).skeleton = boost::make_shared<const v3d::animation::Skeleton>(springy.skeleton());
    for (int step = 0; step < 4; step++) {
        v3d::ecs::snapshot<Mixer>(registry);
        registry.get<Transform>(entity).position.x += 0.1F;
        v3d::ecs::component::advance(registry, 1.0F / 60.0F);
    }

    // how far the end leans to the side at an alpha
    const auto lean = [&](float alpha) {
        const Poses poses = v3d::render::realtime::entity::poses(registry, alpha, meshes);
        return poses.palette().at(2)[1].x;
    };
    // the end lags behind a strip that moves along x
    BOOST_CHECK_LT(lean(0.0F), -0.01F);
    BOOST_CHECK_LT(lean(1.0F), lean(0.0F) - 0.01F);
    BOOST_CHECK_CLOSE(lean(0.5F), (lean(0.0F) + lean(1.0F)) / 2.0F, 1.0F);
    BOOST_CHECK(headless.silent());
}

/**
 * A skinned caster is drawn into the shadow map in its pose, not the one it was bound in. A
 * square of one joint faces the light at z = -1, a quarter of the way into the light's range.
 * The joint stands half a unit nearer the far plane, so the square is cast at z = -0.5: three
 * eighths. Cast in its bind pose it would read a quarter.
 **/
BOOST_AUTO_TEST_CASE(a_skinned_caster_casts_its_pose) {
    const uint32_t size = 16;
    v3d::test::Headless headless(colourFormat, size, size);
    const boost::shared_ptr<RenderTarget> map = boost::make_shared<RenderTarget>(*headless.context,
        RenderTarget::Spec{.width = size, .height = size, .colour = VK_FORMAT_UNDEFINED, .depth = true, .sampledDepth = true});
    if (map->depthFormat() != VK_FORMAT_D32_SFLOAT) {
        BOOST_TEST_MESSAGE("The device gives no sampled D32_SFLOAT, so there is no exact depth to compare");
        return;
    }

    // a square at z = -0.5 facing -z, towards the light, wound counter clockwise from there
    v3d::model::Model square;
    const glm::vec3 corners[4] = {{0.5F, -0.5F, -0.5F}, {-0.5F, -0.5F, -0.5F}, {-0.5F, 0.5F, -0.5F}, {0.5F, 0.5F, -0.5F}};
    for (const glm::vec3& corner : corners) {
        v3d::model::Model::Vertex vertex;
        vertex.position = corner;
        vertex.normal = glm::vec3(0.0F, 0.0F, -1.0F);
        square.vertices().push_back(vertex);
        v3d::model::Model::Influence influence;
        influence.weights = glm::vec4(1.0F, 0.0F, 0.0F, 0.0F);
        square.influences().push_back(influence);
    }
    square.indices() = {0, 1, 2, 0, 2, 3};
    square.materials().emplace_back();
    square.parts().push_back({0, 6, 0});
    v3d::animation::Skeleton::Joint joint;
    joint.translation = glm::vec3(0.0F, 0.0F, 0.5F);
    square.skeleton().joints.push_back(joint);

    MeshRegistry meshes(headless.logger, headless.context, assets(headless));
    const MeshHandle handle = meshes.add("square", square);
    Lit lit(headless.context->services(),
        Lit::Spec{.colour = colourFormat,
            .depth = v3d::render::realtime::vulkan::frame::DepthBuffer::chooseFormat(headless.device->physical()),
            .shadow = map->depthFormat()});

    entt::registry registry;
    const entt::entity entity = registry.create();
    Transform transform;
    transform.position = glm::vec3(0.0F, 0.0F, -0.5F);
    registry.emplace<Transform>(entity, transform);
    registry.emplace<v3d::render::realtime::component::Mesh>(entity, v3d::render::realtime::component::Mesh{handle, true});

    // the light looks along +z from two units out over a sphere of one, as the static case's
    const glm::mat4 light = lighting::shadowLight(glm::vec3(0.0F, 0.0F, -1.0F), {.centre = glm::vec3(0.0F), .radius = 1.0F});
    const Poses poses = v3d::render::realtime::entity::poses(registry, 1.0F, meshes);

    Frame frame;
    const boost::shared_ptr<Pass> pass = frame.pass("shadow");
    pass->target(map);
    pass->depth(true);
    pass->scene(lit.scene(lighting::pack(lighting::Settings(), light, 1.0F / size),
        v3d::render::realtime::resource::TextureHandle(), poses.palette()));
    pass->depthBias(0.0F, 0.0F);
    v3d::render::realtime::entity::casters(registry, 1.0F, meshes, &lit, pass.get(), poses);
    BOOST_CHECK_EQUAL(pass->items().size(), 1U);

    Capture capture(headless.device, headless.context->ring(), headless.logger);
    headless.draw(frame, *map, &capture, v3d::test::Headless::Read::Depth);

    BOOST_CHECK(headless.silent());
    const std::vector<float> depths = capture.depth();
    BOOST_REQUIRE_EQUAL(depths.size(), static_cast<std::size_t>(size) * size);
    BOOST_CHECK_EQUAL(depths[(static_cast<std::size_t>(8) * size) + 8], 0.375F);
    BOOST_CHECK_EQUAL(depths[0], 1.0F);
}

/**
 * A skinned mesh released while a frame draws it keeps the frame silent, as a static one does.
 **/
BOOST_AUTO_TEST_CASE(a_skinned_mesh_released_in_flight_outlives_its_frame) {
    v3d::test::Headless headless(colourFormat, width, height);
    const boost::shared_ptr<RenderTarget> target = boost::make_shared<RenderTarget>(*headless.context,
        RenderTarget::Spec{.width = width, .height = height, .colour = colourFormat, .depth = true});
    MeshRegistry meshes(headless.logger, headless.context, assets(headless));
    Lit lit = makeLit(&headless, target, VK_FORMAT_UNDEFINED);
    const MeshHandle strip = meshes.load(STRIP).value().handle;

    entt::registry registry;
    lay(&registry, strip);
    const Poses poses = v3d::render::realtime::entity::poses(registry, 1.0F, meshes);
    Frame frame;
    const boost::shared_ptr<Pass> pass = frame.pass("lit");
    pass->target(target);
    pass->depth(true);
    pass->scene(lit.scene(lighting::pack(lighting::Settings(), glm::mat4(1.0F), 0.0F),
        v3d::render::realtime::resource::TextureHandle(), poses.palette()));
    v3d::render::realtime::entity::meshes(registry, 1.0F, meshes, &lit, 0.0F, pass.get(), poses);

    VkCommandBuffer commands = headless.context->ring()->begin();
    Recorder::record(commands, frame, Recorder::Target(), *headless.context->resources(),
        headless.context->frameUniforms().get());
    headless.submit(commands);

    BOOST_CHECK(meshes.release(strip));
    for (uint32_t turn = 0; turn <= headless.context->ring()->framesInFlight(); turn++) {
        headless.submit(headless.context->ring()->begin());
    }
    headless.context->ring()->waitIdle();
    BOOST_CHECK(headless.silent());
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
