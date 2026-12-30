/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <vertical3d/src/command/Duplicate.h>
#include <vertical3d/src/command/figure/Change.h>
#include <vertical3d/src/command/figure/Meshes.h>
#include <vertical3d/src/command/figure/Outlines.h>
#include <vertical3d/src/command/figure/Regions.h>
#include <vertical3d/src/command/figure/Skins.h>
#include <vertical3d/src/command/figure/Slots.h>
#include <vertical3d/src/command/Insert.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/flat/Skin.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/tests/support/Figures.h>
#include <vertical3d/tests/support/Look.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <variant>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

namespace {

namespace figure = v3d::editor::command::figure;
namespace flat = v3d::editor::scene::item::flat;
using v3d::editor::test::look;

/**
 * A puppet, with what runs a change of its figure.
 **/
struct Dressed : v3d::editor::test::Puppet {
    figure::Change::Subject subject(const std::string& skin, const std::string& slot = "", const std::string& region = "") const {
        return { .scene = scene, .figure = figure, .slot = slot, .region = region, .skin = skin };
    }

    /**
     * Do a change, undo it and do it again, and check that the scene is the same each time.
     * @return what it says it did
     **/
    std::string run(const figure::Change::Made& made) const {
        BOOST_REQUIRE_MESSAGE(made.has_value(), (made ? std::string() : made.error().reason));
        BOOST_CHECK(!(*made)->empty());
        const std::string before = look(*scene);
        (*made)->redo();
        const std::string after = look(*scene);
        BOOST_CHECK(before != after);
        (*made)->undo();
        BOOST_CHECK_EQUAL(look(*scene), before);
        (*made)->redo();
        BOOST_CHECK_EQUAL(look(*scene), after);
        return (*made)->said();
    }

    static std::string refused(const figure::Change::Made& made) {
        return made ? std::string() : made.error().reason;
    }

    const flat::Skin& skin(const std::string& name) const {
        const flat::Skin* const found = figure->setup().skin(name);
        BOOST_REQUIRE(found != nullptr);
        return *found;
    }

    std::vector<std::string> names() const {
        std::vector<std::string> found;
        for (const flat::Skin& each : figure->setup().skins) {
            found.push_back(each.name);
        }
        return found;
    }
};

using Names = std::vector<std::string>;

BOOST_AUTO_TEST_SUITE(figure_skins_test)

/**
 * Skins are added, copied, named and ordered after the default skin, which stays the first.
 **/
BOOST_FIXTURE_TEST_CASE(skins_are_added_copied_named_and_ordered, Dressed) {
    BOOST_CHECK_EQUAL(run(figure::addSkin(subject(""), "red")), "added the skin red");
    BOOST_CHECK_EQUAL(run(figure::addSkin(subject(""), "red")), "added the skin red.001");
    BOOST_CHECK_EQUAL(run(figure::renameSkin(subject("red.001"), "blue")), "renamed the skin red.001 to blue");
    run(figure::putInSkin(subject("", "body", "torso"), "red"));
    run(figure::ownJoints(subject("red"), { arm }));
    BOOST_CHECK_EQUAL(run(figure::duplicateSkin(subject("red"), "")), "copied the skin red as red.001");
    BOOST_CHECK((names() == Names{ "default", "red", "red.001", "blue" }));
    BOOST_CHECK(skin("red.001").attachments == skin("red").attachments);
    BOOST_CHECK(skin("red.001").joints == skin("red").joints);
    BOOST_CHECK_EQUAL(run(figure::reorderSkin(subject("red.001"), 3)), "moved the skin red.001 to place 3");
    BOOST_CHECK((names() == Names{ "default", "red", "blue", "red.001" }));

    BOOST_CHECK_EQUAL(refused(figure::reorderSkin(subject("red"), 0)), "reorder skin: default is the default skin, which stays the first");
    BOOST_CHECK_EQUAL(refused(figure::reorderSkin(subject("default"), 1)), "reorder skin: default is the default skin, which stays the first");
    BOOST_CHECK_EQUAL(refused(figure::reorderSkin(subject("red"), 4)), "reorder skin: the last skin is at place 3");
    BOOST_CHECK_EQUAL(refused(figure::renameSkin(subject("red"), "")), "rename skin: a name is given");
    BOOST_CHECK_EQUAL(refused(figure::renameSkin(subject("green"), "x")), "rename skin: " + figure->name() + " has no skin called green");
}

/**
 * A figure wears one skin, and the default one is worn when none is named.
 **/
BOOST_FIXTURE_TEST_CASE(a_figure_wears_a_skin, Dressed) {
    run(figure::addSkin(subject(""), "red"));
    BOOST_CHECK_EQUAL(figure->setup().shown().name, "default");
    BOOST_CHECK_EQUAL(run(figure::wearSkin(subject("red"))), "put the skin red on " + figure->name());
    BOOST_CHECK_EQUAL(figure->setup().shown().name, "red");
    const figure::Change::Made again = figure::wearSkin(subject("red"));
    BOOST_REQUIRE(again.has_value());
    BOOST_CHECK((*again)->empty());
    run(figure::wearSkin(subject("")));
    BOOST_CHECK_EQUAL(figure->setup().worn, 0);
}

/**
 * A skin takes a region under a name another skin has, and a change of a region finds the one the
 * figure shows unless a skin is named.
 **/
BOOST_FIXTURE_TEST_CASE(a_name_gives_each_skin_a_region_of_its_own, Dressed) {
    run(figure::addSkin(subject(""), "red"));
    run(figure::makeMesh(subject("", "body", "torso"), {}));
    BOOST_CHECK_EQUAL(run(figure::linkMesh(subject("", "body", "torso"), {}, { .slot = "body", .skin = "red" })), "linked the mesh torso of the slot body to torso");
    BOOST_REQUIRE_EQUAL(figure->setup().attachments.size(), 4U);
    const flat::Attachment& linked = figure->setup().attachments.back();
    BOOST_CHECK_EQUAL(linked.name, "torso");
    BOOST_CHECK(skin("red").attachments == std::vector<std::int64_t>{ linked.id });
    BOOST_CHECK_EQUAL(skin("default").attachments.size(), 3U);

    const auto red = [this](std::size_t place) {
        return std::visit([](const auto& shape) {
            if constexpr (requires { shape.colour; }) {
                return shape.colour.r;
            } else {
                return -1.0F;
            }
        }, figure->setup().attachments[place].shape);
    };
    run(figure::colourRegion(subject("", "body", "torso"), glm::vec4(0.25F)));
    BOOST_CHECK_EQUAL(red(0), 0.25F);
    BOOST_CHECK_EQUAL(red(3), 1.0F);
    run(figure::wearSkin(subject("red")));
    run(figure::colourRegion(subject("", "body", "torso"), glm::vec4(0.5F)));
    BOOST_CHECK_EQUAL(red(3), 0.5F);
    run(figure::colourRegion(subject("default", "body", "torso"), glm::vec4(0.75F)));
    BOOST_CHECK_EQUAL(red(0), 0.75F);
    BOOST_CHECK_EQUAL(red(3), 0.5F);

    // a name is taken only by what shares a skin
    run(figure::addPoint(subject("red", "arm"), glm::vec2(0.0F), 0.0F, "wave"));
    BOOST_CHECK_EQUAL(figure->setup().attachments.back().name, "wave");
    run(figure::addPoint(subject("red", "arm"), glm::vec2(0.0F), 0.0F, "wave"));
    BOOST_CHECK_EQUAL(figure->setup().attachments.back().name, "wave.001");
    BOOST_CHECK_EQUAL(run(figure::renameRegion(subject("red", "arm", "wave.001"), "fist")), "renamed the region wave.001 to fist");
    BOOST_CHECK_EQUAL(refused(figure::renameRegion(subject("red", "body", "coat"), "hat")), "rename region: the slot body has no region called coat in the skin red");
    BOOST_CHECK_EQUAL(refused(figure::linkMesh(subject("green", "body", "torso"), {}, { .slot = "body" })), "link mesh: there is no skin called green");
}

/**
 * An attachment is put into another skin and taken out of one, but not out of the last, and not
 * beside another of its name.
 **/
BOOST_FIXTURE_TEST_CASE(a_region_is_put_in_a_skin_and_taken_out, Dressed) {
    run(figure::addSkin(subject(""), "red"));
    const std::int64_t torso = figure->setup().attachments[0].id;
    BOOST_CHECK_EQUAL(refused(figure::takeFromSkin(subject("", "body", "torso"))),
        "take from skin: no other skin holds torso of the slot body, so put it in another first, or remove it");
    BOOST_CHECK_EQUAL(run(figure::putInSkin(subject("", "body", "torso"), "red")), "put torso of the slot body in the skin red");
    const figure::Change::Made again = figure::putInSkin(subject("", "body", "torso"), "red");
    BOOST_REQUIRE(again.has_value());
    BOOST_CHECK((*again)->empty());
    BOOST_CHECK_EQUAL(run(figure::takeFromSkin(subject("", "body", "torso"))), "took torso of the slot body from the skin default");
    BOOST_CHECK(skin("red").attachments == std::vector<std::int64_t>{ torso });
    BOOST_CHECK_EQUAL(skin("default").attachments.size(), 2U);
    BOOST_CHECK_EQUAL(figure->setup().slots[1].shows, "torso");

    run(figure::addPoint(subject("", "body"), glm::vec2(0.0F), 0.0F, "torso"));
    BOOST_CHECK_EQUAL(refused(figure::putInSkin(subject("default", "body", "torso"), "red")), "put in skin: the skin red has another torso in the slot body");
    BOOST_CHECK_EQUAL(refused(figure::putInSkin(subject("", "body", "torso"), "green")), "put in skin: " + figure->name() + " has no skin called green");
    BOOST_CHECK_EQUAL(refused(figure::putInSkin(subject("", "body", "torso"), "")), "put in skin: a skin to put it in is given");
}

/**
 * A removed skin takes what only it holds, frees its joints and leaves the figure in the default
 * one. An undo puts all of it back.
 **/
BOOST_FIXTURE_TEST_CASE(a_removed_skin_takes_what_is_its_own, Dressed) {
    run(figure::addSkin(subject(""), "red"));
    run(figure::putInSkin(subject("", "body", "torso"), "red"));
    run(figure::addPoint(subject("red", "arm"), glm::vec2(1.0F), 0.0F, "blade"));
    run(figure::showInSlot(subject("", "arm"), "blade"));
    run(figure::ownJoints(subject("red"), { arm }));
    run(figure::wearSkin(subject("red")));
    // the skin left out is the one the figure shows
    BOOST_CHECK_EQUAL(run(figure::removeSkin(subject(""))), "removed the skin red from " + figure->name() +
        ", with 1 region. Slots that show nothing now: arm. Joints that are there with every skin now: arm");
    BOOST_CHECK((names() == Names{ "default" }));
    BOOST_CHECK_EQUAL(figure->setup().worn, 0);
    BOOST_CHECK_EQUAL(figure->setup().attachments.size(), 3U);
    BOOST_CHECK_EQUAL(refused(figure::removeSkin(subject(""))), "remove skin: default is the default skin, which every figure has");
}

/**
 * A joint only another skin owns is not shown, and neither is what is beneath it. A joint that goes
 * is owned no more.
 **/
BOOST_FIXTURE_TEST_CASE(a_skin_owns_joints, Dressed) {
    const boost::shared_ptr<flat::Joint> hand = joint("hand", arm);
    run(figure::addSkin(subject(""), "red"));
    BOOST_CHECK_EQUAL(run(figure::ownJoints(subject("red"), { arm })), "gave 1 joint to the skin red");
    BOOST_CHECK(!scene->shown(arm->id()).views);
    BOOST_CHECK(!scene->shown(hand->id()).renders);
    BOOST_CHECK(scene->shown(body->id()).views);
    run(figure::wearSkin(subject("red")));
    BOOST_CHECK(scene->shown(hand->id()).views);
    run(figure::wearSkin(subject("")));
    BOOST_CHECK_EQUAL(run(figure::disownJoints(subject("red"), { arm })), "took 1 joint from the skin red");
    BOOST_CHECK(scene->shown(hand->id()).views);

    run(figure::ownJoints(subject("red"), { hand }));
    BOOST_CHECK(!scene->parent(hand->id(), 0));
    BOOST_CHECK(scene->remove(hand->id()));
    BOOST_CHECK(skin("red").joints.empty());
    BOOST_CHECK_EQUAL(refused(figure::ownJoints(subject("red"), {})), "own joints: joints of the figure are given, and there were none");
    const boost::shared_ptr<flat::Joint> other = boost::make_shared<flat::Joint>();
    scene->add(other);
    BOOST_CHECK_EQUAL(refused(figure::ownJoints(subject("red"), { other })), "own joints: " + other->name() + " is not a joint of " + figure->name());
}

/**
 * A copy of a figure has skins of its own, wears the copy of its skin, and its skins own the copies
 * of the joints. The copy of a joint alone is owned in the figure as its original is.
 **/
BOOST_FIXTURE_TEST_CASE(a_copy_keeps_its_skins, Dressed) {
    const boost::shared_ptr<flat::Joint> hand = joint("hand", arm);
    run(figure::addSkin(subject(""), "red"));
    run(figure::ownJoints(subject("red"), { hand }));
    run(figure::wearSkin(subject("red")));
    const boost::shared_ptr<v3d::editor::command::Insert> whole = v3d::editor::command::duplicate(scene, { figure });
    whole->redo();
    const boost::shared_ptr<flat::Figure> copy = v3d::editor::scene::item::as<flat::Figure>(scene->selection().front());
    BOOST_REQUIRE(copy);
    BOOST_REQUIRE_EQUAL(copy->setup().skins.size(), 2U);
    BOOST_CHECK_EQUAL(copy->setup().shown().name, "red");
    BOOST_CHECK(copy->setup().shown().id != skin("red").id);
    BOOST_REQUIRE_EQUAL(copy->setup().shown().joints.size(), 1U);
    BOOST_CHECK(copy->setup().shown().joints.front() != hand->documentId());

    const std::string before = look(*scene);
    const boost::shared_ptr<v3d::editor::command::Insert> one = v3d::editor::command::duplicate(scene, { hand });
    one->redo();
    BOOST_CHECK((skin("red").joints == std::vector<std::int64_t>{ hand->documentId(), scene->selection().front()->documentId() }));
    one->undo();
    BOOST_CHECK_EQUAL(look(*scene), before);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
