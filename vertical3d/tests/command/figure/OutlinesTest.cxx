/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/weight/Influence.h>
#include <api/curve/Bezier.h>
#include <api/curve/BezierPoint.h>
#include <vertical3d/src/command/figure/Change.h>
#include <vertical3d/src/command/figure/Meshes.h>
#include <vertical3d/src/command/figure/Outlines.h>
#include <vertical3d/src/command/figure/Regions.h>
#include <vertical3d/src/command/figure/Slots.h>
#include <vertical3d/src/command/Remove.h>
#include <vertical3d/src/scene/figure/Rigs.h>
#include <vertical3d/src/scene/figure/Translation.h>
#include <vertical3d/src/scene/Figures.h>
#include <vertical3d/src/scene/item/Components.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/outline/Clipping.h>
#include <vertical3d/src/scene/item/flat/outline/Parts.h>
#include <vertical3d/src/scene/item/flat/outline/Path.h>
#include <vertical3d/src/scene/item/flat/outline/Point.h>
#include <vertical3d/src/scene/item/flat/outline/Spot.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/flat/Slot.h>
#include <vertical3d/src/view/figure/Traced.h>
#include <vertical3d/tests/support/Figures.h>
#include <vertical3d/tests/support/Look.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>
#include <variant>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/geometric.hpp>
#include <glm/mat3x3.hpp>
#include <glm/matrix.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace {

namespace figure = v3d::editor::command::figure;
namespace flat = v3d::editor::scene::item::flat;
using v3d::editor::test::look;
using v3d::editor::view::figure::Traced;
using Points = std::vector<glm::vec2>;

/**
 * A puppet with a third slot on the body, behind the others, that shows nothing yet. Its joints
 * rest away from each other, and turned.
 **/
struct Guided : v3d::editor::test::Puppet {
    Guided() {
        body->pose({ .rest = { .translation = glm::vec2(1.0F, 2.0F), .rotation = 15.0F, .scale = glm::vec2(2.0F, 0.5F) } });
        arm->pose({ .rest = { .translation = glm::vec2(1.0F, 0.0F), .rotation = -30.0F } });
        flat::Setup setup = figure->setup();
        const std::int64_t id = scene->nextDocumentId();
        scene->nextDocumentId(id + 1);
        setup.slots.insert(setup.slots.begin(), { .id = id, .name = "guide", .joint = body->documentId() });
        BOOST_REQUIRE(scene->setup(figure->id(), setup).has_value());
    }

    figure::Change::Subject subject(const std::string& region = {}, const std::string& slot = "guide") const {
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

    const flat::Attachment& last() const {
        return figure->setup().attachments.back();
    }

    glm::mat3 stands(const boost::shared_ptr<flat::Joint>& joint) const {
        return v3d::editor::scene::standsAt(*scene, joint->documentId());
    }

    /**
     * Where what the guide shows stands in the figure's plane.
     **/
    Points drawn() {
        const v3d::editor::scene::figure::Rigs::Made made = rigs.of(*scene, *figure);
        BOOST_REQUIRE_MESSAGE(made.has_value(), (made ? std::string() : made.error().reason));
        const std::vector<Traced> traced = v3d::editor::view::figure::traced((*made)->rig, (*made)->pose(*scene, scene->evaluate()), (*made)->skin(figure->setup()));
        BOOST_REQUIRE_EQUAL(traced.size(), 1U);
        return traced.front().at.positions;
    }

    v3d::editor::scene::figure::Rigs rigs;
    Points square{ { 0.0F, 0.0F }, { 1.0F, 0.0F }, { 1.0F, 1.0F }, { 0.0F, 1.0F } };
};

Points through(const glm::mat3& by, const Points& points) {
    Points made;
    for (const glm::vec2& point : points) {
        made.emplace_back(by * glm::vec3(point, 1.0F));
    }
    return made;
}

/**
 * Whether two loops go through the same points in the same order, wherever each starts.
 **/
void sameLoop(Points left, const Points& right) {
    BOOST_REQUIRE_EQUAL(left.size(), right.size());
    const auto near = [](const glm::vec2& one, const glm::vec2& other) { return glm::distance(one, other) < 1.0e-4F; };
    const auto start = std::ranges::find_if(left, [&](const glm::vec2& each) { return near(each, right.front()); });
    BOOST_REQUIRE(start != left.end());
    std::ranges::rotate(left, start);
    BOOST_CHECK(std::ranges::equal(left, right, near));
}

BOOST_AUTO_TEST_SUITE(figure_outlines_command_test)

/**
 * A clip is added to a slot, which shows it when it shows nothing, and goes through its points in
 * their order. Its end and its side can be changed.
 **/
BOOST_FIXTURE_TEST_CASE(a_clip_is_added_and_ended, Guided) {
    BOOST_CHECK_EQUAL(run(figure::addClip(subject(), { .points = square }, { .slot = "arm" }, "")), "added the clip clip to the slot guide");
    BOOST_CHECK_EQUAL(figure->setup().slots.front().shows, "clip");
    const auto& clip = std::get<flat::outline::Clipping>(last().shape);
    BOOST_CHECK_EQUAL(clip.end, figure->setup().slots[1].id);
    BOOST_CHECK(!clip.outside);
    sameLoop(drawn(), through(stands(body), square));
    BOOST_CHECK_EQUAL(run(figure::endClip(subject("clip"), { .slot = "body", .outside = true })), "made the clip clip show the parts outside it, to the slot body");
    BOOST_CHECK_EQUAL(run(figure::endClip(subject("clip"), { .slot = "" })), "made the clip clip show the parts outside it, to the front");

    const std::string own = "a clip ends at another slot than its own";
    BOOST_CHECK_EQUAL(refused(figure::endClip(subject("clip"), { .slot = "guide" })), "end clip: " + own);
    BOOST_CHECK_EQUAL(refused(figure::addClip(subject(), { .points = square }, { .slot = "guide" }, "")), "add clip: " + own);
    BOOST_CHECK_EQUAL(refused(figure::endClip(subject("clip"), { .slot = "leg" })), "end clip: there is no slot called leg");
    BOOST_CHECK_EQUAL(refused(figure::endClip(subject("torso", "body"), { .slot = "arm" })), "end clip: torso is a region, and not a clip");
    BOOST_CHECK_EQUAL(refused(figure::changePath(subject("clip"), { .closed = true })), "change path: clip is a clip, and not a path");
}

/**
 * A clip whose end slot goes runs to the front, and the message says so.
 **/
BOOST_FIXTURE_TEST_CASE(a_clip_outlives_its_end, Guided) {
    run(figure::addClip(subject(), { .points = square }, { .slot = "arm" }, "mask"));
    const figure::Change::Made removed = figure::removeSlot(subject("", "arm"));
    BOOST_CHECK_EQUAL(run(removed), "removed the slot arm from " + figure->name() + ". Clips whose end slot was removed run to the front now: mask of the slot guide");
    BOOST_CHECK_EQUAL(std::get<flat::outline::Clipping>(last().shape).end, 0);
    (*removed)->undo();
    const std::string before = look(*scene);
    v3d::editor::command::Remove remove(scene, { arm });
    remove.redo();
    BOOST_CHECK_EQUAL(std::get<flat::outline::Clipping>(last().shape).end, 0);
    remove.undo();
    BOOST_CHECK_EQUAL(look(*scene), before);
}

/**
 * A copy of a slot with a clip ends at the same slot, and binds to the same joints.
 **/
BOOST_FIXTURE_TEST_CASE(a_clip_is_copied_with_its_slot, Guided) {
    run(figure::addClip(subject(), { .points = square }, { .slot = "arm" }, "mask"));
    run(figure::bindRegion(subject("mask"), {}));
    run(figure::duplicateSlot(subject(), "copy"));
    const auto& [slots, attachments, skins, worn] = figure->setup();
    const auto copied = std::ranges::find(slots, "copy", &flat::Slot::name);
    BOOST_REQUIRE(copied != slots.end());
    const auto shape = std::ranges::find(attachments, copied->id, &flat::Attachment::slot);
    BOOST_REQUIRE(shape != attachments.end());
    const auto& clip = std::get<flat::outline::Clipping>(shape->shape);
    BOOST_CHECK_EQUAL(clip.end, std::ranges::find(slots, "arm", &flat::Slot::name)->id);
    BOOST_CHECK_EQUAL(clip.binds.size(), 2U);
}

/**
 * Points that make no shape are refused, and change nothing.
 **/
BOOST_FIXTURE_TEST_CASE(points_that_make_no_shape_are_refused, Guided) {
    const float infinite = std::numeric_limits<float>::infinity();
    BOOST_CHECK_EQUAL(refused(figure::addBox(subject(), { .points = { { 0.0F, 0.0F }, { 1.0F, 0.0F } } }, "")), "add bounding box: a polygon has at least 3 points");
    BOOST_CHECK_EQUAL(refused(figure::addPath(subject(), { .points = { { 0.0F, 0.0F } } }, {}, "")), "add path: a path has at least 2 points");
    BOOST_CHECK_EQUAL(refused(figure::addPath(subject(), { .points = { { 0.0F, 0.0F }, { infinite, 0.0F } } }, {}, "")), "add path: a point is two finite numbers");
    BOOST_CHECK_EQUAL(refused(figure::addPath(subject(), { .points = square, .handles = square }, {}, "")),
        "add path: each point has two handles, and there are 4 points and 4 handles");
    BOOST_CHECK_EQUAL(refused(figure::addBox(subject(), { .points = square, .handles = square }, "")), "add bounding box: only a path has handles");
    BOOST_CHECK(!refused(figure::addPoint(subject(), glm::vec2(infinite, 0.0F), 0.0F, "")).empty());
    BOOST_CHECK_EQUAL(refused(figure::drawRegion(subject("torso", "body"), { .points = square })),
        "draw region: torso is a region, and not a clip, a bounding box or a path, whose points can be drawn");
}

/**
 * A point stands on its slot's joint and points the way it is turned. It has no scale or size, and
 * no image to show or to color.
 **/
BOOST_FIXTURE_TEST_CASE(a_point_is_added_and_placed, Guided) {
    run(figure::addPoint(subject(), glm::vec2(0.5F, 1.0F), 30.0F, "muzzle"));
    sameLoop(drawn(), through(stands(body), { { 0.5F, 1.0F } }));
    BOOST_CHECK_EQUAL(run(figure::placeRegion(subject("muzzle"), { .translation = glm::vec2(2.0F, 1.0F) })), "placed the point muzzle");
    const auto& point = std::get<flat::outline::Point>(last().shape);
    BOOST_CHECK(point.translation == glm::vec2(2.0F, 1.0F));
    BOOST_CHECK_EQUAL(point.rotation, 30.0F);
    BOOST_CHECK_EQUAL(refused(figure::placeRegion(subject("muzzle"), { .size = glm::vec2(1.0F) })),
        "place region: a point has a translation and a rotation, and no scale or size");
    BOOST_CHECK_EQUAL(refused(figure::colourRegion(subject("muzzle"), glm::vec4(1.0F))), "color region: muzzle is a point, which shows no image");
    BOOST_CHECK_EQUAL(refused(figure::showImages(subject("muzzle"), {}, { .shown = 0 })), "region images: muzzle is a point, which shows no image");
    BOOST_CHECK_EQUAL(refused(figure::bindRegion(subject("muzzle"), {})), "bind region: muzzle is a point, which has no points to bind");
    BOOST_CHECK_EQUAL(refused(figure::makeMesh(subject("muzzle"), {})), "make mesh: muzzle is a point, and only a region is made a mesh");
}

/**
 * A path without handles is smooth through its points. One with handles has them where they are
 * given, and keeps them.
 **/
BOOST_FIXTURE_TEST_CASE(a_path_is_added_and_changed, Guided) {
    const Points ends{ { 0.0F, 0.0F }, { 2.0F, 0.0F } };
    const Points handles{ { -1.0F, 0.0F }, { 0.5F, 1.0F }, { 1.5F, 1.0F }, { 3.0F, 0.0F } };
    run(figure::addPath(subject(), { .points = ends }, { .closed = true }, "track"));
    const auto path = [this]() { return std::get<flat::outline::Path>(last().shape); };
    const auto points = [&path]() { return std::get<v3d::curve::Bezier>(path().curve.shape).points; };
    BOOST_CHECK(points().front().rightType == v3d::curve::Handle::Automatic);
    BOOST_CHECK(path().curve.closed);
    BOOST_CHECK(path().constantSpeed);
    BOOST_CHECK_EQUAL(run(figure::changePath(subject("track"), { .closed = false, .constantSpeed = false })), "changed the path track");
    BOOST_CHECK(!path().curve.closed);
    BOOST_CHECK(!path().constantSpeed);
    BOOST_CHECK_EQUAL(run(figure::drawRegion(subject("track"), { .points = ends, .handles = handles })), "drew the path track through 2 points");
    BOOST_CHECK(points().front().rightType == v3d::curve::Handle::Free);
    const Points wanted{ handles[0], ends[0], handles[1], handles[2], ends[1], handles[3] };
    sameLoop(drawn(), through(stands(body), wanted));
}

/**
 * Each kind but a point is bound to joints and weighed as a mesh is. It starts where it was, and
 * then goes with the joint that has its weight. Drawn through as many points, it stays bound.
 **/
BOOST_FIXTURE_TEST_CASE(each_kind_is_bound_as_a_mesh_is, Guided) {
    run(figure::addClip(subject(), { .points = square }, {}, "clip"));
    run(figure::addBox(subject(), { .points = square }, "box"));
    run(figure::addPath(subject(), { .points = square }, {}, "path"));
    for (const char* const name : { "clip", "box", "path" }) {
        BOOST_TEST_CONTEXT(name) {
            if (figure->setup().slots.front().shows != name) {
                run(figure::showInSlot(subject(), name));
            }
            arm->pose({ .rest = arm->pose().rest });
            const Points before = drawn();
            const figure::Change::Made bound = figure::bindRegion(subject(name), {});
            run(bound);
            sameLoop(drawn(), before);
            // each point follows one joint alone
            const flat::Attachment& given = *std::ranges::find(figure->setup().attachments, name, &flat::Attachment::name);
            if (const auto* const path = std::get_if<flat::outline::Path>(&given.shape)) {
                BOOST_CHECK(std::ranges::all_of(path->influences, [](const auto& each) { return each.size() == 1U && each.front().weight == 1.0F; }));
            } else {
                const auto* const weights = given.geometry()->attributes().values<v3d::brep::weight::Influences>(v3d::brep::Attributes::WEIGHTS);
                BOOST_REQUIRE(weights);
                BOOST_CHECK(std::ranges::all_of(*weights, [](const auto& each) { return each.size() == 1U && each.front().weight == 1.0F; }));
            }
            run(figure::weighRegion(subject(name), { .points = { 0, 1, 2, 3 }, .joint = arm, .weight = 1.0F }));
            const glm::mat3 stood = stands(arm);
            arm->pose({ .own = { .translation = glm::vec2(0.0F, 1.0F), .rotation = 70.0F }, .rest = arm->pose().rest });
            const glm::mat3 went = stands(arm) * glm::inverse(stood);
            sameLoop(drawn(), through(went, before));

            // the points are given in the slot's space as it was bound
            Points moved = square;
            moved[2] = glm::vec2(3.0F, 2.0F);
            run(figure::drawRegion(subject(name), { .points = moved }));
            if (std::string(name) != "path") {
                sameLoop(drawn(), through(went * stands(body), moved));
            }
            const auto held = std::ranges::find(figure->setup().attachments, name, &flat::Attachment::name);
            BOOST_CHECK_EQUAL(held->joints().size(), 2U);
            const std::string said = run(figure::drawRegion(subject(name), { .points = { { 0.0F, 0.0F }, { 1.0F, 0.0F }, { 0.0F, 1.0F } } }));
            BOOST_CHECK(said.ends_with(" through 3 points, and unbound it, since it had another number of them"));
            sameLoop(drawn().size() == 9U ? Points{ drawn()[1], drawn()[4], drawn()[7] } : drawn(),
                through(stands(body), { { 0.0F, 0.0F }, { 1.0F, 0.0F }, { 0.0F, 1.0F } }));
        }
    }
}

/**
 * What a slot shows without an image keeps its place when the slot goes to another joint.
 **/
BOOST_FIXTURE_TEST_CASE(each_kind_stays_in_place_on_another_joint, Guided) {
    run(figure::addClip(subject(), { .points = square }, {}, "clip"));
    run(figure::addPoint(subject(), glm::vec2(0.5F, 1.0F), 30.0F, "point"));
    run(figure::addPath(subject(), { .points = square, .handles = { square[0], square[1], square[1], square[2], square[2], square[3], square[3], square[0] } }, {}, "path"));
    for (const char* const name : { "clip", "point", "path" }) {
        BOOST_TEST_CONTEXT(name) {
            if (figure->setup().slots.front().shows != name) {
                run(figure::showInSlot(subject(), name));
            }
            const Points before = drawn();
            run(figure::moveSlot(subject(), arm, true));
            BOOST_CHECK_EQUAL(figure->setup().slots.front().joint, arm->documentId());
            sameLoop(drawn(), before);
            run(figure::moveSlot(subject(), body, true));
            sameLoop(drawn(), before);
        }
    }
}

/**
 * The points of a figure are numbered across its attachments, so a change that gives the numbers to
 * other points clears the selected ones, and another keeps them.
 **/
BOOST_FIXTURE_TEST_CASE(a_new_numbering_clears_the_selected_points, Guided) {
    using v3d::editor::scene::item::Component;
    run(figure::addBox(subject(), { .points = square }, "one"));
    run(figure::addBox(subject(), { .points = square }, "two"));
    BOOST_CHECK((flat::outline::pointAt(figure->setup(), 5) == flat::outline::Spot{ .attachment = 4, .point = 1 }));
    BOOST_CHECK(!flat::outline::pointAt(figure->setup(), 8));
    scene->components().select(figure->id(), Component::Vertex, 5, true);
    run(figure::colourSlot(subject(), glm::vec4(0.5F)));
    BOOST_CHECK(scene->components().any(figure->id()));
    run(figure::removeRegion(subject("one")));
    BOOST_CHECK(!scene->components().any(figure->id()));
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
