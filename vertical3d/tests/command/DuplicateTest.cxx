/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Curve.h>
#include <api/brep/BRep.h>
#include <vertical3d/src/command/Duplicate.h>
#include <vertical3d/src/command/Insert.h>
#include <vertical3d/src/scene/deform/Stack.h>
#include <vertical3d/src/scene/item/Camera.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/Group.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Light.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/tests/support/Deformers.h>
#include <vertical3d/tests/support/Figures.h>
#include <vertical3d/tests/support/Look.h>

#include <cstdint>
#include <set>
#include <string>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec3.hpp>

namespace {

namespace item = v3d::editor::scene::item;
using v3d::editor::command::Insert;
using v3d::editor::scene::Scene;
using v3d::editor::test::look;

/**
 * A curve of one key.
 **/
v3d::animation::Curve curve() {
    return v3d::animation::Curve({ { .frame = 1.0F, .value = 2.0F } });
}

BOOST_AUTO_TEST_SUITE(duplicate_command_test)

/**
 * A copied figure has joints, slots, attachments and a skin of its own, which stand on its own
 * joints and show the same images, and the rig names the joints as the original does.
 **/
BOOST_AUTO_TEST_CASE(a_figure_is_copied_whole) {
    const v3d::editor::test::Puppet puppet;
    puppet.scene->curve(puppet.arm->id(), "rotation", curve());
    const std::string before = look(*puppet.scene);
    const boost::shared_ptr<Insert> command = v3d::editor::command::duplicate(puppet.scene, { puppet.figure, puppet.arm });
    BOOST_REQUIRE(command);
    BOOST_CHECK_EQUAL(look(*puppet.scene), before);
    command->redo();
    const std::string after = look(*puppet.scene);
    BOOST_REQUIRE_EQUAL(puppet.scene->count(), 6U);
    const boost::shared_ptr<item::flat::Figure> copy = item::as<item::flat::Figure>(puppet.scene->items()[3]);
    const boost::shared_ptr<item::flat::Joint> body = item::as<item::flat::Joint>(puppet.scene->items()[4]);
    const boost::shared_ptr<item::flat::Joint> arm = item::as<item::flat::Joint>(puppet.scene->items()[5]);
    BOOST_REQUIRE(copy && body && arm);
    BOOST_CHECK_EQUAL(body->rigName(), "body");
    BOOST_CHECK_EQUAL(arm->rigName(), "arm");
    BOOST_CHECK(arm->name() != "arm");
    BOOST_CHECK(puppet.scene->parent(arm->id()) == body);
    BOOST_CHECK(puppet.scene->curves(arm->id()).contains("rotation"));
    BOOST_CHECK(puppet.scene->selection() == v3d::editor::scene::Items{ copy });

    const item::flat::Setup& from = puppet.figure->setup();
    const item::flat::Setup& to = copy->setup();
    BOOST_REQUIRE_EQUAL(to.slots.size(), 2U);
    BOOST_CHECK_EQUAL(to.slots[0].name, "arm");
    BOOST_CHECK_EQUAL(to.slots[0].joint, arm->documentId());
    BOOST_CHECK_EQUAL(to.slots[1].joint, body->documentId());
    BOOST_REQUIRE_EQUAL(to.attachments.size(), from.attachments.size());
    BOOST_CHECK(to.attachments[1].shape == from.attachments[1].shape);
    std::set<std::int64_t> ids;
    for (const item::flat::Setup* const each : { &from, &to }) {
        for (const auto& slot : each->slots) {
            ids.insert(slot.id);
        }
        for (const auto& attachment : each->attachments) {
            ids.insert(attachment.id);
        }
        ids.insert(each->skins.front().id);
    }
    BOOST_CHECK_EQUAL(ids.size(), 12U);
    BOOST_CHECK_EQUAL(puppet.scene->images().size(), 1U);

    command->undo();
    BOOST_CHECK_EQUAL(look(*puppet.scene), before);
    command->redo();
    BOOST_CHECK_EQUAL(look(*puppet.scene), after);
}

/**
 * A joint copied within its figure copies the slots on it to the front, each with a name of its
 * own, and the rig has another name for the joint.
 **/
BOOST_AUTO_TEST_CASE(a_joint_is_copied_with_its_slots) {
    const v3d::editor::test::Puppet puppet;
    const std::string before = look(*puppet.scene);
    const boost::shared_ptr<Insert> command = v3d::editor::command::duplicate(puppet.scene, { puppet.arm });
    BOOST_REQUIRE(command);
    command->redo();
    const boost::shared_ptr<item::flat::Joint> copy = item::as<item::flat::Joint>(puppet.scene->items().back());
    BOOST_REQUIRE(copy);
    BOOST_CHECK(puppet.scene->parent(copy->id()) == puppet.body);
    BOOST_CHECK(copy->rigName() != "arm");
    const item::flat::Setup& setup = puppet.figure->setup();
    BOOST_REQUIRE_EQUAL(setup.slots.size(), 3U);
    BOOST_CHECK_EQUAL(setup.slots.back().name, "arm.001");
    BOOST_CHECK_EQUAL(setup.slots.back().joint, copy->documentId());
    command->undo();
    BOOST_CHECK_EQUAL(look(*puppet.scene), before);
}

/**
 * A copied mesh has geometry and deformers of its own, and the curve of a deformer's number goes to
 * the copy's deformer. A camera, a light and a group are copied with what they hold.
 **/
BOOST_AUTO_TEST_CASE(other_items_are_copied_with_what_they_hold) {
    const boost::shared_ptr<Scene> scene = boost::make_shared<Scene>();
    const boost::shared_ptr<item::Mesh> mesh = boost::make_shared<item::Mesh>(boost::make_shared<v3d::brep::BRep>());
    const boost::shared_ptr<item::Light> light = boost::make_shared<item::Light>();
    item::Light::Emission emission = light->emission();
    emission.intensity = 7.0F;
    light->emission(emission);
    const boost::shared_ptr<item::Group> group = boost::make_shared<item::Group>();
    group->name("Rig");
    group->translation(glm::vec3(1.0F, 2.0F, 3.0F));
    const boost::shared_ptr<item::Camera> camera = boost::make_shared<item::Camera>();
    for (const boost::shared_ptr<item::Item>& each : v3d::editor::scene::Items{ mesh, light, group, camera }) {
        scene->add(each);
    }
    scene->parent(mesh->id(), group->id());
    mesh->deformers(v3d::editor::test::offset(50, 0.5F));
    scene->nextDocumentId(60);
    const std::string path = v3d::editor::scene::deform::Stack::path(50, "x");
    BOOST_REQUIRE(scene->curve(mesh->id(), path, curve()));

    const boost::shared_ptr<Insert> command = v3d::editor::command::duplicate(scene, { light, group, camera });
    BOOST_REQUIRE(command);
    command->redo();
    BOOST_REQUIRE_EQUAL(scene->count(), 8U);
    BOOST_CHECK_EQUAL(scene->selection().size(), 3U);
    boost::shared_ptr<item::Mesh> copy;
    for (const boost::shared_ptr<item::Item>& each : scene->items()) {
        if (const boost::shared_ptr<item::Mesh> found = item::as<item::Mesh>(each); found && found != mesh) {
            copy = found;
        }
        if (const boost::shared_ptr<item::Light> found = item::as<item::Light>(each)) {
            BOOST_CHECK_EQUAL(found->emission().intensity, 7.0F);
        }
    }
    BOOST_REQUIRE(copy);
    BOOST_CHECK(copy->geometry() != mesh->geometry());
    BOOST_CHECK(scene->parent(copy->id())->translation() == group->translation());
    BOOST_REQUIRE_EQUAL(copy->deformers().deformers().size(), 1U);
    const std::int64_t id = copy->deformers().deformers().front().id;
    BOOST_CHECK(id != 50);
    BOOST_REQUIRE_EQUAL(scene->curves(copy->id()).size(), 1U);
    BOOST_CHECK(scene->curves(copy->id()).contains(v3d::editor::scene::deform::Stack::path(id, "x")));
    BOOST_CHECK(!v3d::editor::command::duplicate(scene, {}));
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
