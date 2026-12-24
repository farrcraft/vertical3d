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
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Joint.h>
#include <vertical3d/src/scene/Properties.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <cmath>
#include <cstddef>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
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

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
