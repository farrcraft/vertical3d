/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <vertical3d/src/scene/item/Camera.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Light.h>
#include <vertical3d/src/scene/Properties.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <set>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/test/unit_test.hpp>

#include <glm/ext/quaternion_float.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/vec3.hpp>

namespace {

/**
 * Whether two rotations turn things the same way. A quaternion and its negation do.
 **/
bool sameTurn(const glm::quat& first, const glm::quat& second) {
    return std::abs(glm::dot(glm::normalize(first), glm::normalize(second))) > 0.9999F;
}

BOOST_AUTO_TEST_CASE(properties_declared_test) {
    // every kind has its placement, and a camera and a light add what they hold
    BOOST_CHECK_EQUAL(v3d::editor::scene::properties(v3d::editor::scene::item::Item::Kind::Mesh).size(), 9U);
    BOOST_CHECK_EQUAL(v3d::editor::scene::properties(v3d::editor::scene::item::Item::Kind::Group).size(), 9U);
    BOOST_CHECK_EQUAL(v3d::editor::scene::properties(v3d::editor::scene::item::Item::Kind::Camera).size(), 13U);
    BOOST_CHECK_EQUAL(v3d::editor::scene::properties(v3d::editor::scene::item::Item::Kind::Light).size(), 15U);
    BOOST_CHECK(v3d::editor::scene::declares(v3d::editor::scene::item::Item::Kind::Mesh, "rotation.y"));
    BOOST_CHECK(v3d::editor::scene::declares(v3d::editor::scene::item::Item::Kind::Camera, "lens.fov"));
    BOOST_CHECK(!v3d::editor::scene::declares(v3d::editor::scene::item::Item::Kind::Mesh, "lens.fov"));
    BOOST_CHECK(!v3d::editor::scene::declares(v3d::editor::scene::item::Item::Kind::Light, "rotation"));
}

BOOST_AUTO_TEST_CASE(properties_changed_test) {
    const std::map<std::string, float> before{ { "translation.x", 0.0F }, { "rotation.x", 0.0F }, { "rotation.y", 0.0F }, { "rotation.z", 0.0F } };
    std::map<std::string, float> after = before;

    // nothing is changed between equal values
    BOOST_CHECK(v3d::editor::scene::changed(before, after).empty());

    // a changed value is named, and a path the first set lacks has changed
    after["translation.x"] = 1.0F;
    after["scale.x"] = 1.0F;
    BOOST_CHECK(v3d::editor::scene::changed(before, after) == std::set<std::string>({ "translation.x", "scale.x" }));

    // a changed angle names the whole rotation
    after = before;
    after["rotation.y"] = 10.0F;
    BOOST_CHECK(v3d::editor::scene::changed(before, after) == std::set<std::string>({ "rotation.x", "rotation.y", "rotation.z" }));
}

BOOST_AUTO_TEST_CASE(properties_values_test) {
    v3d::editor::scene::item::Light light;
    light.translation(glm::vec3(1.0F, 2.0F, 3.0F));
    light.scale(glm::vec3(4.0F));
    light.emission({ .colour = glm::vec3(0.25F, 0.5F, 0.75F), .intensity = 9.0F });

    const std::map<std::string, float> found = v3d::editor::scene::values(light, glm::vec3(0.0F));
    BOOST_CHECK_EQUAL(found.size(), 15U);
    BOOST_CHECK_EQUAL(found.at("translation.y"), 2.0F);
    BOOST_CHECK_EQUAL(found.at("scale.z"), 4.0F);
    BOOST_CHECK_EQUAL(found.at("emission.intensity"), 9.0F);
    BOOST_CHECK_EQUAL(found.at("emission.green"), 0.5F);
    BOOST_CHECK_SMALL(found.at("rotation.x"), 0.0001F);

    v3d::editor::scene::item::Camera camera;
    camera.lens({ .fov = 35.0F, .extent = 2.0F, .clipping = glm::vec2(0.5F, 80.0F) });
    const std::map<std::string, float> lens = v3d::editor::scene::values(camera, glm::vec3(0.0F));
    BOOST_CHECK_EQUAL(lens.at("lens.fov"), 35.0F);
    BOOST_CHECK_EQUAL(lens.at("lens.near"), 0.5F);
    BOOST_CHECK_EQUAL(lens.at("lens.far"), 80.0F);
}

BOOST_AUTO_TEST_CASE(properties_pose_test) {
    v3d::editor::scene::item::Light light;
    light.translation(glm::vec3(1.0F, 2.0F, 3.0F));
    const glm::quat turned = v3d::editor::scene::fromEuler(glm::vec3(10.0F, 20.0F, 30.0F));
    light.rotation(turned);
    light.emission({ .intensity = 5.0F });
    const std::uint64_t before = light.revision();
    const v3d::editor::scene::Pose held = v3d::editor::scene::pose(light);
    BOOST_CHECK_EQUAL(held.emission.intensity, 5.0F);

    // only the parts a value names are set, and each keeps whatever the values leave out. A
    // path the kind does not declare does nothing, and the item is not changed
    const v3d::editor::scene::Pose posed = v3d::editor::scene::posed(v3d::editor::scene::item::Item::Kind::Light, held,
        { { "translation.x", 7.0F }, { "emission.intensity", 2.0F }, { "lens.fov", 3.0F } });
    BOOST_CHECK(posed.placement.position == glm::vec3(7.0F, 2.0F, 3.0F));
    BOOST_CHECK(posed.placement.rotation == turned);
    BOOST_CHECK_EQUAL(posed.emission.intensity, 2.0F);
    BOOST_CHECK_EQUAL(posed.lens.fov, held.lens.fov);
    BOOST_CHECK_EQUAL(light.revision(), before);
    BOOST_CHECK_EQUAL(light.emission().intensity, 5.0F);

    // a rotation is set whole, from the angles named and those closest to zero for the rest
    const v3d::editor::scene::Pose turning = v3d::editor::scene::posed(v3d::editor::scene::item::Item::Kind::Light, held, { { "rotation.z", 90.0F } });
    BOOST_CHECK(sameTurn(turning.placement.rotation, v3d::editor::scene::fromEuler(glm::vec3(10.0F, 20.0F, 90.0F))));
}

BOOST_AUTO_TEST_CASE(properties_euler_test) {
    // x turns first, then y, then z
    const glm::quat order = v3d::editor::scene::fromEuler(glm::vec3(90.0F, 0.0F, 90.0F));
    BOOST_CHECK_SMALL(glm::distance(order * glm::vec3(0.0F, 0.0F, 1.0F), glm::vec3(1.0F, 0.0F, 0.0F)), 0.0001F);

    // the angles come back as they went in, even past a quarter turn about y, where the other
    // set of angles that gives the same rotation is the principal one
    const glm::vec3 angles(30.0F, 200.0F, -45.0F);
    const glm::vec3 back = v3d::editor::scene::eulerNear(v3d::editor::scene::fromEuler(angles), angles);
    BOOST_CHECK_SMALL(glm::distance(back, angles), 0.01F);

    // whole turns are added to come closest to the angles given
    const glm::quat nearly = v3d::editor::scene::fromEuler(glm::vec3(0.0F, 0.0F, 350.0F));
    BOOST_CHECK_SMALL(v3d::editor::scene::eulerNear(nearly, glm::vec3(0.0F, 0.0F, -20.0F)).z + 10.0F, 0.01F);
    BOOST_CHECK_SMALL(v3d::editor::scene::eulerNear(nearly, glm::vec3(0.0F, 0.0F, 700.0F)).z - 710.0F, 0.01F);

    // at a quarter turn about y the angles still give the rotation back
    const glm::quat locked = v3d::editor::scene::fromEuler(glm::vec3(10.0F, 90.0F, 0.0F));
    BOOST_CHECK(sameTurn(v3d::editor::scene::fromEuler(v3d::editor::scene::eulerNear(locked, glm::vec3(0.0F))), locked));
}

BOOST_AUTO_TEST_CASE(properties_added_test) {
    // what each kind adds to its placement is its paths after the nine of the placement. Each
    // number is read back from a pose as it was written, and moves only its own path
    for (const v3d::editor::scene::item::Item::Kind kind : { v3d::editor::scene::item::Item::Kind::Mesh, v3d::editor::scene::item::Item::Kind::Camera,
        v3d::editor::scene::item::Item::Kind::Light, v3d::editor::scene::item::Item::Kind::Group, v3d::editor::scene::item::Item::Kind::Curve }) {
        const std::vector<std::string>& paths = v3d::editor::scene::properties(kind);
        const std::span<const v3d::editor::scene::Pose::Property> added = v3d::editor::scene::added(kind);
        BOOST_REQUIRE_EQUAL(paths.size(), 9U + added.size());
        std::set<std::pair<std::string, std::size_t>> places;
        for (std::size_t index = 0; index < added.size(); index++) {
            const v3d::editor::scene::Pose::Property& property = added[index];
            BOOST_TEST_CONTEXT(property.path) {
                BOOST_CHECK_EQUAL(paths[9 + index], property.path);
                BOOST_CHECK(places.insert({ property.field, property.element }).second);
                v3d::editor::scene::Pose pose;
                const std::map<std::string, float> before = v3d::editor::scene::values(kind, pose, glm::vec3(0.0F));
                property.write(&pose, 0.375F);
                BOOST_CHECK_EQUAL(property.read(pose), 0.375F);
                const std::set<std::string> moved = v3d::editor::scene::changed(before, v3d::editor::scene::values(kind, pose, glm::vec3(0.0F)));
                BOOST_CHECK((moved == std::set<std::string>{ property.path }));
            }
        }
    }
    BOOST_CHECK(v3d::editor::scene::added(v3d::editor::scene::item::Item::Kind::Mesh).empty());
}

};  // namespace
