/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <vertical3d/src/scene/deform/Deformer.h>
#include <vertical3d/src/scene/deform/Kind.h>
#include <vertical3d/src/scene/deform/Kinds.h>
#include <vertical3d/src/scene/deform/Stack.h>
#include <vertical3d/tests/support/Deformers.h>

#include <cstdint>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>

namespace {

using v3d::editor::scene::deform::Deformer;
using v3d::editor::scene::deform::Kinds;
using v3d::editor::scene::deform::Stack;
using v3d::editor::test::Offset;
using v3d::editor::test::Turn;

/**
 * The names of a stack's deformers, in the order they run.
 **/
std::vector<std::string> names(const Stack& stack) {
    std::vector<std::string> found;
    for (const Deformer& each : stack.deformers()) {
        found.push_back(each.name);
    }
    return found;
}

/**
 * A stack of three deformers, called A, B and C, with the ids 1, 2 and 3.
 **/
Stack three() {
    Stack stack;
    std::int64_t id = 1;
    for (const char* const name : { "A", "B", "C" }) {
        stack.add({ .id = id++, .name = name, .kind = boost::make_shared<Turn>() });
    }
    return stack;
}

BOOST_AUTO_TEST_SUITE(deform_stack_test)

BOOST_AUTO_TEST_CASE(a_deformer_takes_its_kinds_initial_numbers) {
    Stack stack;
    BOOST_CHECK(stack.empty());
    stack.add({ .id = 4, .name = "Push", .kind = boost::make_shared<Offset>(), .numbers = { { "y", 3.0F } } });
    BOOST_REQUIRE(stack.named("Push") != nullptr);
    BOOST_CHECK(stack.named("Push")->on);
    BOOST_CHECK(stack.named("Push")->numbers == v3d::editor::scene::deform::Kind::Numbers({ { "x", 1.0F }, { "y", 3.0F }, { "z", 0.0F }, { "half", 0.0F } }));
    BOOST_CHECK(stack.named("Offset") == nullptr);
}

BOOST_AUTO_TEST_CASE(a_deformer_that_cannot_be_told_apart_is_not_added) {
    Stack stack = three();
    BOOST_CHECK_THROW(stack.add({ .id = 1, .name = "D", .kind = boost::make_shared<Turn>() }), std::invalid_argument);
    BOOST_CHECK_THROW(stack.add({ .id = 4, .name = "A", .kind = boost::make_shared<Turn>() }), std::invalid_argument);
    BOOST_CHECK_THROW(stack.add({ .id = 0, .name = "D", .kind = boost::make_shared<Turn>() }), std::invalid_argument);
    BOOST_CHECK_THROW(stack.add({ .id = 4, .name = "D", .kind = {} }), std::invalid_argument);
    BOOST_CHECK(names(stack) == std::vector<std::string>({ "A", "B", "C" }));
}

BOOST_AUTO_TEST_CASE(a_deformer_moves_to_a_place) {
    Stack stack = three();
    BOOST_CHECK(stack.move(1, 2));
    BOOST_CHECK(names(stack) == std::vector<std::string>({ "B", "C", "A" }));
    BOOST_CHECK(stack.move(1, 1));
    BOOST_CHECK(names(stack) == std::vector<std::string>({ "B", "A", "C" }));
    BOOST_CHECK(stack.move(2, 9));
    BOOST_CHECK(names(stack) == std::vector<std::string>({ "A", "C", "B" }));
    BOOST_CHECK(stack.move(2, 2));
    BOOST_CHECK(stack.move(2, 0));
    BOOST_CHECK(names(stack) == std::vector<std::string>({ "B", "A", "C" }));

    BOOST_CHECK(stack.rename(1, "First"));
    BOOST_CHECK(stack.enable(3, false));
    BOOST_CHECK(!stack.named("C")->on);
    BOOST_CHECK(stack.remove(2));
    BOOST_CHECK(names(stack) == std::vector<std::string>({ "First", "C" }));

    // none of them has the id 2 now
    const Stack before = stack;
    BOOST_CHECK(!stack.move(2, 0));
    BOOST_CHECK(!stack.rename(2, "Second"));
    BOOST_CHECK(!stack.enable(2, false));
    BOOST_CHECK(!stack.remove(2));
    BOOST_CHECK(stack == before);
}

BOOST_AUTO_TEST_CASE(a_number_has_a_path_that_holds_its_deformers_id) {
    Stack stack = three();
    BOOST_CHECK_EQUAL(Stack::path(2, "angle"), "deformer.2.angle");
    BOOST_CHECK(Stack::owns("deformer.2.angle"));
    BOOST_CHECK(!Stack::owns("translation.x"));
    stack.set("deformer.2.angle", 200.0F);
    stack.set("deformer.9.angle", 5.0F);
    stack.set("translation.x", 5.0F);
    BOOST_REQUIRE_EQUAL(stack.numbers().size(), 3U);
    BOOST_CHECK_EQUAL(stack.numbers()[1].first, "deformer.2.angle");
    BOOST_CHECK_EQUAL(stack.numbers()[1].second, 200.0F);
    BOOST_CHECK_EQUAL(stack.numbers()[2].second, 90.0F);

    // a turn is at most 180
    BOOST_CHECK(!stack.valid());
    BOOST_CHECK(stack.clamped().valid());
    BOOST_CHECK_EQUAL(stack.clamped().named("B")->numbers.at("angle"), 180.0F);
    stack.set("deformer.2.angle", std::numeric_limits<float>::quiet_NaN());
    BOOST_CHECK(!stack.valid());
}

BOOST_AUTO_TEST_CASE(kinds_are_found_by_name) {
    Kinds kinds;
    const boost::shared_ptr<const Offset> offset = boost::make_shared<Offset>();
    kinds.add(offset);
    kinds.add(boost::make_shared<Turn>());
    BOOST_CHECK(kinds.named("offset") == offset);
    BOOST_CHECK(!kinds.named("bend"));
    BOOST_CHECK_THROW(kinds.add(boost::make_shared<Offset>()), std::invalid_argument);
    BOOST_CHECK_THROW(kinds.add({}), std::invalid_argument);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
