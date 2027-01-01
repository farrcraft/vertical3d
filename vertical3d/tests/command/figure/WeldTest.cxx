/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/rig/Part.h>
#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/weight/Edit.h>
#include <api/brep/weight/Groups.h>
#include <api/brep/weight/Transfer.h>
#include <api/image/Image.h>
#include <api/log/Logger.h>
#include <api/type/Failure.h>
#include <api/type/geometry/Plane.h>
#include <vertical3d/src/command/Duplicate.h>
#include <vertical3d/src/command/figure/Change.h>
#include <vertical3d/src/command/figure/mesh/Edit.h>
#include <vertical3d/src/command/figure/mesh/Trace.h>
#include <vertical3d/src/command/figure/mesh/Weld.h>
#include <vertical3d/src/command/figure/Meshes.h>
#include <vertical3d/src/command/figure/Named.h>
#include <vertical3d/src/command/figure/Regions.h>
#include <vertical3d/src/command/figure/Slots.h>
#include <vertical3d/src/command/figure/Tracing.h>
#include <vertical3d/src/command/Import.h>
#include <vertical3d/src/command/Parent.h>
#include <vertical3d/src/command/Remove.h>
#include <vertical3d/src/command/weight/Change.h>
#include <vertical3d/src/command/weight/Groups.h>
#include <vertical3d/src/command/weight/Points.h>
#include <vertical3d/src/command/weight/Target.h>
#include <vertical3d/src/scene/exchange/Import.h>
#include <vertical3d/src/scene/figure/Rigs.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/Mesh.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/store/Project.h>
#include <vertical3d/tests/support/figure/MeshBench.h>
#include <vertical3d/tests/support/Figures.h>
#include <vertical3d/tests/support/Look.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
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
#include <glm/gtc/matrix_transform.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace {

namespace figure = v3d::editor::command::figure;
namespace flat = v3d::editor::scene::item::flat;
namespace mesh = v3d::editor::command::figure::mesh;
namespace rig = v3d::animation::rig;
namespace weight = v3d::editor::command::weight;
using v3d::brep::BRep;
using v3d::brep::Index;
using Points = std::vector<Index>;

/**
 * A sleeve in two halves, which meet at the elbow. The upper half is the torso, from the body's
 * joint to the arm's a unit from it, and the lower is the wave, from the arm's joint for a unit
 * more. The points of each go up across it, a column at a time, so the edge they share has points 4
 * and 5 of the torso and points 0 and 1 of the wave. The torso is bound to both joints and the wave
 * to the arm alone.
 **/
struct Halves : v3d::editor::test::MeshBench {
    Halves() {
        body->length(1.0F);
        arm->pose({ .rest = { .translation = glm::vec2(1.0F, 0.0F) } });
        arm->length(1.0F);
        run(figure::makeMesh(torso(), strip({ 0.0F, 0.5F, 1.0F }, 0.25F)));
        run(figure::bindRegion(torso(), { body, arm }));
        const std::vector<float> shares{ 0.0F, 0.2F, 0.5F };
        for (Index column = 0; column < 3; column++) {
            run(figure::weighRegion(torso(), { .points = { column * 2, (column * 2) + 1 }, .joint = arm, .weight = shares[column] }));
        }
    }

    figure::Change::Subject torso() const {
        return subject("body", "torso");
    }

    figure::Change::Subject wave() const {
        return subject("arm", "wave");
    }

    static figure::Named upper() {
        return { .slot = "body", .region = "torso" };
    }

    static figure::Named lower() {
        return { .slot = "arm", .region = "wave" };
    }

    /**
     * Columns of two points at some places along x, which show the image from end to end.
     **/
    static figure::Tracing strip(const std::vector<float>& columns, float half) {
        figure::Tracing tracing;
        for (std::uint32_t column = 0; column < columns.size(); column++) {
            const float x = columns[column];
            const float along = (x - columns.front()) / (columns.back() - columns.front());
            tracing.points.insert(tracing.points.end(), { glm::vec2(x, -half), glm::vec2(x, half) });
            tracing.uvs.insert(tracing.uvs.end(), { glm::vec2(along, 0.0F), glm::vec2(along, 1.0F) });
            if (column > 0) {
                const std::uint32_t at = column * 2;
                tracing.triangles.insert(tracing.triangles.end(), { at - 2, at, at + 1, at - 2, at + 1, at - 1 });
            }
        }
        return tracing;
    }

    /** Make the lower half of some columns and bind it to the arm. **/
    void sleeve(const std::vector<float>& columns, float half = 0.25F) const {
        run(figure::makeMesh(wave(), strip(columns, half)));
        run(figure::bindRegion(wave(), { arm }));
    }

    /** Make the lower half with the upper half's edge, and weld it. **/
    void welded() const {
        sleeve({ 0.0F, 0.5F, 1.0F });
        run(mesh::weld(wave(), upper(), {}));
    }

    const flat::Mesh& shape(const std::string& name) const {
        return std::get<flat::Mesh>(attachment(name).shape);
    }

    Points every(const std::string& name) const {
        Points points(geometry(name).vertexCount());
        std::iota(points.begin(), points.end(), Index{ 0 });
        return points;
    }

    /** The weight a point of a mesh has on a joint. **/
    float on(const std::string& name, Index point, const boost::shared_ptr<flat::Joint>& joint) const {
        const std::vector<flat::Mesh::Bind>& binds = shape(name).binds;
        const auto bind = std::ranges::find(binds, joint->documentId(), &flat::Mesh::Bind::joint);
        return bind == binds.end() ? 0.0F : v3d::brep::weight::weightOf(geometry(name), point, *v3d::brep::weight::groupNamed(geometry(name), bind->group));
    }

    weight::Target target(const figure::Change::Subject& part) const {
        return { .scene = scene, .part = part };
    }

    /** Do a change of weights. **/
    static std::string done(const weight::Change::Made& made) {
        BOOST_REQUIRE_MESSAGE(made.has_value(), (made ? std::string() : made.error().reason));
        (*made)->redo();
        return (*made)->said();
    }

    static std::string refused(const weight::Change::Made& made) {
        return made ? std::string() : made.error().reason;
    }
    using MeshBench::refused;

    /** Where the engine draws the points of a slot at the current frame. **/
    std::vector<glm::vec2> drawn(const std::string& slot) {
        const v3d::editor::scene::figure::Rigs::Made made = rigs.of(*scene, *figure);
        BOOST_REQUIRE_MESSAGE(made.has_value(), (made ? std::string() : made.error().reason));
        std::vector<rig::Part> parts;
        rig::parts((*made)->rig, (*made)->pose(*scene, scene->evaluate()), 0, &parts);
        const auto found = std::ranges::find_if(parts, [&](const rig::Part& each) { return (*made)->rig.slots[each.slot].name == slot; });
        BOOST_REQUIRE(found != parts.end());
        return found->positions;
    }

    /**
     * How far two points that are in one place at rest come apart as the elbow turns, at the most.
     * @param pairs how many there are
     **/
    float gap(std::size_t pairs) {
        const auto stand = [this](float angle) { arm->pose({ .own = { .rotation = angle }, .rest = arm->pose().rest }); };
        const float was = arm->pose().own.rotation;
        stand(0.0F);
        const std::vector<glm::vec2> over = drawn("body");
        const std::vector<glm::vec2> under = drawn("arm");
        std::vector<std::pair<std::size_t, std::size_t>> met;
        for (std::size_t one = 0; one < over.size(); one++) {
            for (std::size_t other = 0; other < under.size(); other++) {
                if (glm::distance(over[one], under[other]) < 1.0e-5F) {
                    met.emplace_back(one, other);
                }
            }
        }
        BOOST_CHECK_EQUAL(met.size(), pairs);
        float most = 0.0F;
        for (int turn = -6; turn <= 6; turn++) {
            stand(static_cast<float>(turn) * 25.0F);
            const std::vector<glm::vec2> bent = drawn("body");
            const std::vector<glm::vec2> below = drawn("arm");
            for (const auto& [one, other] : met) {
                most = std::max(most, glm::distance(bent[one], below[other]));
            }
        }
        stand(was);
        return most;
    }

    /**
     * Check that the points of the lower half on the shared edge have the weights that are nearest
     * on the upper one, found by another function than a weld uses.
     **/
    void checkSeam(std::size_t pairs) {
        BOOST_CHECK_SMALL(gap(pairs), 1.0e-5F);
        BRep wanted = geometry("wave");
        Points held = every("wave");
        std::erase_if(held, [this](Index point) { return place("wave", point).x > 0.001F; });
        BOOST_CHECK_GE(held.size(), pairs);
        BOOST_REQUIRE(v3d::brep::weight::transfer(wanted, held, geometry("torso"), glm::translate(glm::mat4(1.0F), glm::vec3(1.0F, 0.0F, 0.0F)), {}).has_value());
        for (const Index point : held) {
            for (Index group = 0; group < geometry("wave").groups().size(); group++) {
                BOOST_CHECK_SMALL(v3d::brep::weight::weightOf(wanted, point, group) - v3d::brep::weight::weightOf(geometry("wave"), point, group), 1.0e-6F);
            }
        }
    }

    v3d::editor::scene::figure::Rigs rigs;
};

/** An image that is painted all over. **/
mesh::Pixels painted() {
    return [](std::int64_t /*part*/) {
        const glm::uvec2 size(32U, 16U);
        const boost::shared_ptr<v3d::image::Image> image =
            boost::make_shared<v3d::image::Image>(size, v3d::image::Image::Format::RGBA, v3d::image::Image::ChannelType::Integer8);
        std::fill_n(image->data(), static_cast<std::size_t>(size.x) * size.y * 4, static_cast<unsigned char>(255));
        return image;
    };
}

BOOST_AUTO_TEST_SUITE(figure_weld_test)

/**
 * Two meshes that share an edge and its points stay together at every angle of the elbow once they
 * are welded. The lower one is then bound to the upper one's joint. An undo gives it back the
 * weights it had.
 **/
BOOST_FIXTURE_TEST_CASE(a_shared_edge_stays_closed, Halves) {
    sleeve({ 0.0F, 0.5F, 1.0F });
    BOOST_CHECK_GT(gap(2), 0.1F);
    const flat::Mesh before = shape("wave");
    BOOST_CHECK_EQUAL(run(mesh::weld(wave(), upper(), {})),
        "welded wave to torso of the slot body, which weighs 2 points of it within 0.01. Bound wave to 1 more joint of what it is welded to");
    checkSeam(2);
    BOOST_REQUIRE_EQUAL(shape("wave").welds.size(), 1U);
    BOOST_CHECK_EQUAL(shape("wave").welds.front().source, attachment("torso").id);
    BOOST_CHECK_CLOSE(shape("wave").welds.front().distance, 0.01F, 0.01F);
    BOOST_CHECK_CLOSE(on("wave", 0, body), 0.5F, 0.01F);
    BOOST_CHECK_EQUAL(on("wave", 2, arm), 1.0F);

    const figure::Change::Made none = mesh::unweld(wave(), {});
    BOOST_REQUIRE(none.has_value());
    (*none)->redo();
    BOOST_CHECK_EQUAL((*none)->said(), "unwelded wave from torso of the slot body. It keeps its weights");
    BOOST_CHECK(shape("wave").welds.empty());
    checkSeam(2);
    (*none)->undo();

    const figure::Change::Made again = mesh::weld(wave(), upper(), {});
    BOOST_REQUIRE(again.has_value());
    BOOST_CHECK((*again)->empty());
    run(mesh::unweld(wave(), upper()));
    BOOST_CHECK(shape("wave").binds != before.binds);
}

/**
 * Where two meshes overlap, each held point has the weights of the place it covers. The message
 * counts those on an edge of the other mesh where it has no point, and its points on an edge of
 * this one.
 **/
BOOST_FIXTURE_TEST_CASE(an_overlap_takes_the_weights_it_covers, Halves) {
    sleeve({ -0.7F, -0.2F, 0.0F, 1.0F }, 0.2F);
    BOOST_CHECK_EQUAL(run(mesh::weld(wave(), upper(), 0.0F)), "welded wave to torso of the slot body, which weighs 6 points of it within 0. 2 points on a "
        "shared edge have no partner on the other mesh, so a bend can leave a thin gap there. Bound wave to 1 more joint of what it is welded to");
    const std::vector<float> wanted{ 0.12F, 0.38F, 0.5F, 1.0F };
    for (Index point = 0; point < 8; point++) {
        BOOST_TEST_CONTEXT("point " << point) {
            BOOST_CHECK_CLOSE(on("wave", point, arm), wanted[point / 2], 0.01F);
            BOOST_CHECK_SMALL(on("wave", point, body) - (1.0F - wanted[point / 2]), 1.0e-5F);
        }
    }
    run(figure::removeRegion(wave()));
    run(figure::makeMesh(subject("arm", "fist"), strip({ 0.0F, 1.0F }, 0.255F)));
    run(figure::bindRegion(subject("arm", "fist"), { arm }));
    BOOST_CHECK(run(mesh::weld(subject("arm", "fist"), upper(), {})).contains("weighs 2 points of it within 0.01. 2 points on a shared edge have no partner"));
}

/**
 * The seam stays closed whatever is done to either mesh.
 **/
BOOST_FIXTURE_TEST_CASE(the_seam_holds_after_each_change, Halves) {
    welded();
    const weight::Target over = target(torso());
    const weight::Target under = target(wave());
    const auto weigh = [](const auto& make) { return [make]() { return done(make()); }; };
    const auto change = [this](const auto& make) { return [this, make]() { return run(make()); }; };
    struct Step final {
        std::string name;
        std::function<std::string()> make;
        std::size_t pairs;
    };
    const std::vector<Step> steps{
        { "set above", weigh([&]() { return weight::set(over, { .points = { 4, 5 } }, "arm", 0.8F); }), 2 },
        { "set below", weigh([&]() { return weight::set(under, { .points = { 0, 2, 3 } }, "body", 0.3F); }), 2 },
        { "smooth above", weigh([&]() { return weight::smooth(over, { .points = every("torso") }, "", 0.5F); }), 2 },
        { "smooth below", weigh([&]() { return weight::smooth(under, { .points = every("wave") }, "", 0.5F); }), 2 },
        { "weigh above", change([&]() { return figure::weighRegion(torso(), { .points = { 4 }, .joint = arm, .weight = 0.1F }); }), 2 },
        { "a point above", change([&]() { return mesh::addPointOnEdge(torso(), { 4, 5 }, 0.5F); }), 2 },
        { "a point below", change([&]() { return mesh::addPointOnEdge(wave(), { 0, 1 }, 0.5F); }), 3 },
        { "weigh the new point", change([&]() { return figure::weighRegion(torso(), { .points = { 6 }, .joint = arm, .weight = 0.9F }); }), 3 },
        { "no point above", change([&]() { return mesh::removePoints(torso(), { 6 }); }), 2 },
        { "no point below", change([&]() { return mesh::removePoints(wave(), { 6 }); }), 2 },
        { "trace above", change([&]() { return mesh::trace(torso(), painted(), { .outline = { .tolerance = 0.0F, .padding = 0 } }); }), 2 },
        { "trace below", change([&]() { return mesh::trace(wave(), painted(), { .outline = { .tolerance = 0.0F, .padding = 0 } }); }), 2 },
        { "remove a group below", weigh([&]() { return weight::removeGroup(under, "body"); }), 2 } };
    for (const Step& step : steps) {
        BOOST_TEST_CONTEXT(step.name) {
            step.make();
            checkSeam(step.pairs);
        }
    }
}

/**
 * A command leaves the points a weld holds as they are, and names the mesh that weighs them. One
 * that is given no other point is refused.
 **/
BOOST_FIXTURE_TEST_CASE(a_held_point_is_weighed_by_its_source, Halves) {
    welded();
    const weight::Target under = target(wave());
    const std::string instead = "wave is welded to torso of the slot body, which weighs ";
    BOOST_CHECK_EQUAL(refused(weight::set(under, { .points = { 0, 1 } }, "arm", 1.0F)), "set weights: " + instead + "those points instead");
    BOOST_CHECK_EQUAL(refused(weight::normalize(under, { .points = { 1 } })), "normalize weights: " + instead + "that point instead");
    BOOST_CHECK_EQUAL(refused(figure::weighRegion(wave(), { .points = { 1 }, .joint = arm, .weight = 1.0F })), "region weights: " + instead + "that point instead");
    const std::string left = ". Left out 1 point that a weld holds, since torso of the slot body weighs it";
    BOOST_CHECK_EQUAL(done(weight::set(under, { .points = { 1, 2 } }, "body", 0.25F)), "changed the weights of wave in body" + left);
    BOOST_CHECK_EQUAL(run(figure::weighRegion(wave(), { .points = { 0, 3 }, .joint = body, .weight = 0.25F })), "gave 1 point of wave a weight on body" + left);
    for (const Index point : { 2U, 3U }) {
        BOOST_CHECK_CLOSE(on("wave", point, arm), 0.75F, 0.01F);
    }
    BOOST_CHECK_EQUAL(refused(weight::set(under, { .points = { 0, 9 } }, "arm", 1.0F)), "set weights: the mesh has no vertex 9");
    v3d::type::geometry::Plane middle;
    middle.set(glm::vec3(1.0F, 0.0F, 0.0F), 0.5F);
    BOOST_CHECK(done(weight::mirror(under, { .points = { 0, 4 } }, { .from = "body", .to = "arm", .plane = middle })).ends_with(left));
    checkSeam(2);
}

/**
 * A group that follows no joint keeps its weights at a held point. One whose joint the source does
 * not follow loses the point. A joint of the source that weighs no held point is not bound.
 **/
BOOST_FIXTURE_TEST_CASE(groups_are_matched_by_their_joints, Halves) {
    const boost::shared_ptr<flat::Joint> hand = joint("hand", arm);
    const boost::shared_ptr<flat::Joint> tail = joint("tail", body);
    run(figure::bindRegion(torso(), { body, arm, tail }));
    run(figure::makeMesh(wave(), strip({ 0.0F, 0.5F, 1.0F }, 0.25F)));
    run(figure::bindRegion(wave(), { arm, hand }));
    done(weight::renameGroup(target(wave()), { .group = "arm", .name = "body" }));
    done(weight::set(target(wave()), { .points = { 0, 1 } }, "hand", 0.5F));
    done(weight::addGroup(target(wave()), "ink"));
    done(weight::set(target(wave()), { .points = { 0 }, .whole = false }, "ink", 0.25F));
    run(mesh::weld(wave(), upper(), {}));
    BOOST_CHECK((geometry("wave").groups() == std::vector<std::string>{ "body", "hand", "ink", "body.001" }));
    BOOST_CHECK_EQUAL(shape("wave").binds.size(), 3U);
    BOOST_CHECK_EQUAL(on("wave", 0, hand), 0.0F);
    BOOST_CHECK_CLOSE(on("wave", 0, arm), 0.5F, 0.01F);
    BOOST_CHECK_CLOSE(on("wave", 0, body), 0.5F, 0.01F);
    BOOST_CHECK_EQUAL(v3d::brep::weight::weightOf(geometry("wave"), 0, 2), 0.25F);
    BOOST_CHECK_SMALL(gap(2), 1.0e-5F);
}

/**
 * Meshes that cannot be welded are told why, and nothing changes.
 **/
BOOST_FIXTURE_TEST_CASE(what_cannot_be_welded_is_refused, Halves) {
    welded();
    const std::string before = v3d::editor::test::look(*scene);
    const std::string why = "weld: wave cannot be welded to torso of the slot body, since they ";
    BOOST_CHECK_EQUAL(refused(mesh::weld(torso(), lower(), {})), "weld: torso cannot be welded to wave of the slot arm, which takes weights from it");
    BOOST_CHECK_EQUAL(refused(mesh::weld(wave(), lower(), {})), "weld: wave cannot be welded to itself");
    BOOST_CHECK_EQUAL(refused(mesh::weld(subject("arm", "fist"), upper(), {})), "weld: fist is a region and not a mesh");
    BOOST_CHECK_EQUAL(refused(mesh::weld(wave(), { .slot = "arm", .region = "fist" }, {})), "weld: fist is not a mesh");
    BOOST_CHECK_EQUAL(refused(mesh::weld(wave(), upper(), -1.0F)), "weld: a distance is a number from 0 up");
    BOOST_CHECK_EQUAL(refused(mesh::unweld(torso(), {})), "unweld: torso is welded to no mesh");
    BOOST_CHECK_EQUAL(refused(mesh::unweld(torso(), lower())), "unweld: torso is not welded to wave of the slot arm");
    BOOST_CHECK_EQUAL(v3d::editor::test::look(*scene), before);

    run(mesh::unweld(wave(), {}));
    run(mesh::movePoints(wave(), { { .point = 0, .to = { 0.1F, -0.25F } }, { .point = 1, .to = { 0.1F, 0.25F } } }, false));
    BOOST_CHECK_EQUAL(refused(mesh::weld(wave(), upper(), {})), "weld: no point of wave that another weld does not hold is within 0.009 of torso of the slot body");
    run(mesh::weld(wave(), upper(), 0.11F));
    BOOST_CHECK_CLOSE(on("wave", 0, body), 0.5F, 0.1F);
    run(mesh::unweld(wave(), {}));

    run(figure::bindRegion(torso(), { body }));
    run(figure::bindRegion(wave(), { arm }));
    BOOST_CHECK_EQUAL(refused(mesh::weld(wave(), upper(), 0.11F)), why + "are bound to no joint in common. Bind both to one joint at least, at one pose");
    run(figure::bindRegion(torso(), { body, arm }));
    arm->pose({ .own = { .rotation = 30.0F }, .rest = arm->pose().rest });
    run(figure::bindRegion(wave(), { body, arm }));
    BOOST_CHECK_EQUAL(refused(mesh::weld(wave(), upper(), 0.11F)), why + "were bound at two poses. Bind both at one pose");
}

/**
 * A linked mesh is not welded, and stands for its source when another is welded to it.
 **/
BOOST_FIXTURE_TEST_CASE(a_linked_mesh_stands_for_its_source, Halves) {
    sleeve({ 0.0F, 0.5F, 1.0F });
    run(figure::linkMesh(torso(), {}, { .slot = "arm", .name = "coat" }));
    BOOST_CHECK_EQUAL(refused(mesh::weld(subject("arm", "coat"), lower(), {})), "weld: coat is linked to torso of the slot body, which is welded instead");
    BOOST_CHECK(run(mesh::weld(wave(), { .slot = "arm", .region = "coat" }, {})).starts_with("welded wave to torso of the slot body"));
    BOOST_CHECK_EQUAL(shape("wave").welds.front().source, attachment("torso").id);
}

/**
 * A mesh whose source takes from another is weighed after it. A mesh with two sources takes each
 * point from the first that is near it.
 **/
BOOST_FIXTURE_TEST_CASE(sources_are_weighed_first, Halves) {
    sleeve({ 0.0F, 0.5F, 1.0F });
    const figure::Change::Subject fist = subject("arm", "fist");
    const figure::Named third{ .slot = "arm", .region = "fist" };
    run(figure::makeMesh(fist, strip({ 0.0F, 1.0F }, 0.25F)));
    run(figure::bindRegion(fist, { arm, body }));
    // the torso comes first in the figure and last in the chain
    run(mesh::weld(wave(), third, {}));
    run(mesh::weld(torso(), lower(), {}));
    run(figure::weighRegion(fist, { .points = { 0, 1 }, .joint = arm, .weight = 0.35F }));
    BOOST_CHECK_CLOSE(on("wave", 0, arm), 0.35F, 0.01F);
    BOOST_CHECK_CLOSE(on("torso", 4, arm), 0.35F, 0.01F);
    BOOST_CHECK_EQUAL(refused(mesh::weld(fist, upper(), {})), "weld: fist cannot be welded to torso of the slot body, which takes weights from it");

    run(mesh::unweld(torso(), {}));
    run(figure::weighRegion(torso(), { .points = { 4, 5 }, .joint = arm, .weight = 0.6F }));
    // the fist holds every point there is
    BOOST_CHECK(refused(mesh::weld(wave(), upper(), {})).contains("no point of wave that another weld does not hold"));
    run(mesh::unweld(wave(), {}));
    run(mesh::weld(wave(), upper(), {}));
    run(mesh::weld(wave(), third, {}));
    BOOST_CHECK_CLOSE(on("wave", 0, arm), 0.6F, 0.01F);
    BOOST_CHECK_CLOSE(on("wave", 2, arm), (on("fist", 0, arm) + on("fist", 2, arm)) * 0.5F, 0.1F);
    // without the first, the second has its points
    BOOST_CHECK(run(mesh::unweld(wave(), upper())).ends_with("It keeps its weights"));
    BOOST_CHECK_CLOSE(on("wave", 0, arm), 0.35F, 0.01F);
}

/**
 * A weld whose meshes are no longer bound at one pose holds no point, and the message says so. It
 * holds them again once both are bound there.
 **/
BOOST_FIXTURE_TEST_CASE(a_weld_waits_for_one_pose, Halves) {
    welded();
    const std::string none = ". The weld of wave to torso of the slot body holds no point now, since they ";
    BOOST_CHECK_EQUAL(run(figure::unbindRegion(torso())),
        "unbound the mesh torso" + none + "are bound to no joint in common. Bind both to one joint at least, at one pose");
    BOOST_CHECK(run(figure::weighRegion(wave(), { .points = { 0 }, .joint = arm, .weight = 1.0F })).ends_with("a weight on arm"));
    arm->pose({ .own = { .rotation = 20.0F }, .rest = arm->pose().rest });
    BOOST_CHECK_EQUAL(run(figure::bindRegion(torso(), { body, arm })), "bound the mesh torso to 2 joints");
    BOOST_CHECK_EQUAL(on("wave", 0, arm), 1.0F);
    // the bend takes the edges apart
    run(figure::bindRegion(wave(), {}));
    BOOST_CHECK_EQUAL(on("wave", 0, arm), 1.0F);
    arm->pose({ .rest = arm->pose().rest });
    run(figure::bindRegion(torso(), {}));
    BOOST_CHECK_EQUAL(run(figure::bindRegion(wave(), {})), "bound the mesh wave to 2 joints");
    BOOST_CHECK_CLOSE(on("wave", 0, arm), 0.5F, 0.01F);
    BOOST_CHECK_EQUAL(run(mesh::movePoints(wave(), { { .point = 0, .to = { 0.1F, -0.25F } }, { .point = 1, .to = { 0.1F, 0.25F } } }, false)),
        "moved 2 points of the mesh wave with its image. The weld of wave to torso of the slot body holds no point now, "
        "since no point is within its distance that another weld does not hold");
    BOOST_CHECK_EQUAL(shape("wave").welds.size(), 1U);
}

/**
 * A source that goes takes its weld along, by whatever command. The mesh keeps its weights, and the
 * message names it.
 **/
BOOST_FIXTURE_TEST_CASE(a_source_takes_its_weld_along, Halves) {
    welded();
    const float was = on("wave", 0, body);
    const std::string lost = ". No longer welded to a mesh that was removed, with their weights kept: wave of the slot arm";
    const figure::Change::Made region = figure::removeRegion(torso());
    BOOST_CHECK_EQUAL(run(region), "removed the region torso from the slot body" + lost);
    BOOST_CHECK(shape("wave").welds.empty());
    BOOST_CHECK_EQUAL(on("wave", 0, body), was);
    (*region)->undo();
    const figure::Change::Made slot = figure::removeSlot(subject("body", ""));
    BOOST_CHECK_EQUAL(run(slot), "removed the slot body from " + figure->name() + lost);
    (*slot)->undo();
    BOOST_CHECK_EQUAL(shape("wave").welds.size(), 1U);

    const boost::shared_ptr<flat::Joint> half = joint("half", body);
    run(figure::moveSlot(subject("body", ""), half, true));
    v3d::editor::command::Remove gone(scene, { half });
    gone.redo();
    BOOST_CHECK_EQUAL(gone.lost(), lost);
    BOOST_CHECK(shape("wave").welds.empty());
    gone.undo();
    BOOST_CHECK_EQUAL(shape("wave").welds.size(), 1U);

    // the mesh itself goes with nothing to say
    BOOST_CHECK_EQUAL(run(figure::removeRegion(wave())), "removed the region wave from the slot arm");
}

/**
 * A joint does not take one mesh of a weld to another figure.
 **/
BOOST_FIXTURE_TEST_CASE(a_weld_keeps_a_joint_in_its_figure, Halves) {
    const v3d::editor::test::Puppet other(scene);
    welded();
    // neither is bound to what the other goes with, so only the weld is in the way
    run(figure::unbindRegion(wave()));
    run(figure::unbindRegion(torso()));
    v3d::editor::command::Parent move(scene, { .item = arm, .parent = other.body });
    move.redo();
    BOOST_CHECK_EQUAL(move.refused(), "the mesh wave of the slot arm is welded to one that would be in another figure");
}

/**
 * A copy is welded to the copy of its source, or to the source when that was not copied. A copied
 * joint's mesh is bound to other joints than its source then, and only keeps its weights.
 **/
BOOST_FIXTURE_TEST_CASE(a_copy_keeps_its_weld, Halves) {
    welded();
    const auto find = [](const flat::Figure& in, const std::string& slot) {
        const flat::Setup& setup = in.setup();
        const auto found = std::ranges::find_if(setup.attachments, [&](const flat::Attachment& each) {
            return setup.slot(each.slot)->name == slot && std::holds_alternative<flat::Mesh>(each.shape);
        });
        BOOST_REQUIRE(found != setup.attachments.end());
        return *found;
    };
    const auto weldsOf = [](const flat::Attachment& each) { return std::get<flat::Mesh>(each.shape).welds; };

    run(figure::duplicateSlot(subject("arm", ""), "copy"));
    BOOST_CHECK(weldsOf(find(*figure, "copy")) == shape("wave").welds);
    run(figure::removeSlot(subject("copy", "")));

    v3d::editor::command::duplicate(scene, { arm })->redo();
    const flat::Attachment beside = find(*figure, "arm.001");
    BOOST_CHECK(weldsOf(beside).empty());
    BOOST_CHECK(beside.geometry()->attributes() == geometry("wave").attributes());

    v3d::editor::command::duplicate(scene, { body })->redo();
    BOOST_REQUIRE_EQUAL(weldsOf(find(*figure, "arm.002")).size(), 1U);
    BOOST_CHECK_EQUAL(weldsOf(find(*figure, "arm.002")).front().source, find(*figure, "body.001").id);

    v3d::editor::command::duplicate(scene, { figure })->redo();
    const boost::shared_ptr<flat::Figure> other = v3d::editor::scene::item::as<flat::Figure>(scene->selection().front());
    BOOST_REQUIRE(other && other != figure);
    BOOST_REQUIRE_EQUAL(weldsOf(find(*other, "arm")).size(), 1U);
    BOOST_CHECK_EQUAL(weldsOf(find(*other, "arm")).front().source, find(*other, "body").id);
    BOOST_CHECK_NE(find(*other, "body").id, attachment("torso").id);
}

/**
 * A figure that comes in from elsewhere has its welds by the ids its meshes are given.
 **/
BOOST_FIXTURE_TEST_CASE(an_imported_figure_keeps_its_welds, Halves) {
    welded();
    v3d::editor::scene::exchange::Import read;
    read.items = { boost::make_shared<flat::Figure>(), boost::make_shared<flat::Joint>(), boost::make_shared<flat::Joint>() };
    read.parents = { {}, 0U, 1U };
    read.curves.resize(3);
    read.figures = { { .item = 0, .joints = { { .item = 1, .name = "body" }, { .item = 2, .name = "arm" } }, .setup = figure->setup() } };
    // a joint is named by its place plus one
    const auto placed = [this](std::int64_t id) { return id == body->documentId() ? std::int64_t{ 2 } : std::int64_t{ 3 }; };
    for (auto& slot : read.figures.front().setup.slots) {
        slot.joint = placed(slot.joint);
    }
    for (flat::Attachment& each : read.figures.front().setup.attachments) {
        each.bindTo(placed);
    }
    read.pictures = { { .file = *atlas } };
    const boost::filesystem::path directory = boost::filesystem::temp_directory_path() / "v3d_weld_import";
    read.pictures.front().file.path = (directory / atlas->path).generic_string();
    const auto project = boost::make_shared<const v3d::editor::store::Project>(boost::make_shared<v3d::log::Logger>(), directory);
    const auto made = v3d::editor::command::Import::make(scene, read, "sleeve", project);
    BOOST_REQUIRE_MESSAGE(made.has_value(), (made ? std::string() : made.error().reason));
    (*made)->redo();
    const auto other = v3d::editor::scene::item::as<flat::Figure>(read.items.front());
    const flat::Setup& setup = other->setup();
    BOOST_REQUIRE_EQUAL(setup.attachments.size(), 3U);
    const std::vector<flat::Mesh::Weld>& welds = std::get<flat::Mesh>(setup.attachments[1].shape).welds;
    BOOST_REQUIRE_EQUAL(welds.size(), 1U);
    BOOST_CHECK_EQUAL(welds.front().source, setup.attachments[0].id);
    BOOST_CHECK_NE(welds.front().source, attachment("torso").id);
}

/**
 * A mesh whose slot goes to another joint in place keeps its weld, and the distance is as far as it
 * was among its points.
 **/
BOOST_FIXTURE_TEST_CASE(a_weld_stays_as_its_slot_moves, Halves) {
    const boost::shared_ptr<flat::Joint> half = joint("half", body);
    half->pose({ .rest = { .scale = glm::vec2(0.5F) } });
    welded();
    run(figure::moveSlot(subject("arm", ""), half, true));
    BOOST_CHECK_CLOSE(shape("wave").welds.front().distance, 0.02F, 0.1F);
    BOOST_CHECK_SMALL(gap(2), 1.0e-5F);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
