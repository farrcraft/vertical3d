/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/Primitives.h>
#include <api/brep/Vertex.h>
#include <api/brep/weight/Edit.h>
#include <api/type/geometry/Plane.h>
#include <vertical3d/src/command/Unique.h>
#include <vertical3d/src/command/weight/Change.h>
#include <vertical3d/src/command/weight/Groups.h>
#include <vertical3d/src/command/weight/Points.h>
#include <vertical3d/src/scene/item/Components.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>

#include <cstdint>
#include <string>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec3.hpp>

namespace {

namespace weight = v3d::editor::command::weight;
using v3d::brep::Index;
using v3d::editor::scene::item::Component;
using v3d::editor::scene::item::Mesh;
using Names = std::vector<std::string>;

/**
 * Two items that share a cube with the groups hip, arm.L and hand. Every point is wholly in hip.
 **/
struct Shared {
    Shared() {
        const boost::shared_ptr<v3d::brep::BRep> cube = v3d::brep::cube();
        first = boost::make_shared<Mesh>(cube);
        second = boost::make_shared<Mesh>(cube);
        first->name("First");
        second->name("Second");
        scene->add(first);
        scene->add(second);
        for (Index point = 0; point < cube->vertexCount(); point++) {
            all.push_back(point);
        }
        for (const char* const name : { "hip", "arm.L", "hand" }) {
            done(weight::addGroup(subject(), name));
        }
        done(weight::set(subject(), { .points = all }, "hip", 1.0F));
    }

    weight::Change::Subject subject() const {
        return { .scene = scene, .mesh = first };
    }

    /** Do a change that was made, and changes something. **/
    static boost::shared_ptr<weight::Change> done(const weight::Change::Made& made) {
        BOOST_REQUIRE_MESSAGE(made.has_value(), (made ? std::string() : made.error().reason));
        BOOST_REQUIRE(!(*made)->empty());
        (*made)->redo();
        return *made;
    }

    static std::string refused(const weight::Change::Made& made) {
        return made ? std::string() : made.error().reason;
    }

    float weighs(Index point, Index group) const {
        return v3d::brep::weight::weightOf(*first->geometry(), point, group);
    }

    void holds(Index point, const std::vector<float>& expected) const {
        BOOST_TEST_CONTEXT("vertex " << point) {
            for (Index group = 0; group < expected.size(); group++) {
                BOOST_CHECK_SMALL(weighs(point, group) - expected[group], 1.0e-5F);
            }
        }
    }

    boost::shared_ptr<v3d::editor::scene::Scene> scene = boost::make_shared<v3d::editor::scene::Scene>();
    boost::shared_ptr<Mesh> first;
    boost::shared_ptr<Mesh> second;
    std::vector<Index> all;
};

BOOST_AUTO_TEST_SUITE(weight_command_test)

/**
 * A change is made on a copy, so the mesh is as it was until redo(). Every item that shows the
 * geometry sees it, its parts stay selected, and undo puts back the groups and the weights.
 **/
BOOST_FIXTURE_TEST_CASE(a_change_is_made_undone_and_made_again, Shared) {
    scene->components().select(second->id(), Component::Vertex, 3, true);
    const weight::Change::Weights before{ .groups = first->geometry()->groups(), .attributes = first->geometry()->attributes() };
    const std::uint64_t changes = first->geometry()->changes();
    const weight::Change::Made made = weight::set(subject(), { .points = { 0, 1 } }, "hand", 0.25F);
    BOOST_REQUIRE(made.has_value());
    BOOST_CHECK_EQUAL(first->geometry()->changes(), changes);
    BOOST_CHECK(first->geometry()->attributes() == before.attributes);

    (*made)->redo();
    BOOST_CHECK_GT(first->geometry()->changes(), changes);
    holds(0, { 0.75F, 0.0F, 0.25F });
    holds(2, { 1.0F, 0.0F, 0.0F });
    BOOST_CHECK(second->geometry() == first->geometry());
    (*made)->undo();
    BOOST_CHECK(first->geometry()->attributes() == before.attributes);

    const boost::shared_ptr<weight::Change> removed = done(weight::removeGroup(subject(), "hip"));
    BOOST_CHECK((first->geometry()->groups() == Names{ "arm.L", "hand" }));
    removed->undo();
    BOOST_CHECK(first->geometry()->groups() == before.groups);
    BOOST_CHECK(first->geometry()->attributes() == before.attributes);
    BOOST_CHECK(scene->components().selected(second->id(), Component::Vertex, 3));
}

/**
 * An item made unique has groups and weights of its own, which start as the ones it shared.
 **/
BOOST_FIXTURE_TEST_CASE(a_unique_item_has_weights_of_its_own, Shared) {
    v3d::editor::command::Unique unique(scene, { second });
    unique.redo();
    BOOST_REQUIRE(second->geometry() != first->geometry());
    BOOST_CHECK(second->geometry()->groups() == first->geometry()->groups());
    done(weight::renameGroup(subject(), { .group = "hip", .name = "root" }));
    done(weight::set(subject(), { .points = { 0 } }, "hand", 1.0F));
    BOOST_CHECK_EQUAL(second->geometry()->groups().front(), "hip");
    BOOST_CHECK_EQUAL(v3d::brep::weight::weightOf(*second->geometry(), 0, 0), 1.0F);
    BOOST_CHECK_EQUAL(weighs(0, 0), 0.0F);
}

/**
 * Names are made unique, a move keeps each point in its groups, and a removal leaves the points of
 * the group whole.
 **/
BOOST_FIXTURE_TEST_CASE(groups_are_named_ordered_and_removed, Shared) {
    done(weight::addGroup(subject(), "hand"));
    done(weight::addGroup(subject(), ""));
    done(weight::renameGroup(subject(), { .group = "arm.L", .name = "hip" }));
    BOOST_CHECK((first->geometry()->groups() == Names{ "hip", "hip.001", "hand", "hand.001", "Group" }));
    done(weight::set(subject(), { .points = { 5 } }, "hand", 0.25F));
    done(weight::reorderGroup(subject(), "hand", 0));
    BOOST_CHECK((first->geometry()->groups() == Names{ "hand", "hip", "hip.001", "hand.001", "Group" }));
    holds(5, { 0.25F, 0.75F });
    done(weight::removeGroup(subject(), "hip"));
    holds(5, { 1.0F, 0.0F });
    holds(0, { 0.0F, 0.0F });

    BOOST_CHECK_EQUAL(refused(weight::renameGroup(subject(), { .group = "hand", .name = "" })), "rename weight group: a name is given");
    BOOST_CHECK_EQUAL(refused(weight::removeGroup(subject(), "tail")), "remove weight group: First has no weight group called tail");
    BOOST_CHECK_EQUAL(refused(weight::reorderGroup(subject(), "hand", 4)), "reorder weight group: First has no place 4, and its last is 3");
    const weight::Change::Made same = weight::renameGroup(subject(), { .group = "hand", .name = "hand" });
    BOOST_REQUIRE(same.has_value());
    BOOST_CHECK((*same)->empty());
}

/**
 * The other groups of a point take the difference a change makes. Where they are locked, or it is
 * in no other, the group that was changed takes it. A change can also leave the sum as it falls.
 **/
BOOST_FIXTURE_TEST_CASE(a_points_weights_stay_whole, Shared) {
    done(weight::set(subject(), { .points = { 0 } }, "arm.L", 0.5F));
    done(weight::set(subject(), { .points = { 0 } }, "hand", 0.5F));
    holds(0, { 0.25F, 0.25F, 0.5F });
    done(weight::add(subject(), { .points = { 0 }, .locked = { "hip" } }, "hand", 0.125F));
    holds(0, { 0.25F, 0.125F, 0.625F });
    // hip and arm.L are locked at 0.375 between them, which is all hand can be left
    done(weight::set(subject(), { .points = { 0 }, .locked = { "hip", "arm.L" }, .whole = false }, "hand", 0.0F));
    done(weight::set(subject(), { .points = { 0 }, .locked = { "hip", "arm.L" } }, "hand", 1.0F));
    holds(0, { 0.25F, 0.125F, 0.625F });
    // a point in one group stays wholly in it
    const weight::Change::Made alone = weight::scale(subject(), { .points = { 1 } }, "hip", 0.5F);
    BOOST_REQUIRE(alone.has_value());
    BOOST_CHECK((*alone)->empty());

    done(weight::scale(subject(), { .points = { 1 }, .whole = false }, "hip", 0.5F));
    holds(1, { 0.5F, 0.0F, 0.0F });
    done(weight::normalize(subject(), { .points = { 1 }, .whole = false }));
    holds(1, { 1.0F, 0.0F, 0.0F });

    BOOST_CHECK_EQUAL(refused(weight::set(subject(), { .points = { 0 }, .locked = { "tail" } }, "hip", 1.0F)),
        "set weights: First has no weight group called tail");
    BOOST_CHECK(!refused(weight::set(subject(), { .points = { 0 }, .locked = { "hip" } }, "hip", 1.0F)).empty());
    BOOST_CHECK(!refused(weight::set(subject(), { .points = { 99 } }, "hip", 1.0F)).empty());
}

/**
 * A limit, a prune and a smooth leave each point's weights whole.
 **/
BOOST_FIXTURE_TEST_CASE(points_are_limited_pruned_and_smoothed, Shared) {
    done(weight::set(subject(), { .points = { 0 } }, "arm.L", 0.5F));
    done(weight::set(subject(), { .points = { 0 } }, "hand", 0.2F));
    holds(0, { 0.4F, 0.4F, 0.2F });
    const boost::shared_ptr<weight::Change> limited = done(weight::limit(subject(), { .points = all }, 2));
    holds(0, { 0.5F, 0.5F, 0.0F });
    limited->undo();
    const boost::shared_ptr<weight::Change> pruned = done(weight::prune(subject(), { .points = all, .locked = { "hand" } }, 0.41F));
    holds(0, { 0.0F, 0.0F, 0.2F });
    pruned->undo();
    BOOST_CHECK_EQUAL(refused(weight::limit(subject(), { .points = all }, 0)), "limit weights: a point keeps at least one influence");

    done(weight::smooth(subject(), { .points = { 0 } }, "", 1.0F));
    holds(0, { 1.0F, 0.0F, 0.0F });
    done(weight::set(subject(), { .points = { 0 } }, "hand", 1.0F));
    // smoothing one group cannot lower the only weight a point has
    const weight::Change::Made alone = weight::smooth(subject(), { .points = { 0 } }, "hand", 0.5F);
    BOOST_REQUIRE(alone.has_value());
    BOOST_CHECK((*alone)->empty());
    done(weight::smooth(subject(), { .points = { 0 } }, "", 0.5F));
    holds(0, { 0.5F, 0.0F, 0.5F });
}

/**
 * A mirror adds the opposite group when the mesh has none, and every point across the plane takes
 * the weight of the one it reflects.
 **/
BOOST_FIXTURE_TEST_CASE(weights_are_mirrored_into_the_opposite_group, Shared) {
    std::vector<Index> left;
    std::vector<Index> right;
    for (const Index point : all) {
        (first->geometry()->vertex(point)->point().x < 0.0F ? left : right).push_back(point);
    }
    BOOST_REQUIRE_EQUAL(left.size(), 4U);
    BOOST_REQUIRE_EQUAL(right.size(), 4U);
    done(weight::set(subject(), { .points = left }, "arm.L", 0.75F));
    v3d::type::geometry::Plane plane;
    plane.set(glm::vec3(1.0F, 0.0F, 0.0F), 0.0F);
    done(weight::mirror(subject(), { .points = all }, { .from = "arm.L", .plane = plane }));
    BOOST_CHECK((first->geometry()->groups() == Names{ "hip", "arm.L", "hand", "arm.R" }));
    for (const Index point : left) {
        holds(point, { 0.25F, 0.75F, 0.0F, 0.0F });
    }
    for (const Index point : right) {
        holds(point, { 0.25F, 0.0F, 0.0F, 0.75F });
    }
    BOOST_CHECK(refused(weight::mirror(subject(), { .points = all }, { .from = "hand", .plane = plane })).starts_with("mirror weights: "));
}

/**
 * A copy finds each point's nearest place with both items where they stand, and matches groups by
 * name.
 **/
BOOST_FIXTURE_TEST_CASE(weights_are_copied_from_where_a_mesh_stands, Shared) {
    const boost::shared_ptr<Mesh> bare = boost::make_shared<Mesh>(v3d::brep::cube());
    bare->name("Bare");
    scene->add(bare);
    const weight::Change::Subject target{ .scene = scene, .mesh = bare };
    done(weight::set(subject(), { .points = { 0 } }, "hand", 1.0F));
    // the two stand at one place, so each point is on its own twin
    first->translation(glm::vec3(5.0F, 1.0F, 0.0F));
    first->scale(glm::vec3(2.0F));
    bare->translation(glm::vec3(5.0F, 1.0F, 0.0F));
    bare->scale(glm::vec3(2.0F));
    const boost::shared_ptr<weight::Change> copied = done(weight::copyFrom(target, { .points = all }, subject()));
    BOOST_CHECK(bare->geometry()->groups() == first->geometry()->groups());
    BOOST_CHECK_CLOSE(v3d::brep::weight::weightOf(*bare->geometry(), 0, 2), 1.0F, 0.01F);
    BOOST_CHECK_CLOSE(v3d::brep::weight::weightOf(*bare->geometry(), 1, 0), 1.0F, 0.01F);
    copied->undo();
    BOOST_CHECK(bare->geometry()->groups().empty());

    // away to one side, every point is nearest to the side of the other that faces it
    bare->translation(first->translation() + 100.0F * (first->geometry()->vertex(0)->point()));
    done(weight::copyFrom(target, { .points = all }, subject()));
    for (const Index point : all) {
        BOOST_CHECK_CLOSE(v3d::brep::weight::weightOf(*bare->geometry(), point, 2), 1.0F, 0.01F);
    }

    BOOST_CHECK(!refused(weight::copyFrom(target, { .points = all }, target)).empty());
    first->scale(glm::vec3(1.0F, 0.0F, 1.0F));
    BOOST_CHECK_EQUAL(refused(weight::copyFrom(target, { .points = all }, subject())), "copy weights: First is scaled to nothing on an axis");
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
