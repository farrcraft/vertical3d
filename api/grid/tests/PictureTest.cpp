/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/grid/Picture.h>
#include <api/grid/Terrain.h>
#include <api/grid/TileCoord.h>
#include <api/grid/TileGrid.h>
#include <api/type/Failure.h>
#include <api/type/Place.h>

#include <expected>
#include <limits>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include <boost/test/unit_test.hpp>
#include <glm/vec3.hpp>

using v3d::grid::Cover;
using v3d::grid::Terrain;
using v3d::grid::TileCoord;

namespace {

using Read = std::expected<v3d::grid::Picture, v3d::type::Failure>;

/**
 * Floor, wall and a low crate.
 **/
std::map<char, Terrain> legend() {
    return {
        {'.', Terrain{true, Cover::None}},
        {'#', Terrain{false, Cover::Full}},
        {'o', Terrain{false, Cover::Half}}
    };
}

/**
 * Whether a picture was refused, with a reason.
 **/
bool refused(const Read& read) {
    return !read && !read.error().reason.empty();
}

BOOST_AUTO_TEST_SUITE(picture_test)

/**
 * Every tile takes the terrain its glyph names, with picture row y as tile row y.
 **/
BOOST_AUTO_TEST_CASE(terrain_matches_the_legend_tile_for_tile) {
    const auto picture = v3d::grid::fromPicture({"#.o", "..#"}, legend());

    if (!picture) {
        BOOST_ERROR("the picture was refused: " << picture.error().describe());
        return;
    }
    const v3d::grid::TileGrid& grid = picture->grid;
    BOOST_CHECK(picture->unknown.empty());
    BOOST_CHECK_EQUAL(grid.width(), 3);
    BOOST_CHECK_EQUAL(grid.height(), 2);

    BOOST_CHECK(!grid.passable({0, 0}));
    BOOST_CHECK(grid.cover({0, 0}) == Cover::Full);
    BOOST_CHECK(grid.passable({1, 0}));
    BOOST_CHECK(grid.cover({1, 0}) == Cover::None);
    BOOST_CHECK(!grid.passable({2, 0}));
    BOOST_CHECK(grid.cover({2, 0}) == Cover::Half);
    BOOST_CHECK(grid.passable({0, 1}));
    BOOST_CHECK(!grid.passable({2, 1}));
}

/**
 * A glyph the legend does not name is handed back at every tile it stands on, and those
 * tiles are left impassable with no cover for the caller to decide.
 **/
BOOST_AUTO_TEST_CASE(an_unknown_glyph_is_handed_back) {
    const auto picture = v3d::grid::fromPicture({"@.", ".@"}, legend());

    if (!picture) {
        BOOST_ERROR("the picture was refused: " << picture.error().describe());
        return;
    }
    const v3d::grid::TileGrid& grid = picture->grid;
    BOOST_REQUIRE_EQUAL(picture->unknown.size(), 1U);
    BOOST_CHECK_EQUAL(picture->unknown[0].glyph, '@');
    const std::vector<TileCoord>& at = picture->unknown[0].tiles;
    BOOST_REQUIRE_EQUAL(at.size(), 2U);
    BOOST_CHECK(at[0] == TileCoord({0, 0}));
    BOOST_CHECK(at[1] == TileCoord({1, 1}));
    BOOST_CHECK(!grid.passable({0, 0}));
    BOOST_CHECK(grid.cover({0, 0}) == Cover::None);
}

/**
 * Rows of differing lengths and an empty picture have no tile to hand back, so they are
 * refused, with a reason. A row of the wrong length is named by its line, counted from 1.
 **/
BOOST_AUTO_TEST_CASE(a_picture_that_is_not_a_rectangle_is_refused) {
    const auto ragged = v3d::grid::fromPicture({"##", "###"}, legend());
    BOOST_REQUIRE(refused(ragged));
    BOOST_CHECK_EQUAL(ragged.error().place.value_or(v3d::type::Place{}).line, 2U);

    const auto empty = v3d::grid::fromPicture({}, legend());
    BOOST_CHECK(refused(empty));

    const auto blank = v3d::grid::fromPicture({""}, legend());
    BOOST_CHECK(refused(blank));
}

/**
 * A tile size that is zero, negative, not a number, infinite, or too large for the grid's sides
 * is refused with a reason rather than thrown.
 **/
BOOST_AUTO_TEST_CASE(a_tile_size_that_is_not_positive_is_refused) {
    const float sizes[] = {0.0F, -1.0F, std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity(),
        std::numeric_limits<float>::max()};
    for (const float size : sizes) {
        std::optional<Read> picture;
        // two tiles wide, so the largest float makes a side too long to hold
        BOOST_CHECK_NO_THROW(picture.emplace(v3d::grid::fromPicture({".."}, legend(), size)));
        BOOST_CHECK(picture && refused(*picture));
    }
}

/**
 * A picture given a corner is placed by it, and a corner that is not finite is refused rather
 * than thrown.
 **/
BOOST_AUTO_TEST_CASE(a_picture_is_placed_by_its_corner) {
    const auto placed = v3d::grid::fromPicture({"..", ".."}, legend(), 1.0F, glm::vec3(20.0F, 0.0F, -4.0F));
    if (!placed) {
        BOOST_ERROR("the picture was refused: " << placed.error().describe());
        return;
    }
    BOOST_CHECK(placed->grid.worldMin() == glm::vec3(20.0F, 0.0F, -4.0F));

    std::optional<Read> infinite;
    BOOST_CHECK_NO_THROW(infinite.emplace(v3d::grid::fromPicture({"."}, legend(), 1.0F,
        glm::vec3(std::numeric_limits<float>::infinity(), 0.0F, 0.0F))));
    BOOST_CHECK(infinite && refused(*infinite));
}

/**
 * The tile size reaches the grid.
 **/
BOOST_AUTO_TEST_CASE(the_tile_size_is_passed_through) {
    const auto picture = v3d::grid::fromPicture({"."}, legend(), 2.0F);

    if (!picture) {
        BOOST_ERROR("the picture was refused: " << picture.error().describe());
        return;
    }
    const v3d::grid::TileGrid& grid = picture->grid;
    BOOST_CHECK_EQUAL(grid.tileSize(), 2.0F);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
