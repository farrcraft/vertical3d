/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <vertical3d/src/scene/exchange/painted/Tags.h>

#include <string>

#include <boost/test/unit_test.hpp>

namespace {

using v3d::editor::scene::exchange::painted::Tags;

BOOST_AUTO_TEST_SUITE(painted_tags_test)

/**
 * A tag can be anywhere in a name and in any case, and is no part of the name that is left.
 **/
BOOST_AUTO_TEST_CASE(a_tag_is_taken_out_of_the_name) {
    const Tags made = Tags::of(" upper [Slot: Left Arm ] arm [skin:red][MESH] ");
    BOOST_CHECK_EQUAL(made.name, "upper arm");
    BOOST_CHECK(made.slot == "Left Arm");
    BOOST_CHECK(made.skin == "red");
    BOOST_CHECK(made.mesh);
    BOOST_CHECK(!made.linked && !made.ignored && !made.unnamed);
    BOOST_CHECK(Tags::of("arm[ignore]").ignored);
    BOOST_CHECK(Tags::of("arm [mesh:sleeve]").linked);
    BOOST_CHECK(Tags::of("[slot:a] arm [slot:b]").slot == "a");
}

/**
 * A slot or a skin with no value takes the name, and does nothing when there is none.
 **/
BOOST_AUTO_TEST_CASE(a_tag_without_a_value_takes_the_name) {
    BOOST_CHECK(Tags::of("[slot] arm").slot == "arm");
    BOOST_CHECK(Tags::of("arm [skin: ]").skin == "arm");
    const Tags none = Tags::of("[skin]");
    BOOST_CHECK(!none.skin && none.unnamed && none.name.empty());
    BOOST_CHECK(!Tags::of("[mesh]").unnamed);
}

/**
 * What is no tag stays in the name, which is as it was when there is no tag at all.
 **/
BOOST_AUTO_TEST_CASE(other_brackets_are_part_of_the_name) {
    for (const std::string name : { "", " arm ", "arm [old]", "arm [bone:hand]", "arm [slot", "arm slot]", "][", "[]", "[slots]" }) {
        const Tags made = Tags::of(name);
        BOOST_CHECK_EQUAL(made.name, name);
        BOOST_CHECK(!made.slot && !made.skin && !made.mesh && !made.ignored);
    }
    const Tags within = Tags::of("[a [slot:b] c] [mesh]");
    BOOST_CHECK_EQUAL(within.name, "[a c]");
    BOOST_CHECK(within.slot == "b" && within.mesh);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
