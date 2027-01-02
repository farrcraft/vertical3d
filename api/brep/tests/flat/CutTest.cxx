/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/brep/flat/Cut.h>

#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/Topology.h>
#include <api/brep/build/Builder.h>
#include <api/brep/build/Built.h>
#include <api/brep/build/Options.h>
#include <api/brep/build/Polygons.h>
#include <api/brep/flat/Shape.h>
#include <api/type/Failure.h>
#include <api/type/Random.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <iterator>
#include <limits>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include <boost/test/unit_test.hpp>
#include <glm/geometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace {

using v3d::brep::Index;
using v3d::brep::flat::Cut;
using v3d::brep::flat::Shape;

using Side = std::pair<Index, Index>;

/** A square with a corner at 0, and its other corners up to a size. **/
std::vector<glm::vec2> square(float size) {
    return {{0.0F, 0.0F}, {size, 0.0F}, {size, size}, {0.0F, size}};
}

/** A square of a size with its lowest corner at a place. **/
std::vector<glm::vec2> squareAt(const glm::vec2& corner, float size) {
    std::vector<glm::vec2> points = square(size);
    for (glm::vec2& point : points) {
        point += corner;
    }
    return points;
}

/**
 * Twice the area of the triangle three points make, positive when it winds from x toward y. It is
 * exact for whole numbers.
 **/
double turn(const glm::dvec2& first, const glm::dvec2& second, const glm::dvec2& third) {
    return ((second.x - first.x) * (third.y - first.y)) - ((second.y - first.y) * (third.x - first.x));
}

double turn(const std::vector<glm::vec2>& points, const std::array<Index, 3>& triangle) {
    return turn(points[triangle[0]], points[triangle[1]], points[triangle[2]]);
}

/** Every side of the triangles, as it runs in the one that has it. **/
std::set<Side> sidesOf(const Cut& cut) {
    std::set<Side> sides;
    for (const std::array<Index, 3>& triangle : cut.triangles) {
        for (std::size_t side = 0; side < 3; ++side) {
            sides.emplace(triangle[side], triangle[(side + 1) % 3]);
        }
    }
    return sides;
}

bool hasSide(const Cut& cut, Index from, Index to) {
    const std::set<Side> sides = sidesOf(cut);
    return sides.contains({from, to}) || sides.contains({to, from});
}

double area(const Cut& cut) {
    double sum = 0.0;
    for (const std::array<Index, 3>& triangle : cut.triangles) {
        sum += turn(cut.points, triangle) / 2.0;
    }
    return sum;
}

/** How long a set of sides is together. **/
double length(const std::vector<glm::vec2>& points, const std::vector<std::array<Index, 2>>& sides) {
    double sum = 0.0;
    for (const std::array<Index, 2>& side : sides) {
        sum += glm::distance(glm::dvec2(points[side[0]]), glm::dvec2(points[side[1]]));
    }
    return sum;
}

/**
 * Check what is true of every cut. The shape's points are first. Each triangle has an area and
 * winds from x toward y, and no two are on one side of an edge. The open sides are as long as the
 * outlines, and each fixed edge is a side.
 **/
void checkWhole(const Shape& shape, const Cut& cut) {
    BOOST_REQUIRE(cut.points.size() >= shape.points.size());
    BOOST_TEST(std::equal(shape.points.begin(), shape.points.end(), cut.points.begin()));
    for (const std::array<Index, 3>& triangle : cut.triangles) {
        BOOST_TEST(turn(cut.points, triangle) > 0.0);
    }
    const std::set<Side> sides = sidesOf(cut);
    // a side that two triangles ran along the same way would be in the set once
    BOOST_TEST(sides.size() == cut.triangles.size() * 3);

    std::set<Index> used;
    std::vector<std::array<Index, 2>> open;
    for (const Side& side : sides) {
        used.insert(side.first);
        if (!sides.contains({side.second, side.first})) {
            open.push_back({side.first, side.second});
        }
    }
    BOOST_TEST(used.size() == cut.points.size());

    std::vector<std::array<Index, 2>> outline;
    for (const std::vector<Index>& loop : shape.outlines) {
        for (std::size_t at = 0; at < loop.size(); ++at) {
            outline.push_back({loop[at], loop[(at + 1) % loop.size()]});
        }
    }
    BOOST_TEST(length(cut.points, open) == length(shape.points, outline), boost::test_tools::tolerance(1.0e-9));
    for (const std::array<Index, 2>& edge : cut.edges) {
        BOOST_TEST(edge[0] < edge[1]);
        BOOST_TEST((sides.contains({edge[0], edge[1]}) || sides.contains({edge[1], edge[0]})));
    }
}

/** Cut a shape that can be cut, and check what is true of every cut. **/
Cut whole(const Shape& shape, std::optional<float> spacing = std::nullopt) {
    const std::expected<Cut, v3d::type::Failure> made = v3d::brep::flat::cut(shape, spacing);
    BOOST_REQUIRE_MESSAGE(made.has_value(), (made ? std::string() : made.error().reason));
    checkWhole(shape, *made);
    return *made;
}

/** Why a shape was refused, or nothing when it was cut. **/
std::string refusal(const Shape& shape, std::optional<float> spacing = std::nullopt) {
    const std::expected<Cut, v3d::type::Failure> made = v3d::brep::flat::cut(shape, spacing);
    return made ? std::string() : made.error().reason;
}

double distance(const glm::dvec2& point, const glm::dvec2& from, const glm::dvec2& to) {
    const glm::dvec2 along = to - from;
    const double share = std::clamp(glm::dot(point - from, along) / glm::dot(along, along), 0.0, 1.0);
    return glm::distance(point, from + (along * share));
}

/** Whether two edges cross at a place inside both, and no point is there. **/
bool cross(const std::vector<glm::vec2>& points, const std::array<Index, 2>& first, const std::array<Index, 2>& second) {
    const auto side = [&points](const std::array<Index, 2>& line, Index point) {
        return turn(points[line[0]], points[line[1]], points[point]);
    };
    if (side(first, second[0]) * side(first, second[1]) >= 0.0 || side(second, first[0]) * side(second, first[1]) >= 0.0) {
        return false;
    }
    for (Index point = 0; point < points.size(); ++point) {
        if (side(first, point) == 0.0 && side(second, point) == 0.0) {
            return false;
        }
    }
    return true;
}

BOOST_AUTO_TEST_CASE(a_square_is_two_triangles_that_wind_from_x_toward_y) {
    std::vector<glm::vec2> points = square(4.0F);
    const Cut forward = whole(Shape::of({points}));
    BOOST_TEST(forward.triangles.size() == 2);
    BOOST_TEST(area(forward) == 16.0);

    std::ranges::reverse(points);
    const Cut backward = whole(Shape::of({points}));
    BOOST_TEST(area(backward) == 16.0);
}

BOOST_AUTO_TEST_CASE(nothing_is_cut_outside_a_hollow_outline) {
    const Cut cut = whole(Shape::of({{{0.0F, 0.0F}, {4.0F, 0.0F}, {4.0F, 1.0F}, {1.0F, 1.0F}, {1.0F, 4.0F}, {0.0F, 4.0F}}}));
    BOOST_TEST(cut.triangles.size() == 4);
    BOOST_TEST(area(cut) == 7.0);
}

BOOST_AUTO_TEST_CASE(the_points_inside_are_used) {
    Shape shape = Shape::of({square(4.0F)});
    shape.points.emplace_back(1.0F, 2.0F);
    shape.points.emplace_back(3.0F, 1.0F);
    const Cut cut = whole(shape);
    BOOST_TEST(cut.points.size() == 6);
    BOOST_TEST(cut.triangles.size() == 6);
    BOOST_TEST(cut.edges.empty());
}

BOOST_AUTO_TEST_CASE(separate_outlines_are_cut_together) {
    const Cut cut = whole(Shape::of({square(2.0F), squareAt({3.0F, 0.0F}, 1.0F)}));
    BOOST_TEST(cut.triangles.size() == 4);
    BOOST_TEST(area(cut) == 5.0);
}

BOOST_AUTO_TEST_CASE(an_outline_inside_another_is_a_hole_and_one_inside_that_is_filled) {
    const Shape shape = Shape::of({square(10.0F), squareAt({2.0F, 2.0F}, 6.0F), squareAt({4.0F, 4.0F}, 2.0F)});
    BOOST_TEST(area(whole(shape)) == 100.0 - 36.0 + 4.0);
    BOOST_TEST(area(whole(shape, 0.7F)) == 100.0 - 36.0 + 4.0, boost::test_tools::tolerance(1.0e-9));
}

BOOST_AUTO_TEST_CASE(a_fixed_edge_is_a_side_where_the_triangles_would_cross_it) {
    // a wide diamond, which is cut across its short way unless an edge runs along the long one
    Shape shape = Shape::of({{{-5.0F, 0.0F}, {0.0F, -1.0F}, {5.0F, 0.0F}, {0.0F, 1.0F}}});
    BOOST_TEST(hasSide(whole(shape), 1, 3));

    shape.edges.push_back({2, 0});
    const Cut cut = whole(shape);
    BOOST_TEST(!hasSide(cut, 1, 3));
    BOOST_TEST((cut.edges == std::vector<std::array<Index, 2>>{{0, 2}}));
}

BOOST_AUTO_TEST_CASE(a_fixed_edge_through_a_point_is_in_two_parts) {
    Shape shape = Shape::of({square(4.0F)});
    shape.points.emplace_back(1.0F, 1.0F);
    shape.edges.push_back({0, 2});
    shape.edges.push_back({2, 0});
    BOOST_TEST((whole(shape).edges == std::vector<std::array<Index, 2>>{{0, 4}, {2, 4}}));
}

BOOST_AUTO_TEST_CASE(fixed_edges_can_run_along_an_outline_and_along_each_other) {
    Shape shape = Shape::of({square(4.0F)});
    shape.points.emplace_back(2.0F, 0.0F);
    shape.points.emplace_back(1.0F, 2.0F);
    shape.points.emplace_back(2.0F, 2.0F);
    shape.points.emplace_back(3.0F, 2.0F);
    shape.points.emplace_back(0.5F, 2.0F);
    shape.edges = {{0, 1}, {5, 7}, {8, 6}};
    const Cut cut = whole(shape);
    // point 4 is on a side of the outline, and becomes a point of it
    BOOST_TEST((cut.edges == std::vector<std::array<Index, 2>>{{0, 4}, {1, 4}, {5, 6}, {5, 8}, {6, 7}}));
}

BOOST_AUTO_TEST_CASE(a_loop_of_fixed_edges_is_not_a_hole) {
    Shape shape = Shape::of({square(4.0F)});
    shape.points.insert(shape.points.end(), {{1.0F, 1.0F}, {3.0F, 1.0F}, {2.0F, 3.0F}});
    shape.edges = {{4, 5}, {5, 6}, {6, 4}};
    const Cut cut = whole(shape);
    BOOST_TEST(area(cut) == 16.0);
    BOOST_TEST(cut.edges.size() == 3);
}

BOOST_AUTO_TEST_CASE(fixed_edges_that_cross_are_refused_unless_a_point_is_there) {
    Shape shape = Shape::of({square(4.0F)});
    shape.edges = {{0, 2}, {1, 3}};
    BOOST_TEST(refusal(shape) == "Could not cut the shape: the edge from point 1 to 3 crosses the edge from point 0 to 2");

    shape.points.emplace_back(2.0F, 2.0F);
    BOOST_TEST(whole(shape).edges.size() == 4);
}

BOOST_AUTO_TEST_CASE(a_fixed_edge_that_leaves_the_outlines_is_refused) {
    // the ends of the arms of an L are joined past its inner corner
    Shape shape = Shape::of({{{0.0F, 0.0F}, {4.0F, 0.0F}, {4.0F, 1.0F}, {1.0F, 1.0F}, {1.0F, 4.0F}, {0.0F, 4.0F}}});
    shape.edges = {{4, 2}};
    BOOST_TEST(refusal(shape) == "Could not cut the shape: the edge from point 2 to 4 leaves the outlines");

    // the edge crosses two sides on its way
    shape.edges = {{1, 5}};
    BOOST_TEST(refusal(shape).contains("the edge from point 1 to 5 crosses the side from point"));

    // the edge crosses a hole
    shape = Shape::of({square(10.0F), squareAt({4.0F, 4.0F}, 2.0F)});
    shape.edges = {{4, 6}};
    BOOST_TEST(refusal(shape) == "Could not cut the shape: the edge from point 4 to 6 leaves the outlines");
}

BOOST_AUTO_TEST_CASE(a_point_outside_the_outlines_is_refused) {
    Shape shape = Shape::of({square(10.0F), squareAt({4.0F, 4.0F}, 2.0F)});
    shape.points.emplace_back(5.0F, 5.0F);
    BOOST_TEST(refusal(shape) == "Could not cut the shape: point 8 is outside the outlines");
    shape.points.back() = {11.0F, 5.0F};
    BOOST_TEST(refusal(shape) == "Could not cut the shape: point 8 is outside the outlines");
}

BOOST_AUTO_TEST_CASE(points_in_one_place_are_refused) {
    Shape shape = Shape::of({square(4.0F)});
    shape.points.emplace_back(1.0F, 1.0F);
    shape.points.emplace_back(1.0F, 1.0F);
    BOOST_TEST(refusal(shape) == "Could not cut the shape: points 4 and 5 are in the same place");
    shape.points.pop_back();
    shape.points.back() = {-0.0F, 0.0F};
    BOOST_TEST(refusal(shape) == "Could not cut the shape: points 0 and 4 are in the same place");
}

BOOST_AUTO_TEST_CASE(outlines_that_cross_or_touch_are_refused) {
    // a bow tie
    BOOST_TEST(refusal(Shape::of({{{0.0F, 0.0F}, {4.0F, 4.0F}, {4.0F, 0.0F}, {0.0F, 4.0F}}})).contains("crosses the side from point"));
    BOOST_TEST(refusal(Shape::of({square(4.0F), squareAt({2.0F, 2.0F}, 4.0F)})).contains("crosses the side from point"));
    // a corner of the second is on a side of the first
    BOOST_TEST(refusal(Shape::of({square(4.0F), {{4.0F, 2.0F}, {6.0F, 1.0F}, {6.0F, 3.0F}}})) == "Could not cut the shape: the outlines touch at point 4");
    // an outline with no area
    BOOST_TEST(refusal(Shape::of({{{0.0F, 0.0F}, {4.0F, 0.0F}, {2.0F, 0.0F}}})) == "Could not cut the shape: the outlines touch at point 2");

    Shape shape = Shape::of({square(4.0F)});
    shape.outlines[0].push_back(1);
    BOOST_TEST(refusal(shape) == "Could not cut the shape: the outlines pass through point 1 twice");
}

BOOST_AUTO_TEST_CASE(a_shape_that_is_not_whole_is_refused) {
    BOOST_TEST(refusal(Shape{}) == "Could not cut the shape: it has no outline");
    BOOST_TEST(refusal(Shape::of({{{0.0F, 0.0F}, {1.0F, 0.0F}}})) == "Could not cut the shape: an outline has 2 points, expected 3 or more");

    Shape shape = Shape::of({square(4.0F)});
    shape.outlines[0][2] = 9;
    BOOST_TEST(refusal(shape) == "Could not cut the shape: an outline names point 9, and there are 4 points");

    shape = Shape::of({square(4.0F)});
    shape.edges = {{0, 4}};
    BOOST_TEST(refusal(shape) == "Could not cut the shape: an edge names point 4, and there are 4 points");
    shape.edges = {{3, 3}};
    BOOST_TEST(refusal(shape) == "Could not cut the shape: both ends of an edge are point 3");

    shape = Shape::of({square(4.0F)});
    shape.points[1].x = std::numeric_limits<float>::infinity();
    BOOST_TEST(refusal(shape) == "Could not cut the shape: point 1 is not finite");
}

BOOST_AUTO_TEST_CASE(a_spacing_adds_even_points_inside) {
    Shape shape = Shape::of({square(10.0F)});
    shape.points.emplace_back(3.0F, 3.0F);
    shape.points.emplace_back(7.0F, 6.0F);
    shape.edges = {{4, 5}};
    const Cut cut = whole(shape, 1.0F);
    BOOST_TEST(area(cut) == 100.0, boost::test_tools::tolerance(1.0e-9));
    // even rows of triangles hold 1.15 points to each square of the spacing. The band half a
    // spacing wide along each line has none
    BOOST_TEST(cut.points.size() > 80);
    BOOST_TEST(cut.points.size() < 115);
    for (std::size_t point = shape.points.size(); point < cut.points.size(); ++point) {
        const glm::vec2 at = cut.points[point];
        BOOST_TEST(std::min({at.x, at.y, 10.0F - at.x, 10.0F - at.y}) >= 0.499F);
        BOOST_TEST(distance(at, shape.points[4], shape.points[5]) >= 0.499);
        for (std::size_t other = shape.points.size(); other < point; ++other) {
            BOOST_TEST(glm::distance(at, cut.points[other]) > 0.999F);
        }
    }
    BOOST_TEST((cut.edges == std::vector<std::array<Index, 2>>{{4, 5}}));
}

BOOST_AUTO_TEST_CASE(a_spacing_adds_no_point_next_to_one_inside) {
    // the middle of the shape, where a point would be added
    Shape shape = Shape::of({square(4.0F)});
    shape.points.emplace_back(2.1F, 2.0F);
    const Cut cut = whole(shape, 1.0F);
    for (std::size_t point = shape.points.size(); point < cut.points.size(); ++point) {
        BOOST_TEST(glm::distance(cut.points[point], shape.points[4]) >= 0.499F);
    }
    BOOST_TEST(cut.points.size() > shape.points.size());
}

BOOST_AUTO_TEST_CASE(a_spacing_wider_than_the_shape_adds_its_middle_at_most) {
    BOOST_TEST(whole(Shape::of({square(4.0F)}), 5.0F).points.size() == 4);
    BOOST_TEST(whole(Shape::of({square(4.0F)}), 3.9F).points.size() == 5);
}

BOOST_AUTO_TEST_CASE(a_spacing_out_of_range_is_refused) {
    const Shape shape = Shape::of({square(4.0F)});
    BOOST_TEST(refusal(shape, 0.0F) == "Could not cut the shape: the spacing is 0, expected more than 0");
    BOOST_TEST(refusal(shape, -1.0F) == "Could not cut the shape: the spacing is -1, expected more than 0");
    BOOST_TEST(refusal(shape, std::numeric_limits<float>::quiet_NaN()).contains("expected more than 0"));
    BOOST_TEST(refusal(shape, std::numeric_limits<float>::infinity()).contains("expected more than 0"));
    BOOST_TEST(refusal(shape, 0.001F) == "Could not cut the shape: the spacing 0.001 is too small for its size");
    BOOST_TEST(refusal(shape, std::numeric_limits<float>::denorm_min()).contains("is too small for its size"));
    // floats are one apart out there, so points a spacing apart would share places
    BOOST_TEST(refusal(Shape::of({squareAt({1.6e7F, 0.0F}, 16.0F)}), 1.0F).contains("is too small for its size"));
}

BOOST_AUTO_TEST_CASE(points_almost_in_a_line_are_cut_exactly) {
    // whole numbers, so that each turn is exact. Scaled down they are neighbouring floats
    constexpr float SCALE = 1.0F / 8388608.0F;
    v3d::type::Random random(7);
    std::set<std::pair<int, int>> places;
    while (places.size() < 200) {
        const int along = 8388608 + 1000000 + static_cast<int>(random.below(6000000));
        places.emplace(along, along + static_cast<int>(random.below(5)) - 2);
    }
    Shape shape = Shape::of({{{1.0F, 1.0F}, {2.0F, 1.0F}, {2.0F, 2.0F}, {1.0F, 2.0F}}});
    for (const std::pair<int, int>& place : places) {
        shape.points.emplace_back(static_cast<float>(place.first) * SCALE, static_cast<float>(place.second) * SCALE);
    }
    const Cut cut = whole(shape);
    BOOST_TEST(cut.triangles.size() == 2 + (places.size() * 2));
    BOOST_TEST(area(cut) == 1.0, boost::test_tools::tolerance(1.0e-9));
}

BOOST_AUTO_TEST_CASE(random_edges_are_refused_only_when_two_cross) {
    v3d::type::Random random(11);
    int refused = 0;
    int made = 0;
    for (int round = 0; round < 400; ++round) {
        // few whole places, so that many edges pass through points and along each other
        Shape shape = Shape::of({square(8.0F)});
        std::set<std::pair<int, int>> places;
        while (places.size() < 12) {
            places.emplace(1 + static_cast<int>(random.below(7)), 1 + static_cast<int>(random.below(7)));
        }
        for (const std::pair<int, int>& place : places) {
            shape.points.emplace_back(place.first, place.second);
        }
        for (int edge = 0; edge < 4; ++edge) {
            const auto count = static_cast<Index>(shape.points.size());
            const Index from = random.below(count);
            shape.edges.push_back({from, (from + 1 + random.below(count - 1)) % count});
        }
        bool crossing = false;
        for (const std::array<Index, 2>& first : shape.edges) {
            for (const std::array<Index, 2>& second : shape.edges) {
                crossing = crossing || cross(shape.points, first, second);
            }
        }
        if (crossing) {
            ++refused;
            BOOST_TEST(refusal(shape).contains(" crosses the edge from point "));
            continue;
        }
        ++made;
        const Cut cut = whole(shape);
        BOOST_TEST(area(cut) == 64.0);
        for (const std::array<Index, 2>& edge : shape.edges) {
            std::vector<std::array<Index, 2>> parts;
            std::ranges::copy_if(cut.edges, std::back_inserter(parts), [&](const std::array<Index, 2>& part) {
                return distance(cut.points[part[0]], cut.points[edge[0]], cut.points[edge[1]]) < 1.0e-9 &&
                    distance(cut.points[part[1]], cut.points[edge[0]], cut.points[edge[1]]) < 1.0e-9;
            });
            BOOST_TEST(length(cut.points, parts) == length(cut.points, {edge}), boost::test_tools::tolerance(1.0e-9));
        }
    }
    BOOST_TEST(refused > 50);
    BOOST_TEST(made > 50);
}

BOOST_AUTO_TEST_CASE(a_cut_builds_a_mesh_that_faces_z) {
    Shape shape = Shape::of({square(10.0F), squareAt({4.0F, 4.0F}, 2.0F)});
    const Cut cut = whole(shape, 2.0F);
    v3d::brep::build::Polygons polygons;
    for (const glm::vec2& point : cut.points) {
        polygons.points.emplace_back(point, 0.0F);
    }
    for (const std::array<Index, 3>& triangle : cut.triangles) {
        polygons.counts.push_back(3);
        polygons.indices.insert(polygons.indices.end(), triangle.begin(), triangle.end());
    }
    v3d::brep::build::Options options;
    options.winding = v3d::brep::build::Winding::CounterClockwise;
    const std::expected<v3d::brep::build::Built, v3d::type::Failure> built = v3d::brep::build::mesh(polygons, options);
    BOOST_REQUIRE(built.has_value());
    BOOST_TEST(built->mesh->validateStrict().has_value());
    BOOST_TEST(built->mesh->vertexCount() == cut.points.size());
    BOOST_REQUIRE(built->mesh->faceCount() == cut.triangles.size());
    for (Index face = 0; face < built->mesh->faceCount(); ++face) {
        BOOST_TEST(v3d::brep::newellNormal(*built->mesh, face).z > 0.999F);
    }
}

};  // namespace
