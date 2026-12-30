/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/build/Options.h>
#include <api/brep/build/Builder.h>
#include <api/brep/build/Built.h>
#include <api/brep/Face.h>
#include <api/brep/HalfEdge.h>
#include <api/brep/Index.h>
#include <api/brep/Layer.h>
#include <api/brep/build/Polygons.h>
#include <api/brep/Topology.h>
#include <api/brep/Triangulation.h>
#include <api/brep/Vertex.h>
#include <api/type/Failure.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <limits>
#include <string>
#include <variant>
#include <vector>

#include <boost/test/unit_test.hpp>

#include <glm/geometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace {

using v3d::brep::build::Options;
using v3d::brep::build::Built;
using v3d::brep::build::Polygons;
using v3d::brep::build::Winding;

/**
 * The reason a check gave, or nothing when it passed.
 **/
std::string reason(const std::expected<void, v3d::type::Failure>& checked) {
    return checked ? std::string() : checked.error().reason;
}

/**
 * The mesh a build made, after requiring that it made one.
 **/
Built made(const std::expected<Built, v3d::type::Failure>& built) {
    BOOST_REQUIRE_MESSAGE(built.has_value(), (built ? std::string() : built.error().reason));
    return built.value_or(Built{});
}

/**
 * Why a build refused its input, or nothing when it did not.
 **/
std::string refusal(const std::expected<Built, v3d::type::Failure>& built) {
    return built ? std::string() : built.error().reason;
}

/**
 * Add a face whose corners each have a point of their own, as a file that splits its vertices
 * holds them.
 **/
void addFace(Polygons* polygons, const std::vector<glm::vec3>& corners) {
    polygons->counts.push_back(static_cast<std::uint32_t>(corners.size()));
    for (const glm::vec3& corner : corners) {
        polygons->indices.push_back(static_cast<std::uint32_t>(polygons->points.size()));
        polygons->points.push_back(corner);
    }
}

/**
 * The six faces of a unit cube centred on the origin, each counter-clockwise seen from outside,
 * either whole or each cut into two triangles across its diagonal.
 **/
Polygons cube(bool triangles) {
    const std::array<std::array<glm::vec3, 3>, 6> sides{ {
        // the normal, and two directions along the face whose cross product is the normal
        { glm::vec3(1, 0, 0), glm::vec3(0, 1, 0), glm::vec3(0, 0, 1) },
        { glm::vec3(-1, 0, 0), glm::vec3(0, 0, 1), glm::vec3(0, 1, 0) },
        { glm::vec3(0, 1, 0), glm::vec3(0, 0, 1), glm::vec3(1, 0, 0) },
        { glm::vec3(0, -1, 0), glm::vec3(1, 0, 0), glm::vec3(0, 0, 1) },
        { glm::vec3(0, 0, 1), glm::vec3(1, 0, 0), glm::vec3(0, 1, 0) },
        { glm::vec3(0, 0, -1), glm::vec3(0, 1, 0), glm::vec3(1, 0, 0) },
    } };
    Polygons polygons;
    for (const std::array<glm::vec3, 3>& side : sides) {
        const glm::vec3 centre = side[0] * 0.5F;
        const glm::vec3 u = side[1] * 0.5F;
        const glm::vec3 v = side[2] * 0.5F;
        const std::array<glm::vec3, 4> quad{ centre - u - v, centre + u - v, centre + u + v, centre - u + v };
        if (triangles) {
            addFace(&polygons, { quad[0], quad[1], quad[2] });
            addFace(&polygons, { quad[0], quad[2], quad[3] });
        } else {
            addFace(&polygons, { quad[0], quad[1], quad[2], quad[3] });
        }
    }
    return polygons;
}

/**
 * A flat grid of unit squares in the xy plane, counter-clockwise seen from +z, sharing their
 * points, either as quads or each cut into two triangles.
 **/
Polygons grid(unsigned int across, bool triangles) {
    Polygons polygons;
    for (unsigned int y = 0; y <= across; y++) {
        for (unsigned int x = 0; x <= across; x++) {
            polygons.points.push_back(glm::vec3(static_cast<float>(x), static_cast<float>(y), 0.0F));
        }
    }
    const auto at = [across](unsigned int x, unsigned int y) { return (y * (across + 1)) + x; };
    for (unsigned int y = 0; y < across; y++) {
        for (unsigned int x = 0; x < across; x++) {
            const std::array<std::uint32_t, 4> quad{ at(x, y), at(x + 1, y), at(x + 1, y + 1), at(x, y + 1) };
            if (triangles) {
                polygons.counts.insert(polygons.counts.end(), { 3, 3 });
                polygons.indices.insert(polygons.indices.end(), { quad[0], quad[1], quad[2], quad[0], quad[2], quad[3] });
            } else {
                polygons.counts.push_back(4);
                polygons.indices.insert(polygons.indices.end(), quad.begin(), quad.end());
            }
        }
    }
    return polygons;
}

Options counterClockwise(bool join) {
    Options options;
    options.winding = Winding::CounterClockwise;
    options.joinTriangles = join;
    return options;
}

/**
 * Whether every face of a closed mesh around the origin faces away from it, and every half
 * edge has a pair.
 **/
void checkClosedOutward(const v3d::brep::BRep& mesh) {
    BOOST_CHECK_EQUAL(reason(mesh.validateStrict()), "");
    for (v3d::brep::Index edge = 0; edge < mesh.edgeCount(); edge++) {
        BOOST_CHECK(mesh.edge(edge)->pair() != v3d::brep::INVALID_ID);
    }
    for (v3d::brep::Index face = 0; face < mesh.faceCount(); face++) {
        BOOST_CHECK_GT(glm::dot(mesh.face(face)->normal(), v3d::brep::center(mesh, face)), 0.0F);
    }
}

BOOST_AUTO_TEST_CASE(builder_cube_in_triangles_builds_six_quads_test) {
    const Built built = made(v3d::brep::build::mesh(cube(true), counterClockwise(true)));
    BOOST_CHECK_EQUAL(built.mesh->faceCount(), 6U);
    BOOST_CHECK_EQUAL(built.mesh->vertexCount(), 8U);
    BOOST_CHECK_EQUAL(built.mesh->edgeCount(), 24U);
    for (v3d::brep::Index face = 0; face < built.mesh->faceCount(); face++) {
        BOOST_CHECK_EQUAL(v3d::brep::faceLoop(*built.mesh, face).size(), 4U);
    }
    checkClosedOutward(*built.mesh);
}

BOOST_AUTO_TEST_CASE(builder_keeps_triangles_unless_asked_to_join_test) {
    const Built built = made(v3d::brep::build::mesh(cube(true), counterClockwise(false)));
    BOOST_CHECK_EQUAL(built.mesh->faceCount(), 12U);
    BOOST_CHECK_EQUAL(built.mesh->vertexCount(), 8U);
    checkClosedOutward(*built.mesh);
}

BOOST_AUTO_TEST_CASE(builder_takes_either_winding_test) {
    // the same cube with every face's corners reversed runs clockwise seen from outside
    Polygons clockwise = cube(false);
    for (std::size_t face = 0; face < clockwise.counts.size(); face++) {
        std::reverse(clockwise.indices.begin() + static_cast<std::ptrdiff_t>(face * 4),
            clockwise.indices.begin() + static_cast<std::ptrdiff_t>((face * 4) + 4));
    }

    const Built fromCounter = made(v3d::brep::build::mesh(cube(false), counterClockwise(false)));
    const Built fromClockwise = made(v3d::brep::build::mesh(clockwise, Options()));
    checkClosedOutward(*fromCounter.mesh);
    checkClosedOutward(*fromClockwise.mesh);
}

BOOST_AUTO_TEST_CASE(builder_joins_a_grid_into_its_squares_test) {
    // every square's diagonal joins its two triangles, and no side joins two squares
    const Built built = made(v3d::brep::build::mesh(grid(3, true), counterClockwise(true)));
    BOOST_CHECK_EQUAL(built.mesh->faceCount(), 9U);
    BOOST_CHECK_EQUAL(built.mesh->vertexCount(), 16U);
    BOOST_CHECK_EQUAL(reason(built.mesh->validateStrict()), "");
    for (v3d::brep::Index face = 0; face < built.mesh->faceCount(); face++) {
        BOOST_CHECK_EQUAL(v3d::brep::faceLoop(*built.mesh, face).size(), 4U);
        BOOST_CHECK_CLOSE(built.mesh->face(face)->normal().z, 1.0F, 0.001F);
    }
}

BOOST_AUTO_TEST_CASE(builder_joins_only_within_the_angle_test) {
    // two triangles on the diagonal from the origin to (1, 1, 0), folded square to each other
    Polygons folded;
    addFace(&folded, { glm::vec3(0, 0, 0), glm::vec3(1, 0, 0), glm::vec3(1, 1, 0) });
    addFace(&folded, { glm::vec3(0, 0, 0), glm::vec3(1, 1, 0), glm::vec3(0.5F, 0.5F, 0.7071F) });

    const Built kept = made(v3d::brep::build::mesh(folded, counterClockwise(true)));
    Options wide = counterClockwise(true);
    wide.joinAngle = 2.0F;
    const Built joined = made(v3d::brep::build::mesh(folded, wide));
    BOOST_CHECK_EQUAL(kept.mesh->faceCount(), 2U);
    BOOST_CHECK_EQUAL(joined.mesh->faceCount(), 1U);
}

BOOST_AUTO_TEST_CASE(builder_refuses_three_faces_on_one_edge_test) {
    // the first two would join across the edge from start to end, which the third also runs along
    const glm::vec3 start(0, 0, 0);
    const glm::vec3 end(1, 0, 0);
    Polygons fin;
    addFace(&fin, { start, end, glm::vec3(0.5F, 0.4F, 0) });
    addFace(&fin, { end, start, glm::vec3(0.5F, -0.4F, 0) });
    addFace(&fin, { start, end, glm::vec3(0.5F, 0, 0.4F) });

    for (const bool join : { false, true }) {
        const auto built = v3d::brep::build::mesh(fin, counterClockwise(join));
        BOOST_CHECK(!built.has_value());
        BOOST_CHECK_NE(refusal(built).find("more than two faces"), std::string::npos);
    }
}

BOOST_AUTO_TEST_CASE(builder_refuses_faces_wound_against_each_other_test) {
    const glm::vec3 start(0, 0, 0);
    const glm::vec3 end(1, 0, 0);
    Polygons flipped;
    addFace(&flipped, { start, end, glm::vec3(0.5F, 1, 0) });
    addFace(&flipped, { start, end, glm::vec3(0.5F, -1, 0) });

    const auto built = v3d::brep::build::mesh(flipped, counterClockwise(false));
    BOOST_CHECK(!built.has_value());
    BOOST_CHECK(!refusal(built).empty());
}

BOOST_AUTO_TEST_CASE(builder_refuses_malformed_input_test) {
    Polygons counts = cube(false);
    counts.counts.back() = 5;
    Polygons index = cube(false);
    index.indices.back() = static_cast<std::uint32_t>(index.points.size());
    Polygons infinite = cube(false);
    infinite.points[3].y = std::numeric_limits<float>::infinity();
    Polygons twice;
    twice.points = { glm::vec3(0, 0, 0), glm::vec3(1, 0, 0), glm::vec3(1, 1, 0), glm::vec3(0, 1, 0) };
    twice.counts = { 4 };
    twice.indices = { 0, 1, 0, 3 };

    for (const Polygons& polygons : { counts, index, infinite, twice }) {
        const auto built = v3d::brep::build::mesh(polygons, counterClockwise(false));
        BOOST_CHECK(!built.has_value());
        BOOST_CHECK(!refusal(built).empty());
    }
}

BOOST_AUTO_TEST_CASE(builder_refusal_reaches_the_caller_with_its_reason_test) {
    Polygons infinite = cube(false);
    infinite.points[3].y = std::numeric_limits<float>::infinity();

    const std::expected<Built, v3d::type::Failure> built = v3d::brep::build::mesh(infinite, counterClockwise(false));
    BOOST_REQUIRE(!built.has_value());
    BOOST_CHECK_EQUAL(built.error().reason, "point 3 is not finite");
}

BOOST_AUTO_TEST_CASE(builder_welds_points_and_skips_collapsed_faces_test) {
    Polygons polygons;
    // -0 and 0 are one position
    addFace(&polygons, { glm::vec3(-0.0F, 0, 0), glm::vec3(1, 0, 0), glm::vec3(0, 1, 0) });
    addFace(&polygons, { glm::vec3(0, 0, 0), glm::vec3(0, 1, 0), glm::vec3(-1, 0, 0) });
    // a triangle collapsed to a line
    addFace(&polygons, { glm::vec3(1, 0, 0), glm::vec3(1, 0, 0), glm::vec3(0, 1, 0) });

    const Built built = made(v3d::brep::build::mesh(polygons, counterClockwise(false)));
    BOOST_CHECK_EQUAL(built.mesh->faceCount(), 2U);
    BOOST_CHECK_EQUAL(built.mesh->vertexCount(), 4U);
    BOOST_CHECK_EQUAL(built.skipped, 1U);
}

/**
 * Without welding, two points at one position are two vertices, and each vertex has the number of
 * its point, though no face uses one of them.
 **/
BOOST_AUTO_TEST_CASE(builder_keeps_every_point_apart_test) {
    Polygons polygons;
    polygons.points = { glm::vec3(5, 5, 0), glm::vec3(1, 0, 0), glm::vec3(0, 1, 0), glm::vec3(0, 0, 0), glm::vec3(1, 0, 0), glm::vec3(0, 1, 0), glm::vec3(1, 1, 0) };
    polygons.counts = { 3, 3 };
    polygons.indices = { 3, 1, 2, 5, 4, 6 };
    const Built built = made(v3d::brep::build::mesh(polygons, { .winding = Winding::CounterClockwise, .weld = false }));
    BOOST_REQUIRE_EQUAL(built.mesh->vertexCount(), polygons.points.size());
    BOOST_REQUIRE_EQUAL(built.vertices.size(), polygons.points.size());
    for (v3d::brep::Index point = 0; point < polygons.points.size(); point++) {
        BOOST_CHECK_EQUAL(built.vertices[point], point);
        BOOST_CHECK(built.mesh->vertex(point)->point() == polygons.points[point]);
    }
    BOOST_CHECK(built.mesh->validateStrict().has_value());
    // the two faces lie along each other and share no edge
    BOOST_CHECK_EQUAL(built.mesh->fullEdgeCount(), 6U);
    BOOST_CHECK_EQUAL(made(v3d::brep::build::mesh(polygons, counterClockwise(false))).mesh->fullEdgeCount(), 5U);
}

BOOST_AUTO_TEST_CASE(builder_builds_a_large_mesh_quickly_test) {
    // 80,000 triangles, which build in under two seconds in a debug build. Pairing each half
    // edge by searching the others would take minutes
    const Polygons triangles = grid(200, true);

    const auto start = std::chrono::steady_clock::now();
    const Built built = made(v3d::brep::build::mesh(triangles, counterClockwise(true)));
    const auto elapsed = std::chrono::steady_clock::now() - start;
    BOOST_CHECK_EQUAL(built.mesh->faceCount(), 40000U);
    BOOST_CHECK_EQUAL(built.mesh->vertexCount(), 201U * 201U);
    BOOST_CHECK_LT(std::chrono::duration_cast<std::chrono::seconds>(elapsed).count(), 20);
}

/**
 * A cube whose every corner carries where it is and which way its face looks, as two corner
 * attributes, so a test can tell which input corner a half edge took its values from.
 **/
Polygons tagged(bool triangles) {
    Polygons polygons = cube(triangles);
    std::vector<glm::vec3> where;
    std::vector<glm::vec3> facing;
    std::size_t next = 0;
    for (const std::uint32_t count : polygons.counts) {
        std::vector<glm::vec3> corners;
        corners.reserve(count);
        for (std::uint32_t corner = 0; corner < count; corner++) {
            corners.push_back(polygons.points[polygons.indices[next + corner]]);
        }
        const glm::vec3 normal = glm::normalize(glm::cross(corners[1] - corners[0], corners[2] - corners[0]));
        for (const glm::vec3& corner : corners) {
            where.push_back(corner);
            facing.push_back(normal);
        }
        next += count;
    }
    polygons.corners.push_back({ .name = "where", .domain = v3d::brep::Domain::Corner, .type = v3d::brep::Type::Float3, .values = where });
    polygons.corners.push_back({ .name = "facing", .domain = v3d::brep::Domain::Corner, .type = v3d::brep::Type::Float3, .values = facing });
    return polygons;
}

BOOST_AUTO_TEST_CASE(builder_keeps_each_corners_values_test) {
    // every input corner has a point of its own, which welding joins, and the faces are reversed
    // and joined from triangles. Each half edge still carries the values of the corner it ends at
    for (const bool triangles : { false, true }) {
        const Built built = made(v3d::brep::build::mesh(tagged(triangles), counterClockwise(triangles)));
        const v3d::brep::BRep& mesh = *built.mesh;
        BOOST_CHECK_EQUAL(mesh.vertexCount(), 8U);
        BOOST_CHECK_EQUAL(mesh.faceCount(), 6U);
        BOOST_CHECK_EQUAL(reason(mesh.validateStrict()), "");
        const std::vector<glm::vec3>* where = mesh.attributes().values<glm::vec3>("where");
        const std::vector<glm::vec3>* facing = mesh.attributes().values<glm::vec3>("facing");
        BOOST_REQUIRE(where != nullptr && facing != nullptr);
        BOOST_REQUIRE_EQUAL(where->size(), mesh.edgeCount());
        for (v3d::brep::Index half = 0; half < mesh.edgeCount(); half++) {
            const v3d::brep::HalfEdge* edge = mesh.edge(half);
            BOOST_CHECK(((*where)[half] == mesh.vertex(edge->vertex())->point()));
            BOOST_CHECK_SMALL(glm::distance((*facing)[half], mesh.face(edge->face())->normal()), 0.0001F);
        }
    }
}

BOOST_AUTO_TEST_CASE(builder_refuses_corner_values_that_do_not_fit_test) {
    Polygons few = cube(false);
    few.corners.push_back({ .name = "uv", .domain = v3d::brep::Domain::Corner, .type = v3d::brep::Type::Uv,
        .values = std::vector<glm::vec2>(3, glm::vec2(0.0F)) });
    BOOST_CHECK_EQUAL(refusal(v3d::brep::build::mesh(few, Options())), "attribute uv has 3 values for 24 corners");

    Polygons onPoints = cube(false);
    onPoints.corners.push_back({ .name = "uv", .domain = v3d::brep::Domain::Point, .type = v3d::brep::Type::Uv,
        .values = std::vector<glm::vec2>(24, glm::vec2(0.0F)) });
    BOOST_CHECK_EQUAL(refusal(v3d::brep::build::mesh(onPoints, Options())), "attribute uv is given for the corners and is not on the corner domain");

    Polygons mistyped = cube(false);
    mistyped.corners.push_back({ .name = "uv", .domain = v3d::brep::Domain::Corner, .type = v3d::brep::Type::Uv,
        .values = std::vector<float>(24, 0.0F) });
    BOOST_CHECK_EQUAL(refusal(v3d::brep::build::mesh(mistyped, Options())), "attribute uv holds values of another type");
}

BOOST_AUTO_TEST_CASE(builder_refuses_normals_that_do_not_fit_test) {
    Polygons few = cube(false);
    few.normals.assign(3, glm::vec3(0.0F, 1.0F, 0.0F));
    BOOST_CHECK_EQUAL(refusal(v3d::brep::build::mesh(few, Options())), "there are 3 normals for 24 corners");
}

BOOST_AUTO_TEST_CASE(builder_lights_each_corner_by_its_normal_test) {
    // a cube of triangles whose normals point out through its vertices joins into six smooth
    // quads, each corner lit as the file lights it
    Polygons round = cube(true);
    for (const std::uint32_t index : round.indices) {
        round.normals.push_back(glm::normalize(round.points[index]));
    }
    const Built built = made(v3d::brep::build::mesh(round, counterClockwise(true)));
    const v3d::brep::BRep& mesh = *built.mesh;
    BOOST_CHECK_EQUAL(mesh.faceCount(), 6U);
    const std::vector<bool>* flat = mesh.attributes().values<bool>(v3d::brep::Attributes::FLAT);
    BOOST_REQUIRE(flat != nullptr);
    BOOST_CHECK(std::find(flat->begin(), flat->end(), true) == flat->end());
    const std::vector<glm::vec3> lit = v3d::brep::cornerNormals(mesh);
    for (v3d::brep::Index half = 0; half < mesh.edgeCount(); half++) {
        BOOST_CHECK_SMALL(glm::distance(lit[half], glm::normalize(mesh.vertex(mesh.edge(half)->vertex())->point())), 0.0001F);
    }

    // without normals every face is flat
    BOOST_CHECK(made(v3d::brep::build::mesh(cube(true), counterClockwise(true))).mesh->attributes().find(v3d::brep::Attributes::FLAT) == nullptr);
}

BOOST_AUTO_TEST_CASE(builder_joins_only_triangles_whose_corners_agree_test) {
    // one square in two triangles, the first running 0, 1, 2 and the second 0, 2, 3. Corners 0
    // and 3 are at one end of the diagonal, and 2 and 4 at the other
    const auto faces = [](const Polygons& polygons) {
        return made(v3d::brep::build::mesh(polygons, counterClockwise(true))).mesh->faceCount();
    };
    Polygons agreeing = grid(1, true);
    agreeing.corners.push_back({ .name = "uv", .domain = v3d::brep::Domain::Corner, .type = v3d::brep::Type::Uv,
        .values = std::vector<glm::vec2>{ { 0, 0 }, { 1, 0 }, { 1, 1 }, { 0, 0 }, { 1, 1 }, { 0, 1 } } });
    agreeing.normals.assign(6, glm::vec3(0.0F, 0.0F, 1.0F));
    BOOST_CHECK_EQUAL(faces(agreeing), 1U);

    Polygons seam = agreeing;
    std::get<std::vector<glm::vec2>>(seam.corners[0].values)[3] = glm::vec2(0.5F, 0.0F);
    BOOST_CHECK_EQUAL(faces(seam), 2U);

    Polygons bent = agreeing;
    bent.normals[4] = glm::normalize(glm::vec3(0.0F, 0.5F, 1.0F));
    BOOST_CHECK_EQUAL(faces(bent), 2U);

    // a difference too small to see is the same normal
    Polygons close = agreeing;
    close.normals[4] = glm::normalize(glm::vec3(0.0F, 0.001F, 1.0F));
    BOOST_CHECK_EQUAL(faces(close), 1U);
}

BOOST_AUTO_TEST_CASE(builder_says_which_vertex_each_point_became_test) {
    // each face of the cube has points of its own, which weld into eight vertices, and a point
    // no face names becomes none
    Polygons polygons = cube(false);
    polygons.points.push_back(glm::vec3(5.0F));
    const Built built = made(v3d::brep::build::mesh(polygons, counterClockwise(false)));
    BOOST_REQUIRE_EQUAL(built.vertices.size(), polygons.points.size());
    for (std::size_t point = 0; point + 1 < polygons.points.size(); point++) {
        BOOST_REQUIRE_LT(built.vertices[point], built.mesh->vertexCount());
        BOOST_CHECK(built.mesh->vertex(built.vertices[point])->point() == polygons.points[point]);
    }
    BOOST_CHECK_EQUAL(built.vertices.back(), v3d::brep::INVALID_ID);
}

};  // namespace
