/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/film/Compare.h>
#include <moya/libmoya/film/Snapshot.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Kinds.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/Value.h>
#include <moya/tests/renders/lights/Lighting.h>
#include <moya/tests/support/Tracing.h>

#include <string>

#include <boost/test/unit_test.hpp>

#include <glm/vec2.hpp>

namespace v3d::moya::tracing {
namespace {

namespace film = v3d::moya::film;
namespace scene = v3d::moya::scene;

using lighting::black;
using lighting::diskAbove;
using lighting::flipped;
using lighting::kSide;
using lighting::plane;
using lighting::rendered;
using lighting::sky;
using lighting::sumInside;
using lighting::viewed;

// a light linked to one of two spheres lights that sphere alone, by each strategy and each way of
// picking: a disk light, and a dome light beside the tree. The other sphere is black, since a
// diffuse limit of one leaves it no light by way of the first. Each sphere is measured well inside
// its edge, where the pixel filter reaches no light behind it
BOOST_AUTO_TEST_CASE(moya_lights_a_linked_light_lights_only_the_instances_it_names_test) {
    for (const char * kind : { "diskLight", "domeLight" }) {
        for (const char * picking : { "tree", "power" }) {
            for (const char * strategy : { "light", "bsdf", "mis" }) {
                BOOST_TEST_CONTEXT(kind << " " << picking << " " << strategy) {
                    scene::Scene scene(scene::kinds());
                    const scene::Handle options = viewed(scene, 16, 5.0F, glm::vec2 { 0.0F }, 1.5F);
                    scene.set(options, "lightSampling", scene::Value::string(strategy));
                    scene.set(options, "lightPicking", scene::Value::string(picking));
                    scene.set(options, "diffuseDepth", scene::Value::integer(1));
                    const scene::Handle ball = scene.create("sphere", "ball");
                    scene.set(ball, "radius", scene::Value::number(0.5F));
                    const scene::Handle left = instanced(scene, "left", ball, {}, moved(-0.8F, 0.0F, 0.0F));
                    instanced(scene, "right", ball, {}, moved(0.8F, 0.0F, 0.0F));
                    const scene::Handle light = std::string(kind) == "diskLight" ? diskAbove(scene, 1.0F, 2.0F) : sky(scene, "");
                    scene.set(light, "includeRoot", scene::Value::integer(0));
                    scene.set(light, "instances", scene::Value::handles({ left }));
                    const film::Snapshot snapshot = rendered(scene);
                    BOOST_TEST(sumInside(snapshot, 1.5F, glm::vec2 { -0.8F, 0.0F }, 0.3F) > 0.0F);
                    BOOST_TEST(sumInside(snapshot, 1.5F, glm::vec2 { 0.8F, 0.0F }, 0.3F) == 0.0F);
                }
            }
        }
    }
}

// a light names an instance in a group, and lights what that instance places wherever the group
// is placed. A second placing of the group's other member is left dark
BOOST_AUTO_TEST_CASE(moya_lights_a_linked_light_lights_an_instance_it_names_within_a_group_test) {
    scene::Scene scene(scene::kinds());
    const scene::Handle options = viewed(scene, 16, 5.0F, glm::vec2 { 0.0F }, 1.5F);
    scene.set(options, "diffuseDepth", scene::Value::integer(1));
    const scene::Handle ball = scene.create("sphere", "ball");
    scene.set(ball, "radius", scene::Value::number(0.4F));
    const scene::Handle group = scene.create("group", "pair");
    const scene::Handle upper = instanced(scene, "upper", ball, group, moved(0.0F, -0.6F, 0.0F));
    instanced(scene, "lower", ball, group, moved(0.0F, 0.6F, 0.0F));
    instanced(scene, "west", group, {}, moved(-0.8F, 0.0F, 0.0F));
    instanced(scene, "east", group, {}, moved(0.8F, 0.0F, 0.0F));
    const scene::Handle light = diskAbove(scene, 1.0F, 2.0F);
    scene.set(light, "includeRoot", scene::Value::integer(0));
    scene.set(light, "instances", scene::Value::handles({ upper }));
    const film::Snapshot snapshot = rendered(scene);
    for (const float x : { -0.8F, 0.8F }) {
        BOOST_TEST(sumInside(snapshot, 1.5F, glm::vec2 { x, -0.6F }, 0.2F) > 0.0F);
        BOOST_TEST(sumInside(snapshot, 1.5F, glm::vec2 { x, 0.6F }, 0.2F) == 0.0F);
    }
}

/**
 * A white plane under two disk lights, found by a strategy, with a black disk wider than the plane
 * between them that camera rays see through. The first light's shadow link names the cover while
 * castsFirst holds, and nothing otherwise. The second's names every instance. Without the cover,
 * the first light is alone.
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - covered, then whether it casts
film::Snapshot shadowLinked(const char * strategy, bool covered, bool castsFirst) {
    scene::Scene scene(scene::kinds());
    const scene::Handle options = viewed(scene, 64, 5.0F, glm::vec2 { 0.0F }, 0.25F);
    scene.set(options, "lightSampling", scene::Value::string(strategy));
    plane(scene);
    const scene::Handle first = diskAbove(scene, 0.5F, 2.0F);
    if (!covered) {
        return rendered(scene);
    }
    const scene::Handle cover = scene.create("disk", "cover");
    scene.set(cover, "radius", scene::Value::number(200.0F));
    black(scene, cover);
    const scene::Handle placed = instanced(scene, "cover", cover, {}, moved(0.0F, 0.0F, -1.0F));
    scene.set(placed, "camera", scene::Value::integer(0));
    scene.set(first, "shadowIncludeRoot", scene::Value::integer(0));
    scene.set(first, "shadowInstances", castsFirst ? scene::Value::handles({ placed }) : scene::Value::handles({}));
    const scene::Handle second = scene.create("diskLight", "second");
    scene.set(second, "radius", scene::Value::number(0.5F));
    scene.set(second, "transform", scene::Value::matrix(flipped(moved(0.3F, 0.0F, -2.0F))));
    return rendered(scene);
}

// a light's shadow link that leaves the cover out lights the plane through it, as though the
// cover were not there, by each strategy. A second light is still shadowed by the cover, and the
// first is too once its shadow link names the cover
BOOST_AUTO_TEST_CASE(moya_lights_a_shadow_link_casts_shadows_only_from_the_instances_it_names_test) {
    for (const char * strategy : { "light", "bsdf", "mis" }) {
        BOOST_TEST_CONTEXT(strategy) {
            const film::Snapshot open = shadowLinked(strategy, false, false);
            const film::Snapshot through = shadowLinked(strategy, true, false);
            BOOST_TEST(film::mean(open, { 0, 0 }, { kSide, kSide }).value > 0.0F);
            BOOST_TEST(film::sigmas(film::mean(through, { 0, 0 }, { kSide, kSide }), film::mean(open, { 0, 0 }, { kSide, kSide })) < 3.0F);
            BOOST_TEST(film::furthest(through, open).sigmas < 5.0F);
            BOOST_TEST(film::mean(shadowLinked(strategy, true, true), { 0, 0 }, { kSide, kSide }).value == 0.0F);
        }
    }
}

};  // namespace

};  // namespace v3d::moya::tracing
