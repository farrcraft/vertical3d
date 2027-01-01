/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/build/Builder.h>
#include <api/brep/build/Options.h>
#include <api/brep/build/Polygons.h>
#include <api/brep/Face.h>
#include <api/brep/HalfEdge.h>
#include <api/brep/Index.h>
#include <api/brep/Vertex.h>
#include <api/brep/weight/Automatic.h>
#include <api/brep/weight/Bones.h>
#include <api/brep/weight/Edit.h>
#include <api/brep/weight/Groups.h>
#include <api/brep/weight/Influence.h>
#include <api/brep/weight/Part.h>
#include <api/brep/weight/Spread.h>
#include <api/brep/weight/Weighed.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <numeric>
#include <optional>
#include <string>
#include <vector>

#include "Weighted.h"

#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/ext/scalar_constants.hpp>
#include <glm/geometric.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace {

namespace weight = v3d::brep::weight;

using v3d::brep::Attributes;
using v3d::brep::BRep;
using v3d::brep::Index;
using weight::Bones;
using weight::Spread;
using weight::tests::holds;
using weight::tests::refusal;

using Loops = std::vector<std::vector<glm::vec3>>;
using Segments = std::vector<Bones::Segment>;

/**
 * A straight tube.
 **/
struct Tube {
    glm::vec3 start{ 0.0F };
    // from the start to the other end
    glm::vec3 along{ 0.0F };
    float radius = 0.0F;
    int rings = 1;
    bool open = false;
};

constexpr int SIDES = 16;

// the way a slanted tube runs, which is along none of the grid's axes
constexpr glm::vec3 SLANT(6.0F, 2.0F, 1.5F);

void addTube(Loops* loops, const Tube& tube) {
    const glm::vec3 way = glm::normalize(tube.along);
    const glm::vec3 other = std::abs(way.z) < 0.9F ? glm::vec3(0.0F, 0.0F, 1.0F) : glm::vec3(1.0F, 0.0F, 0.0F);
    const glm::vec3 right = glm::normalize(glm::cross(way, other));
    const glm::vec3 up = glm::cross(way, right);
    const auto at = [&](int ring, int side) {
        const float angle = 2.0F * glm::pi<float>() * static_cast<float>(side % SIDES) / static_cast<float>(SIDES);
        const float share = static_cast<float>(ring) / static_cast<float>(tube.rings);
        return tube.start + tube.along * share + (right * std::cos(angle) + up * std::sin(angle)) * tube.radius;
    };
    for (int ring = 0; ring < tube.rings; ring++) {
        for (int side = 0; side < SIDES; side++) {
            loops->push_back({ at(ring, side), at(ring, side + 1), at(ring + 1, side + 1), at(ring + 1, side) });
        }
    }
    if (tube.open) {
        return;
    }
    std::vector<glm::vec3> first;
    std::vector<glm::vec3> last;
    for (int side = 0; side < SIDES; side++) {
        first.push_back(at(0, SIDES - side));
        last.push_back(at(tube.rings, side));
    }
    loops->push_back(first);
    loops->push_back(last);
}

boost::shared_ptr<BRep> built(const Loops& loops) {
    const auto made = v3d::brep::build::mesh(v3d::brep::build::Polygons::of(loops), v3d::brep::build::Options{});
    BOOST_REQUIRE_EQUAL(refusal(made), "");
    return made->mesh;
}

/**
 * A flat sheet of square faces from the origin to (width, height, 0).
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the two sides, then one square's
boost::shared_ptr<BRep> sheet(int width, int height, float square) {
    Loops loops;
    for (int x = 0; x < width; x++) {
        for (int y = 0; y < height; y++) {
            const auto at = [square](int across, int up) {
                return glm::vec3(static_cast<float>(across) * square, static_cast<float>(up) * square, 0.0F);
            };
            loops.push_back({ at(x, y), at(x, y + 1), at(x + 1, y + 1), at(x + 1, y) });
        }
    }
    return built(loops);
}

std::vector<Index> everyPoint(const BRep& mesh) {
    std::vector<Index> points(mesh.vertexCount());
    std::iota(points.begin(), points.end(), 0);
    return points;
}

/**
 * A group to each joint, named after its place.
 **/
std::vector<Bones> grouped(BRep* mesh, const std::vector<Segments>& joints) {
    std::vector<Bones> bones;
    for (const Segments& segments : joints) {
        const auto group = weight::addGroup(*mesh, "joint " + std::to_string(bones.size()));
        BOOST_REQUIRE(group.has_value());
        bones.push_back({ .group = *group, .segments = segments });
    }
    return bones;
}

/**
 * Weigh every point of a mesh with no group by some joints.
 **/
weight::Weighed weigh(BRep* mesh, const std::vector<Segments>& joints, const Spread& spread) {
    const std::vector<Bones> bones = grouped(mesh, joints);
    const auto weighed = weight::automatic(*mesh, everyPoint(*mesh), bones, spread, {});
    BOOST_REQUIRE_EQUAL(refusal(weighed), "");
    return *weighed;
}

/**
 * The vertex nearest to a place.
 **/
Index vertexAt(const BRep& mesh, const glm::vec3& place) {
    Index nearest = 0;
    for (Index vertex = 1; vertex < mesh.vertexCount(); vertex++) {
        if (glm::distance(mesh.vertex(vertex)->point(), place) < glm::distance(mesh.vertex(nearest)->point(), place)) {
            nearest = vertex;
        }
    }
    return nearest;
}

/**
 * How far from one the sum of any point's weights is, at the most.
 **/
float missing(const BRep& mesh) {
    float most = 0.0F;
    for (Index vertex = 0; vertex < mesh.vertexCount(); vertex++) {
        float sum = 0.0F;
        for (Index group = 0; group < mesh.groups().size(); group++) {
            sum += weight::weightOf(mesh, vertex, group);
        }
        most = std::max(most, std::abs(1.0F - sum));
    }
    return most;
}

/**
 * The greatest difference between the weights of two points an edge joins.
 **/
float jump(const BRep& mesh, Index group) {
    float most = 0.0F;
    for (Index edge = 0; edge < mesh.edgeCount(); edge++) {
        const v3d::brep::HalfEdge& half = *mesh.edge(edge);
        const Index before = mesh.edge(mesh.edge(mesh.edge(half.next())->next())->next())->vertex();
        most = std::max(most, std::abs(weight::weightOf(mesh, half.vertex(), group) - weight::weightOf(mesh, before, group)));
    }
    return most;
}

/**
 * The two joints of a tube from the origin along SLANT.
 **/
std::vector<Segments> slanted() {
    return { { { .start = glm::vec3(0.0F), .end = SLANT * 0.5F } }, { { .start = SLANT * 0.5F, .end = SLANT } } };
}

BOOST_AUTO_TEST_CASE(automatic_tube_test) {
    constexpr int RINGS = 12;
    for (const bool open : { false, true }) {
        Loops loops;
        addTube(&loops, { .start = glm::vec3(0.0F), .along = SLANT, .radius = 0.5F, .rings = RINGS, .open = open });
        const boost::shared_ptr<BRep> mesh = built(loops);
        const weight::Weighed weighed = weigh(mesh.get(), slanted(), {});
        BOOST_CHECK(weighed.changed);
        BOOST_CHECK(weighed.outside.empty());
        BOOST_CHECK(weighed.unweighed.empty());
        BOOST_CHECK_SMALL(missing(*mesh), 1.0e-5F);

        // the weights are the same all round each ring, and pass from one joint to the other
        std::vector<float> least(RINGS + 1, 1.0F);
        std::vector<float> most(RINGS + 1, 0.0F);
        for (Index vertex = 0; vertex < mesh->vertexCount(); vertex++) {
            const float share = glm::dot(mesh->vertex(vertex)->point(), SLANT) / glm::dot(SLANT, SLANT);
            const auto ring = static_cast<std::size_t>(std::lround(share * static_cast<float>(RINGS)));
            const float held = weight::weightOf(*mesh, vertex, 0);
            least[ring] = std::min(least[ring], held);
            most[ring] = std::max(most[ring], held);
        }
        for (std::size_t ring = 0; ring < least.size(); ring++) {
            BOOST_CHECK_SMALL(most[ring] - least[ring], 0.03F);
            BOOST_CHECK(ring == 0 || most[ring] <= most[ring - 1]);
        }
        BOOST_CHECK_GT(least.front(), 0.98F);
        BOOST_CHECK_CLOSE(most[RINGS / 2], 0.5F, 5.0F);
        BOOST_CHECK_LT(most.back(), 0.02F);
    }
}

BOOST_AUTO_TEST_CASE(automatic_fingers_test) {
    // two fingers with a gap of 0.1 between them, joined at one end by the palm
    Loops loops;
    addTube(&loops, { .start = { 0.0F, 0.3F, 0.0F }, .along = { 5.0F, 0.0F, 0.0F }, .radius = 0.25F, .rings = 20 });
    addTube(&loops, { .start = { 0.0F, -0.3F, 0.0F }, .along = { 5.0F, 0.0F, 0.0F }, .radius = 0.25F, .rings = 20 });
    addTube(&loops, { .start = { -0.2F, -1.0F, 0.0F }, .along = { 0.0F, 2.0F, 0.0F }, .radius = 0.35F, .rings = 8 });
    const boost::shared_ptr<BRep> mesh = built(loops);
    const std::vector<Segments> joints{ { { .start = { -0.2F, -1.0F, 0.0F }, .end = { -0.2F, 1.0F, 0.0F } } },
        { { .start = { 0.2F, 0.3F, 0.0F }, .end = { 5.0F, 0.3F, 0.0F } } }, { { .start = { 0.2F, -0.3F, 0.0F }, .end = { 5.0F, -0.3F, 0.0F } } } };
    const weight::Weighed weighed = weigh(mesh.get(), joints, {});
    BOOST_CHECK(weighed.unweighed.empty());

    // each finger's own joint moves it, and the other's does not though it is about as near
    std::size_t checked = 0;
    for (Index vertex = 0; vertex < mesh->vertexCount(); vertex++) {
        const glm::vec3 place = mesh->vertex(vertex)->point();
        if (place.x > 1.0F) {
            BOOST_CHECK_EQUAL(weight::weightOf(*mesh, vertex, place.y > 0.0F ? 2 : 1), 0.0F);
            BOOST_CHECK_GT(weight::weightOf(*mesh, vertex, place.y > 0.0F ? 1 : 2), 0.9F);
            checked++;
        }
    }
    BOOST_CHECK_GT(checked, 400U);
}

BOOST_AUTO_TEST_CASE(automatic_pieces_test) {
    // an arm pushed into a body, a piece on its own with a joint, and a piece no joint is in
    Loops loops;
    addTube(&loops, { .start = { 0.0F, 0.0F, -2.0F }, .along = { 0.0F, 0.0F, 4.0F }, .radius = 0.6F, .rings = 10 });
    addTube(&loops, { .start = { 0.3F, 0.0F, 0.0F }, .along = { 2.7F, 0.0F, 0.0F }, .radius = 0.3F, .rings = 10 });
    addTube(&loops, { .start = { 0.0F, 3.0F, 0.0F }, .along = { 1.0F, 0.0F, 0.0F }, .radius = 0.3F, .rings = 2 });
    addTube(&loops, { .start = { 0.0F, -3.0F, 0.0F }, .along = { 1.0F, 0.0F, 0.0F }, .radius = 0.3F, .rings = 2 });
    const boost::shared_ptr<BRep> mesh = built(loops);
    const std::vector<Bones> joints = grouped(mesh.get(), { { { .start = { 0.0F, 0.0F, -2.0F }, .end = { 0.0F, 0.0F, 2.0F } } },
        { { .start = { 1.0F, 0.0F, 0.0F }, .end = { 3.0F, 0.0F, 0.0F } } }, { { .start = { 0.0F, 3.0F, 0.0F }, .end = { 1.0F, 3.0F, 0.0F } } },
        { { .start = { 5.0F, 5.0F, 5.0F }, .end = { 6.0F, 5.0F, 5.0F } } } });
    BOOST_REQUIRE(weight::set(*mesh, everyPoint(*mesh), 3, 0.25F, {}).value_or(false));
    const auto weighed = weight::automatic(*mesh, everyPoint(*mesh), joints, {}, {});
    BOOST_REQUIRE_EQUAL(refusal(weighed), "");

    // a point of the arm inside the body follows both joints, since the pieces are one inside
    const Index shoulder = vertexAt(*mesh, { 0.57F, 0.0F, 0.3F });
    BOOST_CHECK_GT(weight::weightOf(*mesh, shoulder, 0), 0.1F);
    BOOST_CHECK_GT(weight::weightOf(*mesh, shoulder, 1), 0.1F);
    BOOST_CHECK(holds(*mesh, vertexAt(*mesh, { 0.5F, 3.3F, 0.0F }), { { 2, 1.0F } }));

    // the joint outside is reported, and so is the piece no joint is in, which keeps its weights
    BOOST_CHECK(weighed->outside == std::vector<Index>{ 3 });
    BOOST_CHECK_EQUAL(weighed->unweighed.size(), 3U * SIDES);
    for (const Index point : weighed->unweighed) {
        BOOST_CHECK_LT(mesh->vertex(point)->point().y, -2.0F);
        BOOST_CHECK(holds(*mesh, point, { { 3, 0.25F } }));
    }
}

BOOST_AUTO_TEST_CASE(automatic_flat_test) {
    const std::vector<Segments> joints{ { { .start = { 0.0F, 0.5F, 0.0F }, .end = { 2.0F, 0.5F, 0.0F } } },
        { { .start = { 2.0F, 0.5F, 0.0F }, .end = { 4.0F, 0.5F, 0.0F } } } };
    const boost::shared_ptr<BRep> mesh = sheet(40, 10, 0.1F);
    BOOST_CHECK(weigh(mesh.get(), joints, {}).unweighed.empty());
    BOOST_CHECK_SMALL(missing(*mesh), 1.0e-5F);
    BOOST_CHECK_GT(weight::weightOf(*mesh, vertexAt(*mesh, { 1.0F, 1.0F, 0.0F }), 0), 0.9F);

    // the least distance keeps the weights from jumping where the joints meet
    BOOST_CHECK_LT(jump(*mesh, 0), 0.32F);
    const boost::shared_ptr<BRep> sudden = sheet(40, 10, 0.1F);
    static_cast<void>(weigh(sudden.get(), joints, { .least = 0.0001F }));
    BOOST_CHECK_GT(jump(*sudden, 0), 0.45F);

    // a joint beside the sheet's plane is not in the mesh
    const boost::shared_ptr<BRep> apart = sheet(4, 1, 1.0F);
    const weight::Weighed weighed = weigh(apart.get(), { { { .start = { 0.0F, 0.5F, 0.5F }, .end = { 4.0F, 0.5F, 0.5F } } } }, {});
    BOOST_CHECK(!weighed.changed);
    BOOST_CHECK(weighed.outside == std::vector<Index>{ 0 });
    BOOST_CHECK_EQUAL(weighed.unweighed.size(), apart->vertexCount());
}

BOOST_AUTO_TEST_CASE(automatic_shares_test) {
    // the first joint is a point at a distance of 1 from (3, 1), and the second one of 2
    const std::vector<Segments> joints{ { { .start = { 2.0F, 1.0F, 0.0F }, .end = { 2.0F, 1.0F, 0.0F } } },
        { { .start = { 5.0F, 1.0F, 0.0F }, .end = { 5.0F, 1.0F, 0.0F } }, { .start = { 7.0F, 0.0F, 0.0F }, .end = { 7.0F, 2.0F, 0.0F } } } };
    const boost::shared_ptr<BRep> mesh = sheet(8, 2, 1.0F);
    static_cast<void>(weigh(mesh.get(), joints, {}));
    const Index point = vertexAt(*mesh, { 3.0F, 1.0F, 0.0F });
    BOOST_CHECK_CLOSE(weight::weightOf(*mesh, point, 0), 16.0F / 17.0F, 0.01F);
    BOOST_CHECK_CLOSE(weight::weightOf(*mesh, point, 1), 1.0F / 17.0F, 0.1F);

    const boost::shared_ptr<BRep> gentle = sheet(8, 2, 1.0F);
    static_cast<void>(weigh(gentle.get(), joints, { .falloff = 1.0F }));
    BOOST_CHECK_CLOSE(weight::weightOf(*gentle, point, 0), 2.0F / 3.0F, 0.01F);

    // a joint is as near as the nearest of its bones, and one with too small a share is left out
    BOOST_CHECK(holds(*mesh, vertexAt(*mesh, { 7.0F, 2.0F, 0.0F }), { { 1, 1.0F } }));
}

BOOST_AUTO_TEST_CASE(automatic_not_manifold_test) {
    // a bar of four boxes with a wall inside between each two, so four faces meet at the wall's
    // edges, and a fin that stands on one edge of the bar's end. No half edge has a pair
    BRep walled;
    for (int ring = 0; ring <= 4; ring++) {
        for (const glm::vec3& corner : { glm::vec3(0.0F, 0.0F, 0.0F), glm::vec3(0.0F, 1.0F, 0.0F), glm::vec3(0.0F, 1.0F, 1.0F), glm::vec3(0.0F, 0.0F, 1.0F) }) {
            walled.addVertex(v3d::brep::Vertex(corner + glm::vec3(static_cast<float>(ring), 0.0F, 0.0F)));
        }
    }
    const Index tip = walled.addVertex(v3d::brep::Vertex(glm::vec3(4.0F, 0.0F, 2.0F)));
    walled.addVertex(v3d::brep::Vertex(glm::vec3(4.0F, 1.0F, 2.0F)));
    const auto face = [&walled](const std::vector<Index>& corners) {
        const auto first = static_cast<Index>(walled.edgeCount());
        const Index made = walled.addFace(v3d::brep::Face(glm::vec3(0.0F), first));
        for (std::size_t corner = 0; corner < corners.size(); corner++) {
            v3d::brep::HalfEdge edge(corners[corner]);
            edge.face(made);
            edge.next(first + static_cast<Index>((corner + 1) % corners.size()));
            walled.addEdge(edge);
        }
    };
    for (Index ring = 0; ring <= 4; ring++) {
        const Index base = ring * 4;
        if (ring < 4) {
            for (Index side = 0; side < 4; side++) {
                const Index after = (side + 1) % 4;
                face({ base + side, base + after, base + 4 + after, base + 4 + side });
            }
        }
        face(ring == 4 ? std::vector<Index>{ base + 3, base + 2, base + 1, base } : std::vector<Index>{ base, base + 1, base + 2, base + 3 });
    }
    face({ 19, 18, tip + 1, tip });
    BOOST_REQUIRE_EQUAL(refusal(walled.validate()), "");

    const std::vector<Segments> joints{ { { .start = { 0.0F, 0.5F, 0.5F }, .end = { 2.0F, 0.5F, 0.5F } } },
        { { .start = { 2.0F, 0.5F, 0.5F }, .end = { 4.0F, 0.5F, 0.5F } } } };
    const weight::Weighed weighed = weigh(&walled, joints, {});
    BOOST_CHECK(weighed.outside.empty());
    BOOST_CHECK(weighed.unweighed.empty());
    BOOST_CHECK_SMALL(missing(walled), 1.0e-5F);

    // the walls do not come between a point and its joints, so each end follows its own alike
    for (Index corner = 0; corner < 4; corner++) {
        BOOST_CHECK_CLOSE(weight::weightOf(walled, 8 + corner, 0), 0.5F, 5.0F);
        BOOST_CHECK_CLOSE(weight::weightOf(walled, 4 + corner, 0), 0.9F, 2.0F);
        BOOST_CHECK_CLOSE(weight::weightOf(walled, 12 + corner, 1), 0.9F, 2.0F);
    }
    BOOST_CHECK_GT(weight::weightOf(walled, tip, 1), 0.5F);
}

BOOST_AUTO_TEST_CASE(automatic_locked_test) {
    const boost::shared_ptr<BRep> mesh = sheet(8, 2, 1.0F);
    const Index point = vertexAt(*mesh, { 3.0F, 1.0F, 0.0F });
    const Index full = vertexAt(*mesh, { 4.0F, 1.0F, 0.0F });
    const Index beside = vertexAt(*mesh, { 4.0F, 2.0F, 0.0F });
    const std::vector<Bones> joints = grouped(mesh.get(), { { { .start = { 2.0F, 1.0F, 0.0F }, .end = { 2.0F, 1.0F, 0.0F } } },
        { { .start = { 5.0F, 1.0F, 0.0F }, .end = { 5.0F, 1.0F, 0.0F } } }, { { .start = { 3.0F, 1.0F, 0.0F }, .end = { 3.0F, 1.0F, 0.0F } } } });
    const Index other = weight::addGroup(*mesh, "other").value_or(0);
    BOOST_REQUIRE(weight::set(*mesh, { point }, 2, 0.5F, {}).value_or(false));
    BOOST_REQUIRE(weight::set(*mesh, { full }, 2, 1.0F, {}).value_or(false));
    BOOST_REQUIRE(weight::set(*mesh, { full }, 0, 0.5F, {}).value_or(false));
    BOOST_REQUIRE(weight::set(*mesh, { point, beside }, other, 0.75F, {}).value_or(false));

    // the locked joint keeps its weight, and the others share the rest. A group that is not a
    // joint's keeps its weight too
    const auto weighed = weight::automatic(*mesh, { point, full }, joints, {}, { 2 });
    BOOST_REQUIRE_EQUAL(refusal(weighed), "");
    BOOST_CHECK(holds(*mesh, point, { { 0, 8.0F / 17.0F }, { 1, 0.5F / 17.0F }, { 2, 0.5F }, { other, 0.75F } }));
    BOOST_CHECK(holds(*mesh, full, { { 2, 1.0F } }));
    BOOST_CHECK(weighed->unweighed.empty());
    BOOST_CHECK(holds(*mesh, beside, { { other, 0.75F } }));

    // the same call again gives the same weights
    const std::uint64_t changes = mesh->changes();
    const auto again = weight::automatic(*mesh, { point, full }, joints, {}, { 2 });
    BOOST_REQUIRE(again.has_value());
    BOOST_CHECK(!again->changed);
    BOOST_CHECK_EQUAL(mesh->changes(), changes);
}

BOOST_AUTO_TEST_CASE(automatic_refused_test) {
    const boost::shared_ptr<BRep> mesh = sheet(2, 1, 1.0F);
    const Segments bone{ { .start = { 0.0F, 0.5F, 0.0F }, .end = { 1.0F, 0.5F, 0.0F } } };
    const std::vector<Bones> joints = grouped(mesh.get(), { bone, bone });
    const std::uint64_t changes = mesh->changes();
    const auto refused = [&mesh](const std::vector<Index>& points, const std::vector<Bones>& given, const Spread& spread, const std::vector<Index>& locked) {
        return refusal(weight::automatic(*mesh, points, given, spread, locked));
    };
    constexpr float NEVER = std::numeric_limits<float>::quiet_NaN();
    BOOST_CHECK_EQUAL(refused({ 6 }, joints, {}, {}), "the mesh has no vertex 6");
    BOOST_CHECK_EQUAL(refused({ 0 }, joints, {}, { 2 }), "the mesh has no weight group 2");
    BOOST_CHECK_EQUAL(refused({ 0 }, { { .group = 2, .segments = bone } }, {}, {}), "the mesh has no weight group 2");
    BOOST_CHECK_EQUAL(refused({ 0 }, { joints[0], joints[0] }, {}, {}), "two joints have the weight group joint 0");
    BOOST_CHECK_EQUAL(refused({ 0 }, { { .group = 0, .segments = { { .start = { NEVER, 0.0F, 0.0F }, .end = {} } } } }, {}, {}),
        "a bone of the joint of weight group joint 0 has a place that is not finite");
    BOOST_CHECK_EQUAL(refused({ 0 }, {}, {}, {}), "there is no joint whose weight group can change");
    BOOST_CHECK_EQUAL(refused({ 0 }, joints, {}, { 0, 1 }), "there is no joint whose weight group can change");
    BOOST_CHECK_EQUAL(refused({ 0 }, joints, { .resolution = 0 }, {}), "the grid's resolution is 0: expected 1 to 256");
    BOOST_CHECK_EQUAL(refused({ 0 }, joints, { .resolution = 257 }, {}), "the grid's resolution is 257: expected 1 to 256");
    BOOST_CHECK_EQUAL(refused({ 0 }, joints, { .falloff = 0.0F }, {}), "the falloff is not a number above 0");
    BOOST_CHECK_EQUAL(refused({ 0 }, joints, { .least = NEVER }, {}), "the least distance is not a number above 0");
    BOOST_CHECK_EQUAL(mesh->changes(), changes);

    BRep loose;
    loose.addVertex(v3d::brep::Vertex(glm::vec3(0.0F)));
    const std::vector<Bones> lost = grouped(&loose, { bone });
    BOOST_CHECK_EQUAL(refusal(weight::automatic(loose, { 0 }, lost, {}, {})), "the mesh has no face to weigh points through");
}

/**
 * Two bones end to end along the middle of a sheet of 4 by 1.
 **/
std::vector<Segments> endToEnd() {
    return { { { .start = { 0.0F, 0.5F, 0.0F }, .end = { 2.0F, 0.5F, 0.0F } } }, { { .start = { 2.0F, 0.5F, 0.0F }, .end = { 4.0F, 0.5F, 0.0F } } } };
}

BOOST_AUTO_TEST_CASE(automatic_together_halves_test) {
    // a sheet cut in two where the joints meet. The second half is modelled at the origin, turned
    // on its side, and names its groups in the other order
    const boost::shared_ptr<BRep> whole = sheet(40, 10, 0.1F);
    static_cast<void>(weigh(whole.get(), endToEnd(), {}));
    const boost::shared_ptr<BRep> first = sheet(20, 10, 0.1F);
    const boost::shared_ptr<BRep> second = sheet(10, 20, 0.1F);
    static_cast<void>(grouped(first.get(), { {}, {} }));
    static_cast<void>(grouped(second.get(), { {}, {} }));
    const glm::mat4 placed = glm::rotate(glm::translate(glm::mat4(1.0F), glm::vec3(2.0F, 1.0F, 0.0F)), -glm::half_pi<float>(), glm::vec3(0.0F, 0.0F, 1.0F));
    const auto weighed = weight::automatic({ { .mesh = first.get(), .points = everyPoint(*first), .groups = { 0, 1 } },
        { .mesh = second.get(), .placed = placed, .points = everyPoint(*second), .groups = { 1, 0 } } }, endToEnd(), {});
    BOOST_REQUIRE_EQUAL(refusal(weighed), "");
    BOOST_REQUIRE_EQUAL(weighed->size(), 2U);
    for (const weight::Weighed& part : *weighed) {
        BOOST_CHECK(part.changed);
        BOOST_CHECK(part.outside.empty());
        BOOST_CHECK(part.unweighed.empty());
    }

    // each half has the weights of the whole sheet there. Rounding can carry a share past the limit
    // below which it is left out, so two weights can differ by that much
    float most = 0.0F;
    for (Index vertex = 0; vertex < first->vertexCount(); vertex++) {
        const Index same = vertexAt(*whole, first->vertex(vertex)->point());
        most = std::max(most, std::abs(weight::weightOf(*first, vertex, 0) - weight::weightOf(*whole, same, 0)));
        most = std::max(most, std::abs(weight::weightOf(*first, vertex, 1) - weight::weightOf(*whole, same, 1)));
    }
    for (Index vertex = 0; vertex < second->vertexCount(); vertex++) {
        const Index same = vertexAt(*whole, glm::vec3(placed * glm::vec4(second->vertex(vertex)->point(), 1.0F)));
        most = std::max(most, std::abs(weight::weightOf(*second, vertex, 1) - weight::weightOf(*whole, same, 0)));
        most = std::max(most, std::abs(weight::weightOf(*second, vertex, 0) - weight::weightOf(*whole, same, 1)));
    }
    BOOST_CHECK_SMALL(most, weight::SMALLEST_SHARE);

    // weighed alone, a half gets nothing from the joint of the other
    const boost::shared_ptr<BRep> alone = sheet(20, 10, 0.1F);
    static_cast<void>(weigh(alone.get(), { endToEnd()[0] }, {}));
    BOOST_CHECK_GT(weight::weightOf(*first, vertexAt(*first, { 2.0F, 0.0F, 0.0F }), 1), 0.4F);
    BOOST_CHECK(holds(*alone, vertexAt(*alone, { 2.0F, 0.0F, 0.0F }), { { 0, 1.0F } }));
}

BOOST_AUTO_TEST_CASE(automatic_together_alone_test) {
    // one mesh gets the same bytes from both functions
    Loops loops;
    addTube(&loops, { .start = glm::vec3(0.3F), .along = SLANT, .radius = 0.5F, .rings = 12 });
    const boost::shared_ptr<BRep> mesh = built(loops);
    const boost::shared_ptr<BRep> given = built(loops);
    static_cast<void>(weigh(mesh.get(), slanted(), {}));
    static_cast<void>(grouped(given.get(), { {}, {} }));
    BOOST_REQUIRE(weight::automatic({ { .mesh = given.get(), .points = everyPoint(*given), .groups = { 0, 1 } } }, slanted(), {}).has_value());
    const std::vector<weight::Influences>& lists = *mesh->attributes().values<weight::Influences>(Attributes::WEIGHTS);
    BOOST_CHECK((lists == *given->attributes().values<weight::Influences>(Attributes::WEIGHTS)));
}

BOOST_AUTO_TEST_CASE(automatic_together_apart_test) {
    // three sheets a unit apart, with a bone in each of the first two and one outside them all
    const boost::shared_ptr<BRep> first = sheet(4, 2, 0.5F);
    const boost::shared_ptr<BRep> second = sheet(4, 2, 0.5F);
    const boost::shared_ptr<BRep> third = sheet(4, 2, 0.5F);
    for (const boost::shared_ptr<BRep>& mesh : { first, second, third }) {
        static_cast<void>(grouped(mesh.get(), { {}, {}, {} }));
    }
    BOOST_REQUIRE(weight::set(*third, { 0 }, 1, 0.25F, {}).value_or(false));
    const auto beside = [](float x) { return glm::translate(glm::mat4(1.0F), glm::vec3(x, 0.0F, 0.0F)); };
    const auto bone = [](float x, float z) { return Segments{ { .start = { x + 0.5F, 0.5F, z }, .end = { x + 1.5F, 0.5F, z } } }; };
    const std::vector<weight::Part> parts{ { .mesh = first.get(), .points = everyPoint(*first), .groups = { 0, 1, 2 } },
        { .mesh = second.get(), .placed = beside(3.0F), .points = everyPoint(*second), .groups = { 0, 1, std::nullopt } },
        { .mesh = third.get(), .placed = beside(6.0F), .points = { 0, 1 }, .groups = { 0, 1, 2 } } };
    const auto weighed = weight::automatic(parts, { bone(0.0F, 0.0F), bone(3.0F, 0.0F), bone(0.0F, 5.0F) }, {});
    BOOST_REQUIRE_EQUAL(refusal(weighed), "");
    for (const Index vertex : everyPoint(*first)) {
        BOOST_CHECK(holds(*first, vertex, { { 0, 1.0F } }));
        BOOST_CHECK(holds(*second, vertex, { { 1, 1.0F } }));
    }
    BOOST_CHECK(weighed->at(0).outside == std::vector<Index>{ 2 });
    BOOST_CHECK(weighed->at(1).outside.empty());
    BOOST_CHECK(weighed->at(2).unweighed == (std::vector<Index>{ 0, 1 }));
    BOOST_CHECK(!weighed->at(2).changed);
    BOOST_CHECK(holds(*third, 0, { { 1, 0.25F } }));
}

BOOST_AUTO_TEST_CASE(automatic_together_joined_test) {
    // a sheet between two others joins them, though no point of it is weighed and it has no group
    const boost::shared_ptr<BRep> first = sheet(2, 2, 0.5F);
    const boost::shared_ptr<BRep> between = sheet(2, 2, 0.5F);
    const boost::shared_ptr<BRep> last = sheet(2, 2, 0.5F);
    static_cast<void>(grouped(first.get(), { {}, {} }));
    static_cast<void>(grouped(last.get(), { {}, {} }));
    BOOST_REQUIRE(weight::set(*last, everyPoint(*last), 1, 0.25F, {}).value_or(false));
    const auto beside = [](float x) { return glm::translate(glm::mat4(1.0F), glm::vec3(x, 0.0F, 0.0F)); };
    const std::vector<Segments> joints{ { { .start = { 0.0F, 0.5F, 0.0F }, .end = { 0.5F, 0.5F, 0.0F } } }, { { .start = { 0.5F, 0.5F, 0.0F }, .end = { 1.0F, 0.5F, 0.0F } } } };
    const auto weighed = weight::automatic({ { .mesh = first.get(), .points = everyPoint(*first), .groups = { 0, 1 } },
        { .mesh = between.get(), .placed = beside(1.0F), .groups = { std::nullopt, std::nullopt } },
        { .mesh = last.get(), .placed = beside(2.0F), .points = everyPoint(*last), .groups = { 0, 1 }, .locked = { 1 } } }, joints, {});
    BOOST_REQUIRE_EQUAL(refusal(weighed), "");
    BOOST_CHECK(weighed->at(2).unweighed.empty());
    BOOST_CHECK(!weighed->at(1).changed);
    BOOST_CHECK(between->attributes().values<weight::Influences>(Attributes::WEIGHTS) == nullptr);

    // a group locked in one mesh is free in another
    BOOST_CHECK(holds(*last, vertexAt(*last, { 1.0F, 0.5F, 0.0F }), { { 0, 0.75F }, { 1, 0.25F } }));
    BOOST_CHECK_GT(weight::weightOf(*first, vertexAt(*first, { 1.0F, 0.5F, 0.0F }), 1), 0.9F);
}

BOOST_AUTO_TEST_CASE(automatic_together_mirrored_test) {
    // two closed tubes that overlap, one of them placed by a mirror. The bone is in the overlap
    // and touches neither tube's faces, so it is in the meshes only where they have an inside
    Loops loops;
    addTube(&loops, { .start = { -1.0F, 0.0F, 0.0F }, .along = { 4.0F, 0.0F, 0.0F }, .radius = 1.0F, .rings = 4 });
    const boost::shared_ptr<BRep> first = built(loops);
    const boost::shared_ptr<BRep> second = built(loops);
    static_cast<void>(grouped(first.get(), { {} }));
    static_cast<void>(grouped(second.get(), { {} }));
    const auto weighed = weight::automatic({ { .mesh = first.get(), .points = everyPoint(*first), .groups = { 0 } },
        { .mesh = second.get(), .placed = glm::scale(glm::mat4(1.0F), glm::vec3(-1.0F, 1.0F, 1.0F)), .points = everyPoint(*second), .groups = { 0 } } },
        { { { .start = { -0.3F, 0.0F, 0.0F }, .end = { 0.3F, 0.0F, 0.0F } } } }, { .resolution = 40 });
    BOOST_REQUIRE_EQUAL(refusal(weighed), "");
    for (const weight::Weighed& part : *weighed) {
        BOOST_CHECK(part.outside.empty());
        BOOST_CHECK(part.unweighed.empty());
    }
}

BOOST_AUTO_TEST_CASE(automatic_together_refused_test) {
    const boost::shared_ptr<BRep> first = sheet(2, 1, 1.0F);
    const boost::shared_ptr<BRep> second = sheet(2, 1, 1.0F);
    const Segments bone{ { .start = { 0.0F, 0.5F, 0.0F }, .end = { 1.0F, 0.5F, 0.0F } } };
    static_cast<void>(grouped(first.get(), { {}, {} }));
    static_cast<void>(grouped(second.get(), { {}, {} }));
    const std::uint64_t changes = first->changes();
    const weight::Part good{ .mesh = first.get(), .points = { 0 }, .groups = { 0, 1 } };
    const auto refused = [&](const weight::Part& other, const std::vector<Segments>& joints) { return refusal(weight::automatic({ good, other }, joints, {})); };
    const std::vector<Segments> joints{ bone, bone };
    BOOST_CHECK_EQUAL(refusal(weight::automatic({}, joints, {})), "there is no mesh to weigh");
    BOOST_CHECK_EQUAL(refused(good, joints), "mesh 1: the mesh is given twice");
    BOOST_CHECK_EQUAL(refused({ .mesh = second.get(), .points = { 6 }, .groups = { 0, 1 } }, joints), "mesh 1: the mesh has no vertex 6");
    BOOST_CHECK_EQUAL(refused({ .mesh = second.get(), .groups = { 0 } }, joints), "mesh 1: there are 1 weight groups for 2 joints");
    BOOST_CHECK_EQUAL(refused({ .mesh = second.get(), .groups = { 0, 2 } }, joints), "mesh 1: the mesh has no weight group 2");
    BOOST_CHECK_EQUAL(refused({ .mesh = second.get(), .groups = { 1, 1 } }, joints), "mesh 1: two joints have the weight group joint 1");
    BOOST_CHECK_EQUAL(refused({ .mesh = second.get(), .points = { 0 }, .groups = { 0, std::nullopt }, .locked = { 0 } }, joints),
        "mesh 1: there is no joint whose weight group can change");
    const Segments lost{ { .start = { std::numeric_limits<float>::infinity(), 0.0F, 0.0F }, .end = {} } };
    BOOST_CHECK_EQUAL(refused({ .mesh = second.get(), .groups = { 0, 1 } }, { bone, lost }),
        "a bone of the joint of weight group joint 1 has a place that is not finite");
    BOOST_CHECK_EQUAL(first->changes(), changes);
}

};  // namespace
