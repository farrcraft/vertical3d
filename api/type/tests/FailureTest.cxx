/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/type/Failure.h>
#include <api/type/Place.h>

#include <expected>
#include <string>

#include <boost/test/unit_test.hpp>

using v3d::type::Failure;
using v3d::type::Place;
using v3d::type::fail;

namespace {

// a call that fails on input it does not control, as a library's would
[[nodiscard]] std::expected<int, Failure> parse(const std::string& text) {
    if (text.empty()) {
        return fail("the text is empty");
    }
    if (text[0] < '0' || text[0] > '9') {
        return fail("'" + text + "' is not a number", Place{.source = "input.txt", .line = 3, .column = 7});
    }
    return text[0] - '0';
}

BOOST_AUTO_TEST_SUITE(failure_test)

BOOST_AUTO_TEST_CASE(a_failure_reaches_the_caller_with_its_reason_and_place) {
    const auto read = parse("x");
    BOOST_REQUIRE(!read.has_value());
    BOOST_CHECK_EQUAL(read.error().reason, "'x' is not a number");
    BOOST_REQUIRE(read.error().place.has_value());
    const Place place = read.error().place.value_or(Place{});
    BOOST_CHECK_EQUAL(place.source, "input.txt");
    BOOST_CHECK_EQUAL(place.line, 3U);
    BOOST_CHECK_EQUAL(place.column, 7U);

    const auto empty = parse("");
    BOOST_REQUIRE(!empty.has_value());
    BOOST_CHECK(!empty.error().place.has_value());

    const auto good = parse("4");
    BOOST_REQUIRE(good.has_value());
    BOOST_CHECK_EQUAL(*good, 4);
}

BOOST_AUTO_TEST_CASE(a_failure_is_described_with_the_parts_of_its_place_that_are_known) {
    BOOST_CHECK_EQUAL(fail("bad").error().describe(), "bad");
    BOOST_CHECK_EQUAL(fail("bad", Place{}).error().describe(), "bad");
    BOOST_CHECK_EQUAL(fail("bad", Place{.source = "a.rib", .line = 12, .column = 4}).error().describe(), "a.rib:12:4: bad");
    BOOST_CHECK_EQUAL(fail("bad", Place{.source = "a.rib", .line = 12}).error().describe(), "a.rib:12: bad");
    BOOST_CHECK_EQUAL(fail("bad", Place{.source = "a.rib"}).error().describe(), "a.rib: bad");
    BOOST_CHECK_EQUAL(fail("bad", Place{.line = 12, .column = 4}).error().describe(), "line 12, column 4: bad");
    BOOST_CHECK_EQUAL(fail("bad", Place{.line = 12}).error().describe(), "line 12: bad");
    // a column means nothing without its line
    BOOST_CHECK_EQUAL(fail("bad", Place{.source = "a.rib", .column = 4}).error().describe(), "a.rib: bad");
    BOOST_CHECK_EQUAL(fail("bad", Place{.column = 4}).error().describe(), "bad");
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
