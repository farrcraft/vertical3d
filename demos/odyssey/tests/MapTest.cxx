/*
 * The Untitled Adventure / Odyssey
 * Copyright (c) 2026 Joshua Farr (josh@farrcraft.com)
 */

#include <api/asset/kind/Json.h>
#include <api/grid/Pathfinding.h>
#include <api/grid/TileCoord.h>
#include <api/grid/TileGrid.h>
#include <api/type/Failure.h>
#include <api/type/Place.h>
#include <demos/odyssey/src/tile/Map.h>
#include <demos/odyssey/src/tile/Tile.h>

#include <expected>
#include <string>
#include <vector>

#include <boost/test/unit_test.hpp>
#include <boost/make_shared.hpp>

namespace {

/**
 * A room split by a wall with one gap at its foot. A route from one side to the other has to
 * go round through the gap, not straight across.
 **/
const char* const room =
"{\"tiles\": ["
"\"#####\","
"\"#@#.#\","
"\"#.#.#\","
"\"#...#\","
"\"#####\""
"]}";

boost::shared_ptr<v3d::asset::kind::Json> document(const std::string& text) {
    boost::json::value parsed = boost::json::parse(text);
    return boost::make_shared<v3d::asset::kind::Json>("map", parsed.as_object());
}

boost::shared_ptr<odyssey::tile::Map> map() {
    return boost::make_shared<odyssey::tile::Map>();
}

/**
 * The document is read as it is written: the first string is the northmost row, a
 * character is a tile, and the kinds land where the file put them.
 **/
BOOST_AUTO_TEST_CASE(map_load_test) {
    const boost::shared_ptr<odyssey::tile::Map> board = map();
    BOOST_REQUIRE(board->load(document(room)));

    BOOST_REQUIRE(board->loaded());
    BOOST_CHECK_EQUAL(board->grid()->width(), 5);
    BOOST_CHECK_EQUAL(board->grid()->height(), 5);

    BOOST_CHECK(board->kind({0, 0}) == odyssey::tile::Kind::Wall);
    BOOST_CHECK(board->kind({1, 1}) == odyssey::tile::Kind::Floor);
    BOOST_CHECK(board->kind({2, 1}) == odyssey::tile::Kind::Wall);

    // '@' is where the player stands, and is floor like any other
    BOOST_CHECK(board->start() == v3d::grid::TileCoord({1, 1}));
}

/**
 * Each kind sets both passability and cover on the grid. The grid stores the two flags but
 * does not define what a crate is.
 **/
BOOST_AUTO_TEST_CASE(map_kinds_carry_cover_test) {
    const boost::shared_ptr<odyssey::tile::Map> board = map();
    BOOST_REQUIRE(board->load(document("{\"tiles\": [\"#.o\"]}")));

    BOOST_CHECK(!board->grid()->passable({0, 0}));
    BOOST_CHECK(board->grid()->cover({0, 0}) == v3d::grid::Cover::Full);

    BOOST_CHECK(board->grid()->passable({1, 0}));
    BOOST_CHECK(board->grid()->cover({1, 0}) == v3d::grid::Cover::None);

    // a crate stops a mover and not a line of sight
    BOOST_CHECK(!board->grid()->passable({2, 0}));
    BOOST_CHECK(board->grid()->cover({2, 0}) == v3d::grid::Cover::Half);
}

/**
 * v3d::grid::findPath routes over the map's grid. The straight line from the start to the
 * goal crosses a wall, so a route that goes round it shows the grid searched for one.
 **/
BOOST_AUTO_TEST_CASE(map_is_routable_test) {
    const boost::shared_ptr<odyssey::tile::Map> board = map();
    BOOST_REQUIRE(board->load(document(room)));

    const v3d::grid::TileCoord goal{3, 1};
    const std::vector<v3d::grid::TileCoord> path =
        v3d::grid::findPath(*board->grid(), board->start(), goal);

    BOOST_REQUIRE(!path.empty());
    BOOST_CHECK(path.front() == board->start());
    BOOST_CHECK(path.back() == goal);
    // two tiles apart on open ground, but the wall between them makes the route four steps
    BOOST_CHECK_EQUAL(v3d::grid::tileDistance(board->start(), goal), 2);
    BOOST_CHECK_EQUAL(path.size() - 1, 4U);

    // every tile of it is one the map says can be walked on
    for (const v3d::grid::TileCoord& tile : path) {
        BOOST_CHECK(board->grid()->passable(tile));
    }
}

/**
 * A map with no '@' starts the player on its first floor tile.
 **/
BOOST_AUTO_TEST_CASE(map_start_defaults_to_floor_test) {
    const boost::shared_ptr<odyssey::tile::Map> board = map();
    BOOST_REQUIRE(board->load(document("{\"tiles\": [\"##\", \"#.\"]}")));

    BOOST_CHECK(board->start() == v3d::grid::TileCoord({1, 1}));
}

/**
 * A document that is not a map is rejected rather than patched, and the map that was
 * loaded before survives the attempt.
 **/
BOOST_AUTO_TEST_CASE(map_rejects_test) {
    const boost::shared_ptr<odyssey::tile::Map> board = map();
    BOOST_REQUIRE(board->load(document(room)));

    BOOST_CHECK(!board->load(document("{}")));
    BOOST_CHECK(!board->load(document("{\"tiles\": []}")));
    // rows of different lengths are not a rectangle
    BOOST_CHECK(!board->load(document("{\"tiles\": [\"##\", \"###\"]}")));
    // a character naming no kind
    BOOST_CHECK(!board->load(document("{\"tiles\": [\"#?#\"]}")));
    // nowhere to stand
    BOOST_CHECK(!board->load(document("{\"tiles\": [\"###\"]}")));

    // the room is still the loaded map
    BOOST_CHECK_EQUAL(board->grid()->width(), 5);
    BOOST_CHECK(board->start() == v3d::grid::TileCoord({1, 1}));
}

/**
 * A rejected document says why, and a picture that is not a rectangle names its row.
 **/
BOOST_AUTO_TEST_CASE(map_says_why_it_rejects_test) {
    const boost::shared_ptr<odyssey::tile::Map> board = map();

    const std::expected<void, v3d::type::Failure> unknown = board->load(document("{\"tiles\": [\"#?#\"]}"));
    BOOST_REQUIRE(!unknown);
    BOOST_CHECK_NE(unknown.error().reason.find("unknown tile '?'"), std::string::npos);

    const std::expected<void, v3d::type::Failure> ragged = board->load(document("{\"tiles\": [\"##\", \"###\"]}"));
    BOOST_REQUIRE(!ragged);
    BOOST_CHECK_EQUAL(ragged.error().place.value_or(v3d::type::Place{}).line, 2U);
}

/**
 * A tile off the board reads as wall, and reading one does not throw. TileGrid::passable()
 * behaves the same way.
 **/
BOOST_AUTO_TEST_CASE(map_off_the_board_test) {
    const boost::shared_ptr<odyssey::tile::Map> board = map();
    BOOST_REQUIRE(board->load(document(room)));

    BOOST_CHECK(board->kind({-1, 0}) == odyssey::tile::Kind::Wall);
    BOOST_CHECK(board->kind({5, 5}) == odyssey::tile::Kind::Wall);
}

};  // namespace
