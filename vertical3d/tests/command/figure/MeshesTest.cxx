/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/rig/Part.h>
#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/weight/Edit.h>
#include <api/brep/weight/Influence.h>
#include <api/log/Logger.h>
#include <vertical3d/src/command/Duplicate.h>
#include <vertical3d/src/command/figure/Change.h>
#include <vertical3d/src/command/figure/mesh/Automatic.h>
#include <vertical3d/src/command/figure/Meshes.h>
#include <vertical3d/src/command/figure/Named.h>
#include <vertical3d/src/command/figure/Regions.h>
#include <vertical3d/src/command/figure/Slots.h>
#include <vertical3d/src/command/figure/Tracing.h>
#include <vertical3d/src/command/Parent.h>
#include <vertical3d/src/command/Remove.h>
#include <vertical3d/src/scene/figure/Rigs.h>
#include <vertical3d/src/scene/figure/Translation.h>
#include <vertical3d/src/scene/Figures.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/LinkedMesh.h>
#include <vertical3d/src/scene/item/flat/Mesh.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/flat/Slot.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/store/Project.h>
#include <vertical3d/tests/support/Figures.h>
#include <vertical3d/tests/support/Look.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <numeric>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/geometric.hpp>
#include <glm/mat3x3.hpp>
#include <glm/matrix.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace {

namespace figure = v3d::editor::command::figure;
namespace flat = v3d::editor::scene::item::flat;
namespace rig = v3d::animation::rig;
using v3d::brep::Index;
using v3d::editor::test::look;
using Points = std::vector<glm::vec2>;

/**
 * A puppet whose regions become meshes. Its joints rest away from each other, and turned.
 **/
struct Meshing : v3d::editor::test::Puppet {
    Meshing() {
        body->pose({ .rest = { .translation = glm::vec2(1.0F, 2.0F), .rotation = 15.0F, .scale = glm::vec2(2.0F, 0.5F) } });
        body->length(1.0F);
        arm->pose({ .rest = { .translation = glm::vec2(1.0F, 0.0F), .rotation = -30.0F } });
        arm->length(1.0F);
    }

    figure::Change::Subject subject(const std::string& slot, const std::string& region) const {
        return { .scene = scene, .figure = figure, .slot = slot, .region = region };
    }

    /**
     * Do a change, undo it and do it again, and check that each leaves what it should.
     * @return what the change says
     **/
    std::string run(const figure::Change::Made& made) const {
        BOOST_REQUIRE_MESSAGE(made.has_value(), (made ? std::string() : made.error().reason));
        const std::string before = look(*scene);
        (*made)->redo();
        const std::string after = look(*scene);
        (*made)->undo();
        BOOST_CHECK_EQUAL(look(*scene), before);
        (*made)->redo();
        BOOST_CHECK_EQUAL(look(*scene), after);
        BOOST_CHECK_EQUAL(before == after, (*made)->empty());
        return (*made)->said();
    }

    static std::string refused(const figure::Change::Made& made) {
        return made ? std::string() : made.error().reason;
    }

    const flat::Attachment& attachment(const figure::Named& named) const {
        const auto& [slots, attachments, skins, worn] = figure->setup();
        const auto in = std::ranges::find(slots, named.slot, &flat::Slot::name);
        BOOST_REQUIRE(in != slots.end());
        const auto found = std::ranges::find_if(attachments, [&](const flat::Attachment& each) { return each.slot == in->id && each.name == named.region; });
        BOOST_REQUIRE(found != attachments.end());
        return *found;
    }

    const flat::Mesh& mesh(const std::string& slot, const std::string& name) const {
        return std::get<flat::Mesh>(attachment({ .slot = slot, .region = name }).shape);
    }

    /**
     * What the engine draws for a slot at the current frame.
     **/
    rig::Part part(const std::string& slot) {
        const v3d::editor::scene::figure::Rigs::Made made = rigs.of(*scene, *figure);
        BOOST_REQUIRE_MESSAGE(made.has_value(), (made ? std::string() : made.error().reason));
        std::vector<rig::Part> parts;
        rig::parts((*made)->rig, (*made)->pose(*scene, scene->evaluate()), 0, &parts);
        const auto found = std::ranges::find_if(parts, [&](const rig::Part& each) { return (*made)->rig.slots[each.slot].name == slot; });
        BOOST_REQUIRE(found != parts.end());
        return *found;
    }

    glm::mat3 stands(const boost::shared_ptr<flat::Joint>& joint) const {
        return v3d::editor::scene::standsAt(*scene, joint->documentId());
    }

    /**
     * A strip of four squares along x, from the body's joint to two units from it. Its points go up
     * across it, a column at a time: 0 and 1 at its start, 8 and 9 at its end.
     **/
    static figure::Tracing strip() {
        figure::Tracing tracing;
        for (std::uint32_t column = 0; column < 5; column++) {
            const float x = static_cast<float>(column) * 0.5F;
            tracing.points.insert(tracing.points.end(), { glm::vec2(x, -0.25F), glm::vec2(x, 0.25F) });
            tracing.uvs.insert(tracing.uvs.end(), { glm::vec2(x * 0.5F, 0.0F), glm::vec2(x * 0.5F, 1.0F) });
            if (column > 0) {
                const std::uint32_t at = column * 2;
                tracing.triangles.insert(tracing.triangles.end(), { at - 2, at, at + 1, at - 2, at + 1, at - 1 });
            }
        }
        return tracing;
    }

    /**
     * A joint beneath the body that rests at a place on it, with its bone straight up.
     **/
    boost::shared_ptr<flat::Joint> upright(const std::string& name, const glm::vec2& at, float length) const {
        const boost::shared_ptr<flat::Joint> made = joint(name, body);
        made->pose({ .rest = { .translation = at, .rotation = 90.0F } });
        made->length(length);
        return made;
    }

    /**
     * The weights of each point of the body's mesh.
     **/
    std::vector<v3d::brep::weight::Influences> weights() const {
        const auto* const held = mesh("body", "torso").geometry->attributes().values<v3d::brep::weight::Influences>(v3d::brep::Attributes::WEIGHTS);
        BOOST_REQUIRE(held);
        return *held;
    }

    /**
     * The weight a point of the body's mesh has in a group.
     **/
    float weight(Index point, const std::string& group) const {
        const v3d::brep::BRep& geometry = *mesh("body", "torso").geometry;
        const auto found = std::ranges::find(geometry.groups(), group);
        BOOST_REQUIRE_MESSAGE(found != geometry.groups().end(), group);
        return v3d::brep::weight::weightOf(geometry, point, static_cast<Index>(found - geometry.groups().begin()));
    }

    /**
     * The number of each point of the body's mesh.
     **/
    std::vector<Index> every() const {
        std::vector<Index> points(mesh("body", "torso").geometry->vertexCount());
        std::iota(points.begin(), points.end(), 0U);
        return points;
    }

    v3d::editor::scene::figure::Rigs rigs;
};

glm::vec2 moved(const glm::mat3& by, const glm::vec2& point) {
    return { by * glm::vec3(point, 1.0F) };
}

void close(const Points& left, const Points& right) {
    BOOST_REQUIRE_EQUAL(left.size(), right.size());
    for (std::size_t place = 0; place < left.size(); place++) {
        BOOST_TEST_CONTEXT("point " << place) {
            BOOST_CHECK_SMALL(glm::distance(left[place], right[place]), 1.0e-4F);
        }
    }
}

BOOST_AUTO_TEST_SUITE(figure_meshes_command_test)

/**
 * A mesh made of a region covers what the region did with the same image, colour and name, though
 * the region is turned and flipped, and its joint is posed.
 **/
BOOST_FIXTURE_TEST_CASE(a_region_becomes_a_mesh_of_its_rectangle, Meshing) {
    arm->pose({ .own = { .translation = glm::vec2(0.5F, 0.25F), .rotation = 70.0F }, .rest = arm->pose().rest });
    const rig::Part region = part("arm");
    const std::int64_t id = attachment({ .slot = "arm", .region = "wave" }).id;
    BOOST_CHECK_EQUAL(run(figure::makeMesh(subject("arm", "wave"), {})), "made the region wave a mesh of 4 points");
    const rig::Part made = part("arm");
    BOOST_CHECK(made.kind == rig::Part::Kind::Mesh);
    BOOST_CHECK_EQUAL(made.indices.size(), 6U);
    close(made.positions, region.positions);
    close(made.uvs, region.uvs);
    BOOST_CHECK(made.colour == region.colour && made.dark == region.dark);
    BOOST_CHECK_EQUAL(made.image, region.image);
    BOOST_CHECK_EQUAL(attachment({ .slot = "arm", .region = "wave" }).id, id);
    BOOST_CHECK_EQUAL(refused(figure::makeMesh(subject("arm", "wave"), {})), "make mesh: wave is a mesh already");
}

/**
 * Points given without UVs show what the region shows there, and UVs given without points are where
 * the region shows them. Points without triangles are an outline, which can run either way round.
 **/
BOOST_FIXTURE_TEST_CASE(points_and_uvs_come_from_the_region, Meshing) {
    // the torso is 0.3 by 0.6 about its joint
    run(figure::makeMesh(subject("body", "torso"), { .points = { { -0.15F, 0.3F }, { 0.0F, 0.0F }, { 0.15F, 0.3F }, { 0.0F, -0.3F } } }));
    const v3d::brep::BRep& outline = *mesh("body", "torso").geometry;
    BOOST_CHECK_EQUAL(outline.faceCount(), 1U);
    BOOST_CHECK_EQUAL(outline.vertexCount(), 4U);
    const rig::Part drawn = part("body");
    BOOST_CHECK_EQUAL(drawn.indices.size(), 6U);
    // the part is a quarter of the image wide, an eighth from its left, with v running down
    close(drawn.uvs, { { 0.125F, 0.0F }, { 0.25F, 0.5F }, { 0.375F, 0.0F }, { 0.25F, 1.0F } });

    run(figure::makeMesh(subject("arm", "fist"), { .uvs = { { 0.5F, 0.5F }, { 1.0F, 0.5F }, { 0.5F, 1.0F } }, .triangles = { 0, 2, 1 } }));
    const v3d::brep::BRep& traced = *mesh("arm", "fist").geometry;
    BOOST_CHECK(traced.vertex(0)->point() == glm::vec3(0.0F));
    BOOST_CHECK(traced.vertex(1)->point() == glm::vec3(0.5F, 0.0F, 0.0F));
    BOOST_CHECK(traced.vertex(2)->point() == glm::vec3(0.0F, 0.5F, 0.0F));
}

/**
 * Points that meet stay apart, as the lips of a closed mouth do.
 **/
BOOST_FIXTURE_TEST_CASE(points_that_meet_stay_apart, Meshing) {
    const Points points{ { 0.0F, 0.0F }, { 1.0F, 0.0F }, { 0.5F, 1.0F }, { 0.0F, 0.0F }, { 1.0F, 0.0F }, { 0.5F, -1.0F } };
    run(figure::makeMesh(subject("body", "torso"), { .points = points, .uvs = points, .triangles = { 0, 1, 2, 3, 5, 4 } }));
    BOOST_CHECK_EQUAL(mesh("body", "torso").geometry->vertexCount(), 6U);
    BOOST_CHECK_EQUAL(part("body").positions.size(), 6U);
}

BOOST_FIXTURE_TEST_CASE(a_shape_that_is_not_a_mesh_is_refused, Meshing) {
    const Points points{ { 0.0F, 0.0F }, { 1.0F, 0.0F }, { 0.0F, 1.0F }, { 1.0F, 1.0F } };
    const std::vector<std::pair<std::string, figure::Tracing>> broken{
        { "there are 4 points and 1 UVs", { .points = points, .uvs = { { 0.0F, 0.0F } } } },
        { "points are given with triangles, and there were none", { .triangles = { 0, 1, 2 } } },
        { "a triangle has three points, and 4 numbers do not make whole triangles", { .points = points, .triangles = { 0, 1, 2, 3 } } },
        { "a triangle names point 4, and the last is 3", { .points = points, .triangles = { 0, 1, 4 } } },
        { "each point is in a triangle, and 1 are in none", { .points = points, .triangles = { 0, 1, 2 } } },
        { "a triangle names one point twice", { .points = points, .triangles = { 0, 1, 2, 3, 3, 1 } } },
        { "a mesh has at least three points", { .points = { { 0.0F, 0.0F }, { 1.0F, 0.0F } } } },
    };
    for (const auto& [reason, tracing] : broken) {
        BOOST_CHECK_EQUAL(refused(figure::makeMesh(subject("body", "torso"), tracing)), "make mesh: " + reason);
    }
    run(figure::placeRegion(subject("body", "torso"), { .scale = glm::vec2(0.0F, 1.0F) }));
    BOOST_CHECK_EQUAL(refused(figure::makeMesh(subject("body", "torso"), { .points = points })),
        "make mesh: UVs are given with the points for a region that is scaled to nothing");
    BOOST_CHECK_EQUAL(refused(figure::bindRegion(subject("body", "torso"), {})), "bind region: torso is a region, which has no points to bind");
}

/**
 * Binding a mesh leaves its picture where it is, and has its points go over from one joint to the
 * next along the mesh.
 **/
BOOST_FIXTURE_TEST_CASE(a_bind_weighs_a_mesh_by_its_shape, Meshing) {
    // the arm starts where the body's bone ends, and turns down from it
    run(figure::makeMesh(subject("body", "torso"), strip()));
    arm->pose({ .own = { .rotation = 25.0F }, .rest = arm->pose().rest });
    const Points before = part("body").positions;
    BOOST_CHECK_EQUAL(run(figure::bindRegion(subject("body", "torso"), {})), "bound the mesh torso to 2 joints");
    close(part("body").positions, before);

    const flat::Mesh& bound = mesh("body", "torso");
    BOOST_REQUIRE_EQUAL(bound.binds.size(), 2U);
    BOOST_CHECK(bound.geometry->groups() == (std::vector<std::string>{ "body", "arm" }));
    BOOST_CHECK(bound.binds[0].matrix == glm::mat3(1.0F));
    for (const Index point : every()) {
        BOOST_TEST_CONTEXT("point " << point) {
            BOOST_CHECK_CLOSE(weight(point, "body") + weight(point, "arm"), 1.0F, 1.0e-3F);
            BOOST_CHECK_GE(weight(point, "arm"), point < 2 ? 0.0F : weight(point - 2, "arm"));
        }
    }
    for (const Index side : { 0U, 1U }) {
        BOOST_CHECK_EQUAL(weight(side, "arm"), 0.0F);
        BOOST_CHECK_CLOSE(weight(4 + side, "arm"), 0.5F, 20.0F);
        BOOST_CHECK_GT(weight(8 + side, "arm"), 0.95F);
    }
    // bound again at the same pose, nothing changes
    const figure::Change::Made again = figure::bindRegion(subject("body", "torso"), {});
    BOOST_REQUIRE(again.has_value());
    BOOST_CHECK((*again)->empty());

    const figure::Change::Made none = figure::bindRegion(subject("body", "torso"), { nullptr });
    BOOST_CHECK_EQUAL(refused(none), "bind region: what was given is not a joint of " + figure->name());
    arm->pose({ .own = { .scale = glm::vec2(0.0F, 1.0F) }, .rest = arm->pose().rest });
    BOOST_CHECK_EQUAL(refused(figure::bindRegion(subject("body", "torso"), {})),
        "bind region: nothing can be bound where arm or the joint of its slot is scaled to nothing");
}

/**
 * A joint is as far from a point as the way to it through the mesh. One arm of a U therefore does
 * not follow the joint in the other, though that is nearer in a straight line.
 **/
BOOST_FIXTURE_TEST_CASE(a_joint_does_not_reach_across_a_gap, Meshing) {
    const boost::shared_ptr<flat::Joint> left = upright("left", { 0.2F, 0.2F }, 2.0F);
    const boost::shared_ptr<flat::Joint> right = upright("right", { 0.8F, 2.6F }, 0.3F);
    // the left arm, the bottom and the right arm, whose tops are points 3, 4, 9 and 8
    run(figure::makeMesh(subject("body", "torso"), {
        .points = { { 0.0F, -0.4F }, { 0.0F, 0.0F }, { 0.4F, 0.0F }, { 0.0F, 3.0F }, { 0.4F, 3.0F },
            { 1.0F, -0.4F }, { 1.0F, 0.0F }, { 0.6F, 0.0F }, { 1.0F, 3.0F }, { 0.6F, 3.0F } },
        .triangles = { 1, 2, 4, 1, 4, 3, 0, 5, 2, 0, 2, 1, 5, 7, 2, 5, 6, 7, 7, 6, 8, 7, 8, 9 } }));
    BOOST_CHECK_EQUAL(run(figure::bindRegion(subject("body", "torso"), { left, right })), "bound the mesh torso to 2 joints");
    // point 4 is 0.4 from the right joint's bone and 0.82 from the left one's
    for (const Index point : { 3U, 4U }) {
        BOOST_CHECK_EQUAL(weight(point, "left"), 1.0F);
        BOOST_CHECK_EQUAL(weight(point, "right"), 0.0F);
    }
    BOOST_CHECK_GT(weight(9, "right"), 0.99F);
}

/**
 * A mesh that no bone enters is given to the joints in a straight line, and the message counts its
 * points. A locked group keeps its share of one.
 **/
BOOST_FIXTURE_TEST_CASE(a_mesh_no_bone_enters_goes_to_the_nearest_joint, Meshing) {
    figure::Tracing hat = strip();
    for (glm::vec2& point : hat.points) {
        point.y += 5.0F;
    }
    run(figure::makeMesh(subject("body", "torso"), hat));
    // the arm goes on from the body's bone in one line
    arm->pose({ .own = { .rotation = 30.0F }, .rest = arm->pose().rest });
    const std::string strays = ". No joint reaches 10 points through the mesh, so each follows the nearest";
    BOOST_CHECK_EQUAL(run(figure::bindRegion(subject("body", "torso"), {})), "bound the mesh torso to 2 joints" + strays);
    const auto check = [this](Index first) {
        for (Index point = first; point < 10; point++) {
            BOOST_TEST_CONTEXT("point " << point) {
                // the column between them is as near to one as to the other
                if (point != 4 && point != 5) {
                    BOOST_CHECK_EQUAL(weight(point, "body"), point < 4 ? 1.0F : 0.0F);
                    BOOST_CHECK_EQUAL(weight(point, "arm"), point < 4 ? 0.0F : 1.0F);
                }
            }
        }
    };
    check(0);

    // the joints are where they stood at the bind, whatever pose is shown
    run(figure::weighRegion(subject("body", "torso"), { .points = every(), .joint = arm, .weight = 0.25F }));
    arm->pose({ .own = { .translation = glm::vec2(-3.0F, 4.0F) }, .rest = arm->pose().rest });
    BOOST_CHECK_EQUAL(run(figure::mesh::automatic(subject("body", "torso"), { .points = every() })),
        "weighed 10 points of the mesh torso by joints. Joints outside the mesh: body, arm" + strays);
    check(0);

    run(figure::weighRegion(subject("body", "torso"), { .points = { 0 }, .joint = arm, .weight = 0.25F, .whole = false }));
    run(figure::mesh::automatic(subject("body", "torso"), { .points = { 0 }, .locked = { "arm" } }));
    BOOST_CHECK_EQUAL(weight(0, "arm"), 0.25F);
    BOOST_CHECK_EQUAL(weight(0, "body"), 0.75F);
    check(1);
}

/**
 * A bind keeps the weights a point has, and weighing by joints makes them again. A locked group
 * keeps its own, and the joints share what it leaves.
 **/
BOOST_FIXTURE_TEST_CASE(weights_are_kept_by_a_bind_and_made_again_on_command, Meshing) {
    run(figure::makeMesh(subject("body", "torso"), strip()));
    run(figure::bindRegion(subject("body", "torso"), {}));
    const auto made = weights();
    run(figure::weighRegion(subject("body", "torso"), { .points = { 0, 1, 8 }, .joint = arm, .weight = 0.5F }));
    run(figure::weighRegion(subject("body", "torso"), { .points = { 9 }, .joint = body, .weight = 0.5F }));
    const auto painted = weights();
    BOOST_CHECK(painted != made);
    arm->pose({ .own = { .rotation = 40.0F }, .rest = arm->pose().rest });
    run(figure::bindRegion(subject("body", "torso"), {}));
    BOOST_CHECK(weights() == painted);
    arm->pose({ .rest = arm->pose().rest });
    run(figure::bindRegion(subject("body", "torso"), {}));

    run(figure::mesh::automatic(subject("body", "torso"), { .points = { 0, 9 }, .locked = { "arm" } }));
    BOOST_CHECK(weights() == painted);
    BOOST_CHECK_EQUAL(run(figure::mesh::automatic(subject("body", "torso"), { .points = { 0 } })), "weighed 1 point of the mesh torso by joints");
    BOOST_CHECK(weights()[0] == made[0]);
    BOOST_CHECK(weights()[1] == painted[1]);
    run(figure::mesh::automatic(subject("body", "torso"), { .points = every() }));
    BOOST_CHECK(weights() == made);
    // a slower falloff gives the far joint more
    run(figure::mesh::automatic(subject("body", "torso"), { .points = every(), .spread = { .resolution = 64, .falloff = 1.0F } }));
    BOOST_CHECK_GT(weight(0, "arm"), 0.1F);
}

/**
 * A mesh weighed again gets the weights it had, wherever its joints and its figure now stand. One
 * joint has another beneath it that the mesh is not bound to.
 **/
BOOST_FIXTURE_TEST_CASE(a_mesh_is_weighed_as_it_was_bound_in_any_pose, Meshing) {
    const boost::shared_ptr<flat::Joint> hand = joint("hand", arm);
    hand->pose({ .rest = { .translation = glm::vec2(0.5F, 0.1F) } });
    run(figure::makeMesh(subject("body", "torso"), strip()));
    figure->scale(glm::vec3(0.0F));
    run(figure::bindRegion(subject("body", "torso"), { body, arm }));
    const auto made = weights();
    // the arm's bone ends at the hand, which is short of its own length
    figure->scale(glm::vec3(2.0F, 3.0F, 1.0F));
    figure->translation(glm::vec3(100.0F, -40.0F, 7.0F));
    body->pose({ .own = { .translation = glm::vec2(3.0F, 1.0F), .rotation = 130.0F }, .rest = body->pose().rest });
    arm->pose({ .own = { .translation = glm::vec2(-2.0F, 5.0F), .rotation = 80.0F }, .rest = arm->pose().rest });
    hand->pose({ .own = { .rotation = 50.0F }, .rest = hand->pose().rest });
    // where the hand is from the arm is rounded, so a weight can differ in its last digits
    const figure::Change::Made weighed = figure::mesh::automatic(subject("body", "torso"), { .points = every() });
    BOOST_REQUIRE_MESSAGE(weighed.has_value(), (weighed ? std::string() : weighed.error().reason));
    (*weighed)->redo();
    const auto again = weights();
    BOOST_REQUIRE_EQUAL(again.size(), made.size());
    for (const Index point : every()) {
        BOOST_TEST_CONTEXT("point " << point) {
            BOOST_REQUIRE_EQUAL(again[point].size(), made[point].size());
            for (std::size_t each = 0; each < made[point].size(); each++) {
                BOOST_CHECK_EQUAL(again[point][each].group, made[point][each].group);
                BOOST_CHECK_SMALL(again[point][each].weight - made[point][each].weight, 1.0e-4F);
            }
        }
    }
}

BOOST_FIXTURE_TEST_CASE(what_cannot_be_weighed_by_its_shape_is_refused, Meshing) {
    const auto weigh = [this](const std::string& region, const std::vector<Index>& points) {
        return refused(figure::mesh::automatic(subject("body", region), { .points = points }));
    };
    BOOST_CHECK_EQUAL(weigh("torso", { 0 }), "weigh by joints: torso is a region, and only a mesh is weighed by its shape");
    run(figure::makeMesh(subject("body", "torso"), {}));
    BOOST_CHECK_EQUAL(weigh("torso", { 0 }), "weigh by joints: torso is bound to no joint");
    run(figure::bindRegion(subject("body", "torso"), {}));
    BOOST_CHECK_EQUAL(weigh("torso", {}), "weigh by joints: there are no points to weigh");
    run(figure::linkMesh(subject("body", "torso"), {}, { .slot = "body", .name = "coat" }));
    BOOST_CHECK_EQUAL(weigh("coat", { 0 }), "weigh by joints: coat is linked to torso of the slot body, which is weighed instead");
}

/**
 * A mesh is bound wherever its joints stand, though undoing the place of one is not exact.
 **/
BOOST_FIXTURE_TEST_CASE(a_mesh_is_bound_at_any_turn_of_a_joint, Meshing) {
    run(figure::makeMesh(subject("body", "torso"), strip()));
    for (int turn = 0; turn < 72; turn++) {
        const float share = static_cast<float>(turn);
        arm->pose({ .own = { .rotation = share * 5.0F, .scale = glm::vec2(0.7F + (share * 0.01F), 1.3F) }, .rest = arm->pose().rest });
        const figure::Change::Made made = figure::bindRegion(subject("body", "torso"), {});
        BOOST_CHECK_MESSAGE(made.has_value(), "at " << turn * 5 << " degrees");
    }
}

/**
 * A strip bound away from its setup pose bends as the weighted sum of what each joint has moved it
 * since, at any pose. The engine's own parts are held to the sum worked out here.
 **/
BOOST_FIXTURE_TEST_CASE(a_weighted_strip_bends_with_its_joints, Meshing) {
    const figure::Tracing traced = strip();
    run(figure::makeMesh(subject("body", "torso"), traced));
    body->pose({ .own = { .translation = glm::vec2(-0.5F, 0.0F), .rotation = 10.0F }, .rest = body->pose().rest });
    arm->pose({ .own = { .rotation = 35.0F }, .rest = arm->pose().rest });
    run(figure::bindRegion(subject("body", "torso"), { body, arm }));
    // the arm takes more of each column than of the one before
    for (Index column = 0; column < 5; column++) {
        const std::vector<Index> points{ column * 2, (column * 2) + 1 };
        const float share = static_cast<float>(column) * 0.25F;
        run(figure::weighRegion(subject("body", "torso"), { .points = points, .joint = arm, .weight = share, .whole = false }));
        run(figure::weighRegion(subject("body", "torso"), { .points = points, .joint = body, .weight = 1.0F - share, .whole = false }));
    }
    // a point whose one joint is weighed less stays wholly its own when the weights are made whole
    const figure::Change::Made less = figure::weighRegion(subject("body", "torso"), { .points = { 8 }, .joint = arm, .weight = 0.5F });
    BOOST_REQUIRE(less.has_value());
    BOOST_CHECK((*less)->empty());
    const glm::mat3 slot = stands(body);
    const glm::mat3 bodyBind = glm::inverse(stands(body)) * slot;
    const glm::mat3 armBind = glm::inverse(stands(arm)) * slot;

    const auto check = [&]() {
        Points wanted;
        for (std::size_t point = 0; point < traced.points.size(); point++) {
            const std::size_t column = point / 2;
            const float share = static_cast<float>(column) * 0.25F;
            wanted.push_back((moved(stands(body) * bodyBind, traced.points[point]) * (1.0F - share)) + (moved(stands(arm) * armBind, traced.points[point]) * share));
        }
        close(part("body").positions, wanted);
    };
    check();
    arm->pose({ .own = { .translation = glm::vec2(0.25F, 0.0F), .rotation = -80.0F }, .rest = arm->pose().rest });
    check();
    body->pose({ .own = { .rotation = 120.0F, .scale = glm::vec2(0.5F, 1.5F) }, .rest = body->pose().rest });
    check();
    // the setup pose is not the pose it is bound at, and changes nothing either
    arm->pose({ .own = arm->pose().own, .rest = { .translation = glm::vec2(3.0F, 1.0F) } });
    check();

    // bound where it now is, it is the strip again
    run(figure::bindRegion(subject("body", "torso"), {}));
    Points straight;
    for (const glm::vec2& point : traced.points) {
        straight.push_back(moved(stands(body), point));
    }
    close(part("body").positions, straight);
    arm->pose({ .own = { .rotation = 200.0F }, .rest = arm->pose().rest });
    run(figure::unbindRegion(subject("body", "torso")));
    close(part("body").positions, straight);
    BOOST_CHECK_EQUAL(refused(figure::weighRegion(subject("body", "torso"), { .points = { 0 }, .joint = arm })), "region weights: torso is not bound to arm");
}

/**
 * A mesh bound to a joint that is not its slot's leaves the points the joint does not weigh on the
 * slot's own.
 **/
BOOST_FIXTURE_TEST_CASE(a_point_in_no_group_follows_the_slot, Meshing) {
    const figure::Tracing traced = strip();
    run(figure::makeMesh(subject("body", "torso"), traced));
    run(figure::bindRegion(subject("body", "torso"), { arm }));
    BOOST_REQUIRE_EQUAL(mesh("body", "torso").binds.size(), 1U);
    const glm::mat3 armBind = glm::inverse(stands(arm)) * stands(body);
    run(figure::weighRegion(subject("body", "torso"), { .points = { 0, 1, 2, 3 }, .joint = arm, .weight = 0.0F }));
    arm->pose({ .own = { .rotation = 90.0F }, .rest = arm->pose().rest });
    body->pose({ .own = { .translation = glm::vec2(0.0F, 1.0F) }, .rest = body->pose().rest });
    Points wanted;
    for (std::size_t point = 0; point < traced.points.size(); point++) {
        wanted.push_back(moved(point < 4 ? stands(body) : stands(arm) * armBind, traced.points[point]));
    }
    close(part("body").positions, wanted);
}

/**
 * A linked mesh shows its own image on its source's shape, follows each change of it, and can be
 * given another source.
 **/
BOOST_FIXTURE_TEST_CASE(a_linked_mesh_follows_its_source, Meshing) {
    run(figure::makeMesh(subject("body", "torso"), strip()));
    BOOST_CHECK_EQUAL(run(figure::linkMesh(subject("body", "torso"), {}, { .slot = "body", .name = "coat" })), "linked the mesh coat of the slot body to torso");
    run(figure::showInSlot(subject("body", ""), "coat"));
    run(figure::colourRegion(subject("body", "coat"), glm::vec4(0.5F)));
    BOOST_CHECK(mesh("body", "torso").colour == glm::vec4(1.0F));
    BOOST_CHECK(part("body").colour == glm::vec4(0.5F));

    run(figure::bindRegion(subject("body", "torso"), {}));
    run(figure::weighRegion(subject("body", "torso"), { .points = { 6, 7 }, .joint = arm, .weight = 0.5F }));
    arm->pose({ .own = { .rotation = 60.0F }, .rest = arm->pose().rest });
    const Points bent = part("body").positions;
    run(figure::showInSlot(subject("body", ""), "torso"));
    close(part("body").positions, bent);
    BOOST_CHECK_EQUAL(refused(figure::bindRegion(subject("body", "coat"), {})), "bind region: coat is linked to torso of the slot body, which is bound instead");

    // one linked to a linked mesh has the same source
    run(figure::linkMesh(subject("body", "coat"), {}, { .slot = "arm" }));
    BOOST_CHECK_EQUAL(std::get<flat::LinkedMesh>(attachment({ .slot = "arm", .region = "torso" }).shape).source, attachment({ .slot = "body", .region = "torso" }).id);

    run(figure::makeMesh(subject("arm", "fist"), {}));
    BOOST_CHECK_EQUAL(run(figure::changeSource(subject("body", "coat"), { .slot = "arm", .region = "fist" })), "linked the mesh coat to fist of the slot arm");
    run(figure::showInSlot(subject("body", ""), "coat"));
    BOOST_CHECK_EQUAL(part("body").positions.size(), 4U);
    BOOST_CHECK_EQUAL(refused(figure::changeSource(subject("body", "coat"), { .slot = "arm", .region = "wave" })), "mesh source: wave is not a mesh");
    BOOST_CHECK_EQUAL(refused(figure::changeSource(subject("body", "coat"), { .slot = "leg", .region = "wave" })),
        "mesh source: there is no slot called leg with a region called wave");
    BOOST_CHECK_EQUAL(refused(figure::changeSource(subject("body", "torso"), { .slot = "arm", .region = "fist" })), "mesh source: torso is not a linked mesh");
}

/**
 * A linked mesh that is not bound starts where its source rests, and moves with its own slot.
 **/
BOOST_FIXTURE_TEST_CASE(a_linked_mesh_moves_with_its_own_slot, Meshing) {
    run(figure::makeMesh(subject("body", "torso"), {}));
    run(figure::linkMesh(subject("body", "torso"), {}, { .slot = "arm", .name = "patch" }));
    run(figure::showInSlot(subject("arm", ""), "patch"));
    const glm::mat3 rest = stands(arm);
    const Points before = part("body").positions;
    close(part("arm").positions, before);
    arm->pose({ .own = { .rotation = 45.0F }, .rest = arm->pose().rest });
    Points wanted;
    for (const glm::vec2& point : before) {
        wanted.push_back(moved(stands(arm) * glm::inverse(rest), point));
    }
    close(part("arm").positions, wanted);
    close(part("body").positions, before);

    // neither can move to another joint and stay where it is
    const std::string reason = "move slot: its parts cannot stay where they are, since the mesh patch is linked to one of another slot and is not bound";
    BOOST_CHECK_EQUAL(refused(figure::moveSlot(subject("arm", ""), body, true)), reason);
    BOOST_CHECK_EQUAL(refused(figure::moveSlot(subject("body", ""), arm, true)), reason);
    run(figure::moveSlot(subject("arm", ""), body, false));
}

/**
 * A new linked mesh can show pictures of its own.
 **/
BOOST_FIXTURE_TEST_CASE(a_linked_mesh_shows_other_pictures, Meshing) {
    const boost::filesystem::path directory = boost::filesystem::temp_directory_path() / "v3d_linked_mesh";
    const auto project = boost::make_shared<const v3d::editor::store::Project>(boost::make_shared<v3d::log::Logger>(), directory);
    run(figure::makeMesh(subject("body", "torso"), {}));
    run(figure::linkMesh(subject("body", "torso"), project,
        { .slot = "body", .pictures = { { .file = directory / "assets/coat.png", .size = glm::uvec2(8U, 8U) } } }));
    const flat::Attachment& linked = attachment({ .slot = "body", .region = "torso.001" });
    BOOST_REQUIRE_EQUAL(linked.images().size(), 1U);
    BOOST_CHECK_EQUAL(scene->imageOf(linked.images().front())->path, "assets/coat.png");
    BOOST_CHECK_EQUAL(refused(figure::showImages(subject("body", "torso"), project, { .resize = true })),
        "region images: torso is a mesh, and only a region has a place and a size of its own");
    BOOST_CHECK_EQUAL(refused(figure::placeRegion(subject("body", "torso.001"), { .rotation = 5.0F })),
        "place region: torso.001 is a linked mesh, and only a region has a place and a size of its own");
}

/**
 * A mesh that goes takes the meshes linked to it, and the message names them. A slot that showed
 * one then shows nothing.
 **/
BOOST_FIXTURE_TEST_CASE(a_source_goes_with_its_links, Meshing) {
    run(figure::makeMesh(subject("body", "torso"), {}));
    run(figure::linkMesh(subject("body", "torso"), {}, { .slot = "arm", .name = "patch" }));
    run(figure::showInSlot(subject("arm", ""), "patch"));
    const figure::Change::Made region = figure::removeRegion(subject("body", "torso"));
    const figure::Change::Made slot = figure::removeSlot(subject("body", ""));
    BOOST_CHECK_EQUAL(run(region), "removed the region torso from the slot body. Meshes linked to what was removed went with it: patch of the slot arm");
    BOOST_CHECK_EQUAL(figure->setup().attachments.size(), 2U);
    BOOST_CHECK(figure->setup().slots.front().shows.empty());
    (*region)->undo();
    BOOST_CHECK_EQUAL(run(slot), "removed the slot body from " + figure->name() + ". Meshes linked to what was removed went with it: patch of the slot arm");
    (*slot)->undo();
    // a linked mesh goes alone
    BOOST_CHECK_EQUAL(run(figure::removeRegion(subject("arm", "patch"))), "removed the region patch from the slot arm");
    BOOST_CHECK(std::holds_alternative<flat::Mesh>(attachment({ .slot = "body", .region = "torso" }).shape));
}

/**
 * A mesh loses its bind to a joint that goes, and stays bound to the others. Its points in that
 * group then follow the slot's joint.
 **/
BOOST_FIXTURE_TEST_CASE(a_joint_that_goes_is_bound_to_nothing, Meshing) {
    run(figure::makeMesh(subject("body", "torso"), strip()));
    run(figure::bindRegion(subject("body", "torso"), {}));
    const std::string before = look(*scene);
    v3d::editor::command::Remove remove(scene, { arm });
    remove.redo();
    BOOST_CHECK_EQUAL(remove.lost(), ". No longer bound to a joint that was removed: torso of the slot body");
    BOOST_REQUIRE_EQUAL(mesh("body", "torso").binds.size(), 1U);
    BOOST_CHECK_EQUAL(mesh("body", "torso").binds.front().joint, body->documentId());
    Points straight;
    for (const glm::vec2& point : strip().points) {
        straight.push_back(moved(stands(body), point));
    }
    close(part("body").positions, straight);
    remove.undo();
    BOOST_CHECK_EQUAL(look(*scene), before);
}

/**
 * A mesh keeps its place when its slot goes to another joint, a shear included, and goes on bending
 * with the joints it is bound to.
 **/
BOOST_FIXTURE_TEST_CASE(a_mesh_stays_in_place_on_another_joint, Meshing) {
    body->pose({ .own = { .shear = glm::vec2(20.0F, 0.0F) }, .rest = body->pose().rest });
    run(figure::makeMesh(subject("body", "torso"), strip()));
    const Points before = part("body").positions;
    BOOST_CHECK_EQUAL(run(figure::moveSlot(subject("body", ""), arm, true)), "put the slot body on arm, keeping its parts in place");
    close(part("body").positions, before);
    run(figure::moveSlot(subject("body", ""), body, true));

    run(figure::bindRegion(subject("body", "torso"), {}));
    const auto bent = [this]() {
        arm->pose({ .own = { .rotation = 75.0F }, .rest = arm->pose().rest });
        const Points found = part("body").positions;
        arm->pose({ .rest = arm->pose().rest });
        return found;
    };
    const Points wanted = bent();
    run(figure::moveSlot(subject("body", ""), arm, true));
    close(part("body").positions, before);
    close(bent(), wanted);
}

/**
 * A copy of a slot has geometry of its own, and is bound to the joints its original is. A copy of a
 * joint takes the binds to it along, and a copy of a figure is bound within itself.
 **/
BOOST_FIXTURE_TEST_CASE(a_copy_has_a_mesh_of_its_own, Meshing) {
    run(figure::makeMesh(subject("arm", "wave"), strip()));
    run(figure::bindRegion(subject("arm", "wave"), {}));
    run(figure::linkMesh(subject("arm", "wave"), {}, { .slot = "arm", .name = "glove" }));
    run(figure::duplicateSlot(subject("arm", ""), "copy"));
    BOOST_CHECK(mesh("copy", "wave").geometry != mesh("arm", "wave").geometry);
    BOOST_CHECK(mesh("copy", "wave").binds == mesh("arm", "wave").binds);
    BOOST_CHECK_EQUAL(std::get<flat::LinkedMesh>(attachment({ .slot = "copy", .region = "glove" }).shape).source, attachment({ .slot = "copy", .region = "wave" }).id);
    run(figure::removeSlot(subject("copy", "")));

    v3d::editor::command::duplicate(scene, { arm })->redo();
    const flat::Mesh& beside = mesh("arm.001", "wave");
    const boost::shared_ptr<v3d::editor::scene::item::Item> second = scene->named("arm.001");
    BOOST_REQUIRE(second);
    BOOST_REQUIRE_EQUAL(beside.binds.size(), 2U);
    BOOST_CHECK_EQUAL(beside.binds[0].joint, body->documentId());
    BOOST_CHECK_EQUAL(beside.binds[1].joint, second->documentId());
    // the copy stands where the arm does, and bends as it does
    close(part("arm.001").positions, part("arm").positions);

    v3d::editor::command::duplicate(scene, { figure })->redo();
    const boost::shared_ptr<flat::Figure> other = v3d::editor::scene::item::as<flat::Figure>(scene->selection().front());
    BOOST_REQUIRE(other && other != figure);
    for (const flat::Attachment& each : other->setup().attachments) {
        if (const auto* const copied = std::get_if<flat::Mesh>(&each.shape)) {
            for (const flat::Mesh::Bind& bind : copied->binds) {
                BOOST_CHECK(std::ranges::find(mesh("arm", "wave").binds, bind.joint, &flat::Mesh::Bind::joint) == mesh("arm", "wave").binds.end());
            }
        }
    }
    BOOST_CHECK(rigs.of(*scene, *other).has_value());
}

/**
 * A joint does not go to another figure when a mesh would then be bound to joints of two, or be
 * linked to one of another. It does not leave its figure for none while a mesh is bound to it.
 **/
BOOST_FIXTURE_TEST_CASE(a_joint_a_mesh_is_bound_to_stays, Meshing) {
    const v3d::editor::test::Puppet other(scene);
    const auto refusal = [this](const boost::shared_ptr<v3d::editor::scene::item::Item>& parent) {
        const std::string before = look(*scene);
        v3d::editor::command::Parent move(scene, { .item = arm, .parent = parent });
        move.redo();
        BOOST_CHECK(move.empty());
        BOOST_CHECK_EQUAL(look(*scene), before);
        return move.refused();
    };
    run(figure::makeMesh(subject("body", "torso"), {}));
    run(figure::bindRegion(subject("body", "torso"), {}));
    BOOST_CHECK_EQUAL(refusal(other.body), "the mesh torso of the slot body is bound to joints that would be in two figures");
    run(figure::removeSlot(subject("arm", "")));
    BOOST_CHECK((v3d::editor::scene::cutOff(*scene, arm, nullptr).slots == std::vector<std::string>{ "body" }));
    BOOST_CHECK(!scene->parent(arm->id(), 0));
    BOOST_CHECK_EQUAL(refusal(nullptr), "");

    run(figure::unbindRegion(subject("body", "torso")));
    run(figure::addSlot(subject("", ""), arm, "sleeve"));
    run(figure::linkMesh(subject("body", "torso"), {}, { .slot = "sleeve", .name = "patch" }));
    BOOST_CHECK_EQUAL(refusal(other.body), "the linked mesh patch of the slot sleeve is linked to one that would be in another figure");

    // bound to itself alone, the mesh goes with its slot
    run(figure::removeSlot(subject("sleeve", "")));
    run(figure::moveSlot(subject("body", ""), arm, true));
    run(figure::bindRegion(subject("body", "torso"), { arm }));
    v3d::editor::command::Parent move(scene, { .item = arm, .parent = other.body });
    BOOST_CHECK(!move.empty());
    move.redo();
    BOOST_CHECK_EQUAL(figure->setup().attachments.size(), 0U);
    BOOST_CHECK_EQUAL(other.figure->setup().attachments.size(), 4U);
}

/**
 * A change made to a mesh's geometry in place moves the figure's revision and the mesh's, and makes
 * its rig again. The revisions do not go down when the mesh takes other geometry.
 **/
BOOST_FIXTURE_TEST_CASE(a_change_of_geometry_is_seen, Meshing) {
    run(figure::makeMesh(subject("body", "torso"), {}));
    const std::int64_t id = attachment({ .slot = "body", .region = "torso" }).id;
    const std::int64_t other = attachment({ .slot = "arm", .region = "wave" }).id;
    const std::uint64_t whole = figure->revision();
    const std::uint64_t own = figure->revisionOf(id);
    const std::uint64_t others = figure->revisionOf(other);
    const Points before = part("body").positions;
    v3d::brep::BRep& geometry = *mesh("body", "torso").geometry;
    for (int count = 0; count < 100; count++) {
        geometry.vertex(0)->point(glm::vec3(-3.0F, static_cast<float>(-count), 0.0F));
        geometry.touch();
    }
    BOOST_CHECK_GT(figure->revision(), whole);
    BOOST_CHECK_GT(figure->revisionOf(id), own);
    BOOST_CHECK_EQUAL(figure->revisionOf(other), others);
    BOOST_CHECK(part("body").positions[0] != before[0]);
    const std::uint64_t changed = figure->revision();
    const std::uint64_t moved = figure->revisionOf(id);
    flat::Setup setup = figure->setup();
    std::get<flat::Mesh>(setup.attachments[0].shape).geometry = boost::make_shared<v3d::brep::BRep>(geometry);
    BOOST_REQUIRE(scene->setup(figure->id(), setup).has_value());
    BOOST_CHECK_GT(figure->revision(), changed);
    BOOST_CHECK_GT(figure->revisionOf(id), moved);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
