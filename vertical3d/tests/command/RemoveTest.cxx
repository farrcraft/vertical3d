/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Curve.h>
#include <vertical3d/src/command/Remove.h>
#include <vertical3d/src/scene/item/Group.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/tests/support/Figures.h>
#include <vertical3d/tests/support/Look.h>

#include <string>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>

namespace {

using v3d::editor::test::look;

/**
 * A curve of one key.
 **/
v3d::animation::Curve curve() {
    return v3d::animation::Curve({ { .frame = 1.0F, .value = 2.0F } });
}

BOOST_AUTO_TEST_SUITE(remove_command_test)

/**
 * A joint goes with what is beneath it, its curves and the slots that stand on them, and an undo
 * puts each back in its place.
 **/
BOOST_AUTO_TEST_CASE(a_deleted_joint_takes_its_slots_and_comes_back) {
    const v3d::editor::test::Puppet puppet;
    puppet.scene->add(boost::make_shared<v3d::editor::scene::item::Group>());
    puppet.scene->curve(puppet.arm->id(), "rotation", curve());
    const std::string before = look(*puppet.scene);

    v3d::editor::command::Remove command(puppet.scene, { puppet.arm, puppet.body });
    BOOST_CHECK_EQUAL(command.size(), 2U);
    BOOST_CHECK_EQUAL(command.slots(), 2U);
    BOOST_CHECK_EQUAL(look(*puppet.scene), before);
    command.redo();
    const std::string after = look(*puppet.scene);
    BOOST_CHECK_EQUAL(puppet.scene->count(), 2U);
    BOOST_CHECK(puppet.figure->setup().slots.empty());
    BOOST_CHECK(puppet.figure->setup().attachments.empty());
    BOOST_CHECK_EQUAL(puppet.scene->images().size(), 1U);

    command.undo();
    BOOST_CHECK_EQUAL(look(*puppet.scene), before);
    BOOST_CHECK(puppet.scene->selection() == v3d::editor::scene::Items{ puppet.body });
    command.redo();
    BOOST_CHECK_EQUAL(look(*puppet.scene), after);
}

/**
 * A whole figure goes and comes back. What is not in the scene is
 * nothing to delete.
 **/
BOOST_AUTO_TEST_CASE(a_deleted_figure_comes_back_whole) {
    const v3d::editor::test::Puppet puppet;
    const std::string before = look(*puppet.scene);
    v3d::editor::command::Remove command(puppet.scene, { puppet.figure });
    command.redo();
    BOOST_CHECK_EQUAL(puppet.scene->count(), 0U);
    BOOST_CHECK(v3d::editor::command::Remove(puppet.scene, { puppet.figure }).empty());
    command.undo();
    BOOST_CHECK_EQUAL(look(*puppet.scene), before);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
