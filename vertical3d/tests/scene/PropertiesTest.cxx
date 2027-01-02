/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/brep/Primitives.h>
#include <vertical3d/src/scene/item/Camera.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Light.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Properties.h>
#include <vertical3d/tests/support/Deformers.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/test/unit_test.hpp>

#include <glm/ext/quaternion_float.hpp>
#include <glm/ext/quaternion_trigonometric.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec3.hpp>

namespace {

using Order = v3d::editor::scene::item::Item::Order;

/**
 * An order, and the axes it turns about from first to last.
 **/
struct Ordered final {
    Order order;
    const char* letters;
};

constexpr Ordered ORDERS[] = {
    { .order = Order::XYZ, .letters = "xyz" },
    { .order = Order::XZY, .letters = "xzy" },
    { .order = Order::YXZ, .letters = "yxz" },
    { .order = Order::YZX, .letters = "yzx" },
    { .order = Order::ZXY, .letters = "zxy" },
    { .order = Order::ZYX, .letters = "zyx" },
};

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
    v3d::editor::scene::item::Mesh mesh(v3d::brep::cube());
    BOOST_CHECK(v3d::editor::scene::declares(mesh, "rotation.y"));
    BOOST_CHECK(v3d::editor::scene::declares(v3d::editor::scene::item::Camera(), "lens.fov"));
    BOOST_CHECK(!v3d::editor::scene::declares(mesh, "lens.fov"));
    BOOST_CHECK(!v3d::editor::scene::declares(v3d::editor::scene::item::Light(), "rotation"));

    // a mesh adds the numbers of its deformers
    BOOST_CHECK(!v3d::editor::scene::declares(mesh, "deformer.3.x"));
    mesh.deformers(v3d::editor::test::offset(3, 2.0F));
    BOOST_CHECK(v3d::editor::scene::declares(mesh, "deformer.3.x"));
    BOOST_CHECK_EQUAL(v3d::editor::scene::properties(mesh).size(), 13U);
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
    const glm::quat turned = v3d::editor::scene::fromEuler(glm::vec3(10.0F, 20.0F, 30.0F), Order::XYZ);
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
    BOOST_CHECK(sameTurn(turning.placement.rotation, v3d::editor::scene::fromEuler(glm::vec3(10.0F, 20.0F, 90.0F), Order::XYZ)));
}

BOOST_AUTO_TEST_CASE(properties_euler_test) {
    // x turns first, then y, then z
    const glm::quat order = v3d::editor::scene::fromEuler(glm::vec3(90.0F, 0.0F, 90.0F), Order::XYZ);
    BOOST_CHECK_SMALL(glm::distance(order * glm::vec3(0.0F, 0.0F, 1.0F), glm::vec3(1.0F, 0.0F, 0.0F)), 0.0001F);

    // the angles come back as they went in, even past a quarter turn about y, where the other
    // set of angles that gives the same rotation is the principal one
    const glm::vec3 angles(30.0F, 200.0F, -45.0F);
    const glm::vec3 back = v3d::editor::scene::eulerNear(v3d::editor::scene::fromEuler(angles, Order::XYZ), angles, Order::XYZ);
    BOOST_CHECK_SMALL(glm::distance(back, angles), 0.01F);

    // whole turns are added to come closest to the angles given
    const glm::quat nearly = v3d::editor::scene::fromEuler(glm::vec3(0.0F, 0.0F, 350.0F), Order::XYZ);
    BOOST_CHECK_SMALL(v3d::editor::scene::eulerNear(nearly, glm::vec3(0.0F, 0.0F, -20.0F), Order::XYZ).z + 10.0F, 0.01F);
    BOOST_CHECK_SMALL(v3d::editor::scene::eulerNear(nearly, glm::vec3(0.0F, 0.0F, 700.0F), Order::XYZ).z - 710.0F, 0.01F);

    // at a quarter turn about y the angles still give the rotation back
    const glm::quat locked = v3d::editor::scene::fromEuler(glm::vec3(10.0F, 90.0F, 0.0F), Order::XYZ);
    BOOST_CHECK(sameTurn(v3d::editor::scene::fromEuler(v3d::editor::scene::eulerNear(locked, glm::vec3(0.0F), Order::XYZ), Order::XYZ), locked));
}

/**
 * Each order turns about the axes its letters name, from the first letter to the last.
 **/
BOOST_AUTO_TEST_CASE(properties_euler_order_turns_test) {
    const glm::vec3 angles(20.0F, -35.0F, 50.0F);
    const glm::vec3 point(0.3F, -0.7F, 0.5F);
    for (const Ordered& each : ORDERS) {
        BOOST_TEST_CONTEXT("order " << each.letters) {
            // the point turned by one axis at a time, in the order's letters
            glm::vec3 moved = point;
            for (const char letter : std::string_view(each.letters)) {
                const glm::length_t axis = letter - 'x';
                glm::vec3 line(0.0F);
                line[axis] = 1.0F;
                moved = glm::angleAxis(glm::radians(angles[axis]), line) * moved;
            }
            BOOST_CHECK_SMALL(glm::distance(v3d::editor::scene::fromEuler(angles, each.order) * point, moved), 0.0001F);
        }
    }
}

/**
 * In each order, angles away from the lock turned into a rotation and read back near themselves
 * come back as they went in, and the angles closest to zero give the same rotation.
 **/
BOOST_AUTO_TEST_CASE(properties_euler_order_round_trip_test) {
    // each set is the first, middle and last angle, the middle one at least ten degrees from a
    // quarter turn
    const glm::vec3 sets[] = { glm::vec3(10.0F, 20.0F, 30.0F), glm::vec3(-60.0F, 45.0F, 120.0F), glm::vec3(170.0F, -80.0F, -150.0F),
        glm::vec3(30.0F, 200.0F, -45.0F), glm::vec3(400.0F, 15.0F, -380.0F) };
    for (const Ordered& each : ORDERS) {
        for (const glm::vec3& set : sets) {
            BOOST_TEST_CONTEXT("order " << each.letters << " at " << set.x << ", " << set.y << ", " << set.z) {
                // each set gives the first, middle and last angle of the order
                glm::vec3 angles(0.0F);
                for (glm::length_t turn = 0; turn < 3; turn++) {
                    angles[each.letters[turn] - 'x'] = set[turn];
                }
                const glm::quat turned = v3d::editor::scene::fromEuler(angles, each.order);
                const glm::vec3 back = v3d::editor::scene::eulerNear(turned, angles, each.order);
                BOOST_CHECK_SMALL(glm::distance(back, angles), 0.01F);
                const glm::vec3 principal = v3d::editor::scene::eulerNear(turned, glm::vec3(0.0F), each.order);
                BOOST_CHECK(sameTurn(v3d::editor::scene::fromEuler(principal, each.order), turned));
            }
        }
    }
}

/**
 * In each order, a rotation of a quarter turn about the middle axis reads as angles that give it
 * back, with the last axis's angle taken as 0.
 **/
BOOST_AUTO_TEST_CASE(properties_euler_order_lock_test) {
    for (const Ordered& each : ORDERS) {
        for (const float quarter : { 90.0F, -90.0F }) {
            BOOST_TEST_CONTEXT("order " << each.letters << " at " << quarter) {
                const glm::length_t first = each.letters[0] - 'x';
                const glm::length_t middle = each.letters[1] - 'x';
                const glm::length_t last = each.letters[2] - 'x';
                glm::vec3 angles(0.0F);
                angles[first] = 25.0F;
                angles[middle] = quarter;
                angles[last] = -40.0F;
                const glm::quat locked = v3d::editor::scene::fromEuler(angles, each.order);
                const glm::vec3 read = v3d::editor::scene::eulerNear(locked, glm::vec3(0.0F), each.order);
                BOOST_CHECK(sameTurn(v3d::editor::scene::fromEuler(read, each.order), locked));
                BOOST_CHECK_SMALL(read[last], 0.01F);
                BOOST_CHECK_SMALL(std::abs(read[middle]) - 90.0F, 0.01F);
            }
        }
    }
}

/**
 * In each order, a rotation at a quarter turn about the middle axis, or none, reads as the same
 * angles whichever way rounding leaves its last bits. The first and last angles go round in steps
 * of 45 degrees, which takes in the half turns and the angles that two sets are as close to.
 **/
BOOST_AUTO_TEST_CASE(properties_euler_steady_test) {
    // a few times what a composed rotation is rounded by
    constexpr float rounding = 2.5e-7F;
    for (const Ordered& each : ORDERS) {
        for (const float middle : { 90.0F, -90.0F, 0.0F }) {
            for (int step = 0; step < 64; step++) {
                const int first = (step % 8) - 4;
                const int last = (step / 8) - 4;
                glm::vec3 angles(0.0F);
                angles[each.letters[0] - 'x'] = static_cast<float>(first) * 45.0F;
                angles[each.letters[1] - 'x'] = middle;
                angles[each.letters[2] - 'x'] = static_cast<float>(last) * 45.0F;
                const glm::quat exact = v3d::editor::scene::fromEuler(angles, each.order);
                const glm::vec3 read = v3d::editor::scene::eulerNear(exact, glm::vec3(0.0F), each.order);
                float apart = 0.0F;
                for (int bits = 0; bits < 16; bits++) {
                    glm::quat rounded = exact;
                    for (int part = 0; part < 4; part++) {
                        rounded[part] += (bits & (1 << part)) != 0 ? rounding : -rounding;
                    }
                    apart = std::max(apart, glm::distance(v3d::editor::scene::eulerNear(rounded, glm::vec3(0.0F), each.order), read));
                }
                BOOST_TEST_CONTEXT("order " << each.letters << " at " << angles.x << ", " << angles.y << ", " << angles.z) {
                    BOOST_CHECK_SMALL(apart, 0.01F);
                }
            }
        }
    }
}

/**
 * A rotation near the lock, and not at it, reads as the angles it was made from.
 *
 * Passes before the change: no angle was counted as at the lock unless it was exactly there. This
 * guards against a margin that is too wide.
 **/
BOOST_AUTO_TEST_CASE(properties_euler_near_the_lock_test) {
    for (const Ordered& each : ORDERS) {
        BOOST_TEST_CONTEXT("order " << each.letters) {
            glm::vec3 angles(0.0F);
            angles[each.letters[0] - 'x'] = 25.0F;
            angles[each.letters[1] - 'x'] = 89.9F;
            angles[each.letters[2] - 'x'] = -40.0F;
            const glm::vec3 read = v3d::editor::scene::eulerNear(v3d::editor::scene::fromEuler(angles, each.order), glm::vec3(0.0F), each.order);
            BOOST_CHECK_SMALL(glm::distance(read, angles), 0.1F);
        }
    }
}

/**
 * A pose's angles are read and set in its item's order.
 **/
BOOST_AUTO_TEST_CASE(properties_pose_order_test) {
    for (const Ordered& each : ORDERS) {
        BOOST_TEST_CONTEXT("order " << each.letters) {
            v3d::editor::scene::item::Light light;
            light.order(each.order);
            const glm::vec3 angles(15.0F, -25.0F, 35.0F);
            light.rotation(v3d::editor::scene::fromEuler(angles, each.order));
            const v3d::editor::scene::Pose held = v3d::editor::scene::pose(light);
            BOOST_CHECK(held.order == each.order);

            const std::map<std::string, float> found = v3d::editor::scene::values(light, glm::vec3(0.0F));
            BOOST_CHECK_SMALL(found.at("rotation.x") - angles.x, 0.01F);
            BOOST_CHECK_SMALL(found.at("rotation.y") - angles.y, 0.01F);
            BOOST_CHECK_SMALL(found.at("rotation.z") - angles.z, 0.01F);

            // one angle set keeps the other two, read in the same order
            const v3d::editor::scene::Pose turning = v3d::editor::scene::posed(v3d::editor::scene::item::Item::Kind::Light, held, { { "rotation.y", 60.0F } });
            BOOST_CHECK(sameTurn(turning.placement.rotation, v3d::editor::scene::fromEuler(glm::vec3(15.0F, 60.0F, 35.0F), each.order)));
        }
    }
}

/**
 * A new item turns in xyz, and a change of order moves its revision and not its rotation.
 **/
BOOST_AUTO_TEST_CASE(properties_item_order_test) {
    v3d::editor::scene::item::Light light;
    BOOST_CHECK(light.order() == Order::XYZ);
    const glm::quat turned = v3d::editor::scene::fromEuler(glm::vec3(10.0F, 20.0F, 30.0F), Order::XYZ);
    light.rotation(turned);
    const std::uint64_t before = light.revision();
    light.order(Order::ZXY);
    BOOST_CHECK(light.order() == Order::ZXY);
    BOOST_CHECK(light.rotation() == turned);
    BOOST_CHECK_GT(light.revision(), before);
}

BOOST_AUTO_TEST_CASE(properties_added_test) {
    // what each kind adds to its placement is its paths after the nine of the placement. Each
    // number is read back from a pose as it was written, and moves only its own path
    for (const v3d::editor::scene::item::Item::Kind kind : { v3d::editor::scene::item::Item::Kind::Mesh, v3d::editor::scene::item::Item::Kind::Camera,
        v3d::editor::scene::item::Item::Kind::Light, v3d::editor::scene::item::Item::Kind::Group, v3d::editor::scene::item::Item::Kind::Curve,
        v3d::editor::scene::item::Item::Kind::Joint, v3d::editor::scene::item::Item::Kind::Figure, v3d::editor::scene::item::Item::Kind::Lattice }) {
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
