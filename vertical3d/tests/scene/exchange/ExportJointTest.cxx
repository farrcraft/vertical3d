/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Curve.h>
#include <api/interchange/Channel.h>
#include <api/interchange/Node.h>
#include <api/interchange/Scene.h>
#include <api/type/Transform.h>
#include <vertical3d/src/scene/exchange/Export.h>
#include <vertical3d/src/scene/item/flat/Inherit.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/Pose.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Joint.h>
#include <vertical3d/src/scene/Properties.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/tests/support/Figures.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <optional>
#include <string>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace {

namespace scene = v3d::editor::scene;
using v3d::interchange::Channel;

BOOST_AUTO_TEST_SUITE(export_joint_test)

/**
 * A joint is written as a node that names nothing, standing where its rest and its pose put it. Its
 * keys are measured in its parent's space too, since a node has no rest to measure them from.
 **/
BOOST_AUTO_TEST_CASE(a_joint_becomes_a_node_where_it_stands) {
    scene::Scene made;
    const boost::shared_ptr<scene::item::Joint> hip = boost::make_shared<scene::item::Joint>();
    const boost::shared_ptr<scene::item::Joint> knee = boost::make_shared<scene::item::Joint>();
    hip->rest({ .position = glm::vec3(0.0F, 5.0F, 0.0F) });
    hip->translation(glm::vec3(1.0F, 0.0F, 0.0F));
    knee->rest({ .position = glm::vec3(2.0F, 0.0F, 0.0F), .rotation = scene::fromEuler(glm::vec3(0.0F, 90.0F, 0.0F), scene::item::Item::Order::XYZ),
        .scale = glm::vec3(2.0F) });
    made.add(hip);
    made.add(knee);
    made.parent(knee->id(), hip->id());
    v3d::animation::Curve moved;
    moved.set(0.0F, 0.0F);
    moved.set(24.0F, 3.0F);
    v3d::animation::Curve grown;
    grown.set(0.0F, 1.0F);
    grown.set(24.0F, 1.5F);
    v3d::animation::Curve turned;
    turned.set(0.0F, 0.0F);
    turned.set(24.0F, 60.0F);
    BOOST_REQUIRE(made.curve(knee->id(), "translation.x", moved));
    BOOST_REQUIRE(made.curve(knee->id(), "scale.x", grown));
    BOOST_REQUIRE(made.curve(knee->id(), "rotation.z", turned));

    const scene::exchange::Export exported = scene::exchange::exportScene(made, {});
    BOOST_REQUIRE_EQUAL(exported.scene.nodes.size(), 2U);
    BOOST_CHECK(exported.notes.empty());
    const v3d::interchange::Node& hipNode = exported.scene.nodes[0];
    BOOST_CHECK(!hipNode.mesh && !hipNode.camera && !hipNode.light);
    BOOST_CHECK(hipNode.placement.position == glm::vec3(1.0F, 5.0F, 0.0F));
    BOOST_CHECK(exported.scene.nodes[1].parent == 0U);

    std::size_t channels = 0;
    for (const Channel& channel : exported.scene.channels) {
        BOOST_REQUIRE_EQUAL(channel.node, 1U);
        const v3d::type::Transform last = made.evaluate(24.0F).pose(*knee).stands();
        if (channel.path == Channel::Path::Translation) {
            BOOST_CHECK_SMALL(glm::distance(glm::vec3(channel.values.back()), last.position), 1e-4F);
            BOOST_CHECK_SMALL(glm::distance(glm::vec3(channel.values.front()), glm::vec3(2.0F, 0.0F, 0.0F)), 1e-4F);
            channels++;
        } else if (channel.path == Channel::Path::Scale) {
            BOOST_CHECK_SMALL(glm::distance(glm::vec3(channel.values.back()), glm::vec3(3.0F, 2.0F, 2.0F)), 1e-4F);
            channels++;
        } else if (channel.path == Channel::Path::Rotation) {
            const glm::vec4 value = channel.values.back();
            BOOST_CHECK_GT(std::abs(glm::dot(value, glm::vec4(last.rotation.x, last.rotation.y, last.rotation.z, last.rotation.w))), 1.0F - 1e-4F);
            channels++;
        }
    }
    BOOST_CHECK_EQUAL(channels, 3U);
}

/**
 * A 2D joint is written as a node in the plane at z = 0, and its keys as channels of it. What a
 * node cannot hold is noted.
 **/
BOOST_AUTO_TEST_CASE(a_flat_joint_becomes_a_node_in_its_plane) {
    scene::Scene made;
    const boost::shared_ptr<scene::item::flat::Joint> hip = boost::make_shared<scene::item::flat::Joint>();
    const boost::shared_ptr<scene::item::flat::Joint> knee = boost::make_shared<scene::item::flat::Joint>();
    hip->name("Hip");
    knee->name("Knee");
    hip->pose({ .own = { .translation = glm::vec2(1.0F, 0.0F) }, .rest = { .translation = glm::vec2(0.0F, 5.0F), .scale = glm::vec2(2.0F, 3.0F) } });
    knee->pose({ .rest = { .rotation = 30.0F } });
    made.add(hip);
    made.add(knee);
    made.parent(knee->id(), hip->id());
    BOOST_REQUIRE(made.curve(knee->id(), "translation.y", v3d::animation::Curve({ { .frame = 0.0F, .value = 0.0F }, { .frame = 24.0F, .value = 3.0F } })));
    BOOST_REQUIRE(made.curve(knee->id(), "rotation", v3d::animation::Curve({ { .frame = 0.0F, .value = 0.0F }, { .frame = 24.0F, .value = 540.0F } })));

    const scene::exchange::Export exported = scene::exchange::exportScene(made, {});
    BOOST_REQUIRE_EQUAL(exported.scene.nodes.size(), 2U);
    BOOST_CHECK(exported.notes.empty());
    BOOST_CHECK(exported.scene.nodes[0].placement.position == glm::vec3(1.0F, 5.0F, 0.0F));
    BOOST_CHECK(exported.scene.nodes[0].placement.scale == glm::vec3(2.0F, 3.0F, 1.0F));
    BOOST_REQUIRE_EQUAL(exported.scene.channels.size(), 2U);
    for (const Channel& channel : exported.scene.channels) {
        if (channel.path == Channel::Path::Translation) {
            BOOST_CHECK_SMALL(glm::distance(glm::vec3(channel.values.back()), glm::vec3(0.0F, 3.0F, 0.0F)), 1e-4F);
        } else {
            // a turn and a half is sampled, so the node turns the whole way round
            BOOST_CHECK(channel.path == Channel::Path::Rotation);
            BOOST_CHECK_GT(channel.values.size(), 20U);
            BOOST_CHECK_CLOSE(std::abs(channel.values.back().z), std::sin(glm::radians(285.0F)) * -1.0F, 1e-2F);
        }
    }

    scene::item::flat::Pose sheared = knee->pose();
    sheared.own.shear.x = 10.0F;
    sheared.inherit = scene::item::flat::Inherit::NoScale;
    knee->pose(sheared);
    const std::vector<std::string> notes = scene::exchange::exportScene(made, {}).notes;
    BOOST_REQUIRE_EQUAL(notes.size(), 2U);
    BOOST_CHECK_NE(notes[0].find("Knee is sheared"), std::string::npos);
    BOOST_CHECK_NE(notes[1].find("Knee does not inherit"), std::string::npos);
}

/**
 * A figure is written as a node with its joints and its parts beneath it. One note says what of the
 * figure that leaves out.
 **/
BOOST_AUTO_TEST_CASE(a_figure_is_a_node_above_its_joints) {
    const v3d::editor::test::Puppet puppet;
    const scene::exchange::Export exported = scene::exchange::exportScene(*puppet.scene, {});
    BOOST_CHECK_EQUAL(exported.scene.nodes.size(), 5U);
    BOOST_CHECK(exported.scene.nodes[3].parent == std::optional<std::size_t>(0));
    BOOST_CHECK(exported.scene.nodes[4].parent == std::optional<std::size_t>(0));
    BOOST_REQUIRE_EQUAL(exported.notes.size(), 1U);
    BOOST_CHECK_NE(exported.notes.front().find("figure Figure is written as a mesh for each part it shows"), std::string::npos);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
