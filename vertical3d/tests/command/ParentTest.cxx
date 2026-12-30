/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/brep/BRep.h>
#include <api/type/Transform.h>
#include <vertical3d/src/command/Parent.h>
#include <vertical3d/src/command/Placement.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/flat/Skin.h>
#include <vertical3d/src/scene/item/Group.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/tests/support/Figures.h>
#include <vertical3d/tests/support/Look.h>

#include <cstdint>
#include <string>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>

#include <glm/ext/quaternion_float.hpp>
#include <glm/ext/quaternion_trigonometric.hpp>
#include <glm/geometric.hpp>
#include <glm/mat4x4.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace {

/**
 * A scene of a turned, scaled group and a mesh beside it, which is not beneath it.
 **/
struct Placed final {
    boost::shared_ptr<v3d::editor::scene::Scene> scene = boost::make_shared<v3d::editor::scene::Scene>();
    boost::shared_ptr<v3d::editor::scene::item::Group> holder = boost::make_shared<v3d::editor::scene::item::Group>();
    boost::shared_ptr<v3d::editor::scene::item::Mesh> mesh =
        boost::make_shared<v3d::editor::scene::item::Mesh>(boost::make_shared<v3d::brep::BRep>());

    Placed() {
        holder->translation(glm::vec3(0.0F, 4.0F, 0.0F));
        holder->rotation(glm::angleAxis(glm::radians(90.0F), glm::vec3(0.0F, 0.0F, 1.0F)));
        holder->scale(glm::vec3(2.0F));
        mesh->translation(glm::vec3(3.0F, 1.0F, 0.0F));
        mesh->rotation(glm::angleAxis(glm::radians(30.0F), glm::vec3(0.0F, 1.0F, 0.0F)));
        scene->add(holder);
        scene->add(mesh);
    }
};

boost::shared_ptr<v3d::editor::scene::item::Mesh> emptyMesh() {
    return boost::make_shared<v3d::editor::scene::item::Mesh>(boost::make_shared<v3d::brep::BRep>());
}

/**
 * Whether two matrices place everything in the same place, to within rounding.
 **/
bool samePlace(const glm::mat4& first, const glm::mat4& second) {
    for (int column = 0; column < 4; column++) {
        if (glm::distance(first[column], second[column]) > 0.0001F) {
            return false;
        }
    }
    return true;
}

BOOST_AUTO_TEST_CASE(parent_keeps_the_world_place_test) {
    const Placed placed;
    const v3d::editor::scene::evaluation::Evaluation before = placed.scene->evaluate();
    const v3d::type::Transform own = placed.mesh->placement();

    // the mesh goes beneath the group and stays where it was in the world
    v3d::editor::command::Parent command(placed.scene, { .item = placed.mesh, .parent = placed.holder });
    BOOST_CHECK(!command.empty());
    BOOST_CHECK_EQUAL(command.name(), "parent");
    command.redo();
    BOOST_CHECK(placed.scene->parent(placed.mesh->id()) == placed.holder);
    BOOST_CHECK(samePlace(placed.scene->evaluate().placed(placed.mesh->id()).world, before.placed(placed.mesh->id()).world));

    // and moving the group now moves it
    placed.holder->translate(glm::vec3(0.0F, 0.0F, 5.0F));
    const glm::vec3 moved(placed.scene->evaluate().placed(placed.mesh->id()).world[3]);
    BOOST_CHECK_SMALL(glm::distance(moved, glm::vec3(3.0F, 1.0F, 5.0F)), 0.0001F);
    placed.holder->translate(glm::vec3(0.0F, 0.0F, -5.0F));

    // undo leaves it with no parent and its own placement
    command.undo();
    BOOST_CHECK(!placed.scene->parent(placed.mesh->id()));
    BOOST_CHECK(v3d::editor::command::same(placed.mesh->placement(), own));
}

BOOST_AUTO_TEST_CASE(parent_to_none_test) {
    const Placed placed;
    placed.scene->parent(placed.mesh->id(), placed.holder->id());
    const v3d::editor::scene::evaluation::Evaluation before = placed.scene->evaluate();

    // an item taken out from under its parent stays where it was in the world
    v3d::editor::command::Parent command(placed.scene, { .item = placed.mesh, .parent = nullptr });
    BOOST_CHECK(!command.empty());
    command.redo();
    BOOST_CHECK(!placed.scene->parent(placed.mesh->id()));
    BOOST_CHECK(samePlace(placed.scene->evaluate().placed(placed.mesh->id()).world, before.placed(placed.mesh->id()).world));

    command.undo();
    BOOST_CHECK(placed.scene->parent(placed.mesh->id()) == placed.holder);
    BOOST_CHECK(samePlace(placed.scene->evaluate().placed(placed.mesh->id()).world, before.placed(placed.mesh->id()).world));
}

BOOST_AUTO_TEST_CASE(parent_nothing_to_do_test) {
    const Placed placed;
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> outside = emptyMesh();
    placed.scene->parent(placed.mesh->id(), placed.holder->id());

    // the parent it already has, itself, an item beneath it, and an item the scene does not
    // hold each change nothing
    BOOST_CHECK(v3d::editor::command::Parent(placed.scene, { .item = placed.mesh, .parent = placed.holder }).empty());
    BOOST_CHECK(v3d::editor::command::Parent(placed.scene, { .item = placed.holder, .parent = placed.holder }).empty());
    BOOST_CHECK(v3d::editor::command::Parent(placed.scene, { .item = placed.holder, .parent = placed.mesh }).empty());
    BOOST_CHECK(v3d::editor::command::Parent(placed.scene, { .item = placed.mesh, .parent = outside }).empty());
    BOOST_CHECK(v3d::editor::command::Parent(placed.scene, { .item = outside, .parent = placed.holder }).empty());

    v3d::editor::command::Parent loop(placed.scene, { .item = placed.holder, .parent = placed.mesh });
    loop.redo();
    BOOST_CHECK(!placed.scene->parent(placed.holder->id()));
}

/**
 * A joint that goes to another figure takes its slots to the front of that figure's, and an undo
 * brings them back to their place in the draw order.
 **/
BOOST_AUTO_TEST_CASE(a_joint_takes_its_slots_to_another_figure) {
    const v3d::editor::test::Puppet first;
    const v3d::editor::test::Puppet second(first.scene);
    const std::string before = v3d::editor::test::look(*first.scene);
    v3d::editor::command::Parent command(first.scene, { .item = first.arm, .parent = second.body });
    BOOST_REQUIRE(!command.empty());
    command.redo();
    BOOST_REQUIRE_EQUAL(first.figure->setup().slots.size(), 1U);
    BOOST_CHECK_EQUAL(first.figure->setup().slots.front().name, "body");
    const v3d::editor::scene::item::flat::Setup& taken = second.figure->setup();
    BOOST_REQUIRE_EQUAL(taken.slots.size(), 3U);
    BOOST_CHECK_EQUAL(taken.slots.back().name, "arm.001");
    BOOST_CHECK_EQUAL(taken.slots.back().joint, first.arm->documentId());
    BOOST_CHECK_EQUAL(taken.skins.front().attachments.size(), 5U);
    const std::string after = v3d::editor::test::look(*first.scene);

    command.undo();
    BOOST_CHECK_EQUAL(v3d::editor::test::look(*first.scene), before);
    command.redo();
    BOOST_CHECK_EQUAL(v3d::editor::test::look(*first.scene), after);
}

/**
 * Slots whose attachments a skin of the figure holds do not go to a figure without the skin.
 **/
BOOST_AUTO_TEST_CASE(a_joint_with_a_skin_of_its_figure_stays) {
    const v3d::editor::test::Puppet first;
    const v3d::editor::test::Puppet second(first.scene);
    v3d::editor::scene::item::flat::Setup setup = first.figure->setup();
    setup.skins.push_back({ .id = first.scene->nextDocumentId(), .name = "armour", .attachments = { setup.attachments[2].id } });
    first.scene->nextDocumentId(setup.skins.back().id + 1);
    BOOST_REQUIRE(first.scene->setup(first.figure->id(), setup).has_value());
    const v3d::editor::command::Parent refused(first.scene, { .item = first.arm, .parent = second.body });
    BOOST_CHECK(refused.empty());
    BOOST_CHECK_EQUAL(refused.refused(), "the skin 'armour' holds what its slots show");
    BOOST_CHECK(v3d::editor::command::Parent(first.scene, { .item = first.body, .parent = first.arm }).refused().empty());
}

/**
 * A joint the default skin owns is the other figure's default skin's once it goes there, though no
 * slot is on it. One that another skin owns stays.
 **/
BOOST_AUTO_TEST_CASE(a_joint_takes_who_owns_it_to_another_figure) {
    const v3d::editor::test::Puppet first;
    const v3d::editor::test::Puppet second(first.scene);
    const auto tail = first.joint("tail", first.arm);
    v3d::editor::scene::item::flat::Setup setup = first.figure->setup();
    setup.skins.front().joints = { tail->documentId() };
    BOOST_REQUIRE(first.scene->setup(first.figure->id(), setup).has_value());
    const std::string before = v3d::editor::test::look(*first.scene);
    v3d::editor::command::Parent command(first.scene, { .item = tail, .parent = second.body });
    BOOST_REQUIRE(!command.empty());
    command.redo();
    BOOST_CHECK(first.figure->setup().skins.front().joints.empty());
    BOOST_CHECK(second.figure->setup().skins.front().joints == std::vector<std::int64_t>{ tail->documentId() });
    command.undo();
    BOOST_CHECK_EQUAL(v3d::editor::test::look(*first.scene), before);

    setup.skins.front().joints.clear();
    setup.skins.push_back({ .id = first.scene->nextDocumentId(), .name = "armour", .joints = { tail->documentId() } });
    first.scene->nextDocumentId(setup.skins.back().id + 1);
    BOOST_REQUIRE(first.scene->setup(first.figure->id(), setup).has_value());
    BOOST_CHECK_EQUAL(v3d::editor::command::Parent(first.scene, { .item = tail, .parent = second.body }).refused(), "the skin 'armour' owns one of its joints");
}

};  // namespace
