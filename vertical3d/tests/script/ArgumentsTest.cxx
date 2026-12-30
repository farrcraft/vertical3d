/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <vertical3d/src/script/Arguments.h>
#include <vertical3d/src/script/Journal.h>
#include <vertical3d/src/script/Parameter.h>
#include <vertical3d/src/script/Text.h>

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include <boost/json/parse.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace {

using v3d::editor::script::Arguments;
using v3d::editor::script::Journal;
using v3d::editor::script::Parameter;
using v3d::editor::script::Type;

/**
 * @return the parameters of a command that takes one of each type
 **/
std::vector<Parameter> each() {
    return { { "on", Type::Boolean }, { "amount", Type::Number }, { "frame", Type::Integer }, { "at", Type::Vector }, { "label", Type::Text },
        { "item", Type::Item }, { "items", Type::Items }, { "parts", Type::Parts }, { "keys", Type::Keys }, { "pair", Type::Pair }, { "numbers", Type::Numbers },
        { "files", Type::Texts }, { "pairs", Type::Pairs }, { "integers", Type::Integers } };
}

/**
 * @return why the arguments in a JSON text do not suit each()
 **/
std::optional<std::string> checked(const char* text) {
    return Arguments::check(boost::json::parse(text).as_object(), each());
}

BOOST_AUTO_TEST_SUITE(script_arguments_test)

/**
 * A value of each type passes, and so does nothing at all.
 **/
BOOST_AUTO_TEST_CASE(values_of_their_types_pass) {
    BOOST_CHECK(!checked("{}"));
    BOOST_CHECK(!checked(R"({"on": true, "amount": 0.5, "frame": 24, "label": "a", "item": "Cube", "items": ["Cube"], "parts": ["Cube.f[0]"]})"));
    BOOST_CHECK(!checked(R"({"frame": -2147483648})"));
}

/**
 * A name no parameter has is refused, and so is a value of the wrong type, each saying which.
 **/
BOOST_AUTO_TEST_CASE(a_stranger_or_a_wrong_type_is_refused) {
    BOOST_CHECK_EQUAL(checked(R"({"colour": 1})").value_or(""), "it takes no argument called colour");
    BOOST_CHECK_EQUAL(checked(R"({"on": 1})").value_or(""), "on is true or false");
    BOOST_CHECK_EQUAL(checked(R"({"amount": "1"})").value_or(""), "amount is a number");
    BOOST_CHECK_EQUAL(checked(R"({"frame": 2.5})").value_or(""), "frame is a whole number");
    // a number with a point is not an integer, even a whole one, and nor is one an int cannot hold
    BOOST_CHECK_EQUAL(checked(R"({"frame": 24.0})").value_or(""), "frame is a whole number");
    BOOST_CHECK_EQUAL(checked(R"({"frame": 2147483648})").value_or(""), "frame is a whole number");
    BOOST_CHECK_EQUAL(checked(R"({"label": false})").value_or(""), "label is text");
    BOOST_CHECK_EQUAL(checked(R"({"item": ["Cube"]})").value_or(""), "item is an item's name");
    BOOST_CHECK_EQUAL(checked(R"({"items": "Cube"})").value_or(""), "items is a list of item names");
    BOOST_CHECK_EQUAL(checked(R"({"parts": ["Cube.f[0]", 2]})").value_or(""), "parts is a list of parts");
}

/**
 * A vector is three numbers, whole or not, and a list of keys is a list of texts. A list of
 * another length, or holding anything but numbers, is not a vector.
 **/
BOOST_AUTO_TEST_CASE(a_vector_and_keys_are_checked) {
    BOOST_CHECK(!checked(R"({"at": [1, 2.5, -3], "keys": ["Cube@12"]})"));
    BOOST_CHECK_EQUAL(checked(R"({"at": [1, 2]})").value_or(""), "at is a list of three numbers");
    BOOST_CHECK_EQUAL(checked(R"({"at": [1, 2, 3, 4]})").value_or(""), "at is a list of three numbers");
    BOOST_CHECK_EQUAL(checked(R"({"at": [1, "2", 3]})").value_or(""), "at is a list of three numbers");
    BOOST_CHECK_EQUAL(checked(R"({"keys": "Cube@12"})").value_or(""), "keys is a list of keys");
}

/**
 * A pair is two numbers, and numbers are two, three or four. They are read as floats, and as none
 * when they were left out, which fills nothing.
 **/
BOOST_AUTO_TEST_CASE(a_pair_and_numbers_are_checked_and_read) {
    BOOST_CHECK(!checked(R"({"pair": [1, -2.5], "numbers": [1, 2]})"));
    BOOST_CHECK(!checked(R"({"numbers": [1, 2, 3, 4]})"));
    BOOST_CHECK_EQUAL(checked(R"({"pair": [1, 2, 3]})").value_or(""), "pair is a list of two numbers");
    BOOST_CHECK_EQUAL(checked(R"({"pair": ["1", 2]})").value_or(""), "pair is a list of two numbers");
    BOOST_CHECK_EQUAL(checked(R"({"numbers": [1]})").value_or(""), "numbers is a list of two, three or four numbers");
    BOOST_CHECK_EQUAL(checked(R"({"numbers": [1, 2, 3, 4, 5]})").value_or(""), "numbers is a list of two, three or four numbers");
    BOOST_CHECK_EQUAL(checked(R"({"numbers": 1})").value_or(""), "numbers is a list of two, three or four numbers");

    const Arguments arguments(boost::json::parse(R"({"numbers": [1, 0.5, -3]})").as_object());
    BOOST_CHECK(arguments.numbers("numbers") == (std::vector<float>{ 1.0F, 0.5F, -3.0F }));
    BOOST_CHECK(arguments.numbers("pair").empty());
    BOOST_CHECK(!arguments.has("pair"));
}

/**
 * Pairs and integers are lists of any length, which are read as none when they were left out.
 **/
BOOST_AUTO_TEST_CASE(pairs_and_integers_are_checked_and_read) {
    BOOST_CHECK(!checked(R"({"pairs": [[1, -2.5], [0, 0]], "integers": [1, 2, 3, 4, 5]})"));
    BOOST_CHECK(!checked(R"({"pairs": [], "integers": []})"));
    BOOST_CHECK_EQUAL(checked(R"({"pairs": [1, 2]})").value_or(""), "pairs is a list of pairs of numbers");
    BOOST_CHECK_EQUAL(checked(R"({"pairs": [[1, 2], [3]]})").value_or(""), "pairs is a list of pairs of numbers");
    BOOST_CHECK_EQUAL(checked(R"({"integers": [1, 2.5]})").value_or(""), "integers is a list of whole numbers");
    BOOST_CHECK_EQUAL(checked(R"({"integers": 1})").value_or(""), "integers is a list of whole numbers");

    const Arguments arguments(boost::json::parse(R"({"pairs": [[1, -2.5], [0, 0.5]], "integers": [3, -1]})").as_object());
    BOOST_CHECK(arguments.pairs("pairs") == (std::vector<glm::vec2>{ glm::vec2(1.0F, -2.5F), glm::vec2(0.0F, 0.5F) }));
    BOOST_CHECK(arguments.integers("integers") == (std::vector<int>{ 3, -1 }));
    BOOST_CHECK(arguments.pairs("integer").empty());
    BOOST_CHECK(arguments.integers("pair").empty());
}

/**
 * Vectors are a list of any length of lists of three numbers, read as none when they were left out.
 **/
BOOST_AUTO_TEST_CASE(vectors_are_checked_and_read) {
    const auto stroke = [](const char* text) { return Arguments::check(boost::json::parse(text).as_object(), { { "stroke", Type::Vectors } }).value_or(""); };
    const std::string refusal = "stroke is a list of lists of three numbers";
    BOOST_CHECK_EQUAL(stroke(R"({"stroke": [[1, -2.5, 3], [0, 0, 0]]})"), "");
    BOOST_CHECK_EQUAL(stroke(R"({"stroke": []})"), "");
    BOOST_CHECK_EQUAL(stroke(R"({"stroke": [1, 2, 3]})"), refusal);
    BOOST_CHECK_EQUAL(stroke(R"({"stroke": [[1, 2, 3], [4, 5]]})"), refusal);
    BOOST_CHECK_EQUAL(stroke(R"({"stroke": [[1, 2, 3, 4]]})"), refusal);
    BOOST_CHECK_EQUAL(stroke(R"({"stroke": [[1, "2", 3]]})"), refusal);
    BOOST_CHECK_EQUAL(stroke(R"({"stroke": [[1, 2, null]]})"), refusal);
    BOOST_CHECK_EQUAL(stroke(R"({"stroke": {"x": 1}})"), refusal);

    const Arguments arguments(boost::json::parse(R"({"stroke": [[1, -2.5, 3], [0, 0.5, 0]]})").as_object());
    BOOST_CHECK(arguments.vectors("stroke") == (std::vector<glm::vec3>{ glm::vec3(1.0F, -2.5F, 3.0F), glm::vec3(0.0F, 0.5F, 0.0F) }));
    BOOST_CHECK(arguments.vectors("places").empty());
}

/**
 * A list of text is of any length, none included, and holds nothing but text.
 **/
BOOST_AUTO_TEST_CASE(a_list_of_text_is_checked_and_read) {
    BOOST_CHECK(!checked(R"({"files": ["a.png", "b.png"]})"));
    BOOST_CHECK(!checked(R"({"files": []})"));
    BOOST_CHECK_EQUAL(checked(R"({"files": "a.png"})").value_or(""), "files is a list of text");
    BOOST_CHECK_EQUAL(checked(R"({"files": ["a.png", 2]})").value_or(""), "files is a list of text");

    const auto none = []() { return std::vector<std::string>{ "filled" }; };
    Arguments empty(boost::json::parse(R"({"files": []})").as_object());
    BOOST_CHECK(empty.has("files"));
    BOOST_CHECK(empty.names("files", none).empty());
    Arguments given(boost::json::parse(R"({"files": ["b.png", "a.png"]})").as_object());
    BOOST_CHECK(given.names("files", none) == (std::vector<std::string>{ "b.png", "a.png" }));
}

/**
 * A vector filled from floats is listed as each float would be typed, and reads back as the
 * same floats. One given is read as given.
 **/
BOOST_AUTO_TEST_CASE(a_vector_is_listed_as_its_floats_are_typed) {
    Arguments arguments;
    const glm::vec3 filled(0.1F, 2.0F, -3.25F);
    BOOST_CHECK(arguments.vector("at", [&filled]() { return filled; }) == filled);
    BOOST_CHECK_EQUAL(v3d::editor::script::line("move", each(), arguments.values()), "move({ at: [0.1, 2, -3.25] })");
    BOOST_CHECK(Arguments(arguments.values()).vector("at", []() { return glm::vec3(0.0F); }) == filled);
}

/**
 * A value given is read as it was given, and the fill is never asked.
 **/
BOOST_AUTO_TEST_CASE(a_value_given_is_read) {
    Arguments arguments(boost::json::parse(R"({"on": true, "amount": 2, "frame": 12, "label": "a", "items": ["Cube", "Cone"]})").as_object());
    const auto never = []() -> bool {
        BOOST_ERROR("a given value was filled");
        return false;
    };
    BOOST_CHECK(arguments.boolean("on", never));
    BOOST_CHECK_EQUAL(arguments.number("amount", []() { return 0.0; }), 2.0);
    BOOST_CHECK_EQUAL(arguments.integer("frame", []() { return 0; }), 12);
    BOOST_CHECK_EQUAL(arguments.text("label", []() { return std::string(); }), "a");
    const std::vector<std::string> items = arguments.names("items", []() { return std::vector<std::string>(); });
    BOOST_CHECK(items == (std::vector<std::string>{ "Cube", "Cone" }));
}

/**
 * A value left out is filled once, and kept as if it had been given, so the line written for
 * the run holds it.
 **/
BOOST_AUTO_TEST_CASE(a_value_left_out_is_filled_and_kept) {
    Arguments arguments;
    int asked = 0;
    BOOST_CHECK(!arguments.has("frame"));
    BOOST_CHECK_EQUAL(arguments.integer("frame", [&asked]() { asked++; return 24; }), 24);
    BOOST_CHECK_EQUAL(arguments.integer("frame", [&asked]() { asked++; return 1; }), 24);
    BOOST_CHECK_EQUAL(asked, 1);
    BOOST_CHECK(arguments.has("frame"));
    BOOST_CHECK(arguments.names("items", []() { return std::vector<std::string>{ "Cube" }; }) == std::vector<std::string>{ "Cube" });
    BOOST_CHECK_EQUAL(boost::json::serialize(arguments.values()), R"({"frame":24,"items":["Cube"]})");
}

/**
 * The journal keeps its entries in order, numbered from 1, and drops the oldest past its
 * capacity. An entry is written again by its number while it is kept.
 **/
BOOST_AUTO_TEST_CASE(the_journal_keeps_the_latest_entries) {
    Journal journal(2);
    BOOST_CHECK_EQUAL(journal.add(Journal::Kind::Command, "edit.undo()"), 1U);
    BOOST_CHECK_EQUAL(journal.add(Journal::Kind::Refused, "nothing to undo"), 2U);
    const std::uint64_t was = journal.revision();
    journal.rewrite(1, "edit.redo()");
    BOOST_CHECK_EQUAL(journal.entries().front().text, "edit.redo()");
    BOOST_CHECK_GT(journal.revision(), was);

    BOOST_CHECK_EQUAL(journal.add(Journal::Kind::Done, "created a cube"), 3U);
    BOOST_REQUIRE_EQUAL(journal.entries().size(), 2U);
    BOOST_CHECK_EQUAL(journal.entries().front().number, 2U);
    BOOST_CHECK(journal.entries().front().kind == Journal::Kind::Refused);
    BOOST_CHECK_EQUAL(journal.entries().back().text, "created a cube");

    // an entry dropped is not written, and no other entry is written in its place
    journal.rewrite(1, "lost");
    BOOST_CHECK_EQUAL(journal.entries().front().text, "nothing to undo");
    journal.rewrite(9, "lost");
    BOOST_CHECK_EQUAL(journal.entries().back().text, "created a cube");
}

/**
 * A headless run prints each command as the line that runs it again, and anything else as a
 * comment of a line for each line of its text.
 **/
BOOST_AUTO_TEST_CASE(a_journal_entry_prints_as_a_script) {
    using v3d::editor::script::printed;
    BOOST_CHECK_EQUAL(printed({ .kind = Journal::Kind::Command, .text = "edit.undo()" }), "edit.undo()\n");
    BOOST_CHECK_EQUAL(printed({ .kind = Journal::Kind::Typed, .text = "create.poly.cube()" }), "create.poly.cube()\n");
    BOOST_CHECK_EQUAL(printed({ .kind = Journal::Kind::Done, .text = "created a cube" }), "// created a cube\n");
    BOOST_CHECK_EQUAL(printed({ .kind = Journal::Kind::Said, .text = "keyed" }), "// keyed\n");
    BOOST_CHECK_EQUAL(printed({ .kind = Journal::Kind::Refused, .text = "nothing to undo" }), "// refused: nothing to undo\n");
    BOOST_CHECK_EQUAL(printed({ .kind = Journal::Kind::Failed, .text = "3:1 stopped\nat line 3" }), "// failed: 3:1 stopped\n// at line 3\n");
    BOOST_CHECK_EQUAL(printed({ .kind = Journal::Kind::Said, .text = "" }), "//\n");
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
