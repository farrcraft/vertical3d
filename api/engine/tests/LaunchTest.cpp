/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/engine/Launch.h>
#include <api/type/Failure.h>

#include <expected>
#include <string>
#include <vector>

#include <boost/test/unit_test.hpp>

namespace {

std::expected<v3d::engine::Launch, v3d::type::Failure> read(const std::vector<const char*>& arguments) {
    std::vector<const char*> argv{ "app.exe" };
    argv.insert(argv.end(), arguments.begin(), arguments.end());
    return v3d::engine::Launch::parse(static_cast<int>(argv.size()), argv.data());
}

v3d::engine::Launch parse(const std::vector<const char*>& arguments) {
    return read(arguments).value();
}

/**
 * The reason a command line is refused, or nothing when it is not.
 **/
std::string refusal(const std::vector<const char*>& arguments) {
    const std::expected<v3d::engine::Launch, v3d::type::Failure> launch = read(arguments);
    return launch ? std::string() : launch.error().reason;
}

BOOST_AUTO_TEST_CASE(launch_names_the_program_from_argv0_test) {
    const char* const qualified[] = { "C:/games/pong.exe" };
    BOOST_CHECK_EQUAL(v3d::engine::Launch::parse(1, qualified).value().program, "pong");
    const char* const bare[] = { "tetris" };
    BOOST_CHECK_EQUAL(v3d::engine::Launch::parse(1, bare).value().program, "tetris");
    BOOST_CHECK_EQUAL(v3d::engine::Launch::parse(0, nullptr).value().program, "");
}

BOOST_AUTO_TEST_CASE(launch_reads_a_request_for_the_version_test) {
    BOOST_TEST(parse({ "--version" }).version);
    BOOST_TEST(!parse({}).version);
    BOOST_TEST(parse({ "--version" }).rest.empty());
}

BOOST_AUTO_TEST_CASE(launch_with_no_options_captures_nothing_test) {
    const v3d::engine::Launch launch = parse({});
    BOOST_TEST(launch.capture.empty());
    BOOST_CHECK_EQUAL(launch.captureAfter, v3d::engine::Launch::CAPTURE_AFTER);
    BOOST_TEST(launch.rest.empty());
    BOOST_TEST(!launch.due(v3d::engine::Launch::CAPTURE_AFTER));
}

BOOST_AUTO_TEST_CASE(launch_reads_the_capture_file_and_frame_test) {
    const v3d::engine::Launch launch = parse({ "--capture", "frame.png", "--capture-after", "12" });
    BOOST_CHECK_EQUAL(launch.capture, "frame.png");
    BOOST_CHECK_EQUAL(launch.captureAfter, 12U);
    BOOST_TEST(!launch.due(11));
    BOOST_TEST(launch.due(12));
    BOOST_TEST(!launch.due(13));
}

BOOST_AUTO_TEST_CASE(launch_keeps_every_other_argument_in_order_for_the_app_test) {
    const v3d::engine::Launch launch = parse({ "--script", "scene.ts", "--capture", "f.png", "loose" });
    const std::vector<std::string> expected{ "--script", "scene.ts", "loose" };
    BOOST_TEST(launch.rest == expected, boost::test_tools::per_element());
    BOOST_CHECK_EQUAL(launch.option("--script").value_or(""), "scene.ts");
    BOOST_TEST(!launch.option("--missing").has_value());
    BOOST_TEST(!launch.option("loose").has_value());
}

/**
 * A refused command line is a failure that says what it needs, not a throw.
 **/
BOOST_AUTO_TEST_CASE(launch_refuses_a_capture_with_no_file_test) {
    BOOST_CHECK_EQUAL(refusal({ "--capture" }), "--capture needs the file to write");
    BOOST_CHECK_EQUAL(refusal({ "--capture", "" }), "--capture needs the file to write");
}

BOOST_AUTO_TEST_CASE(launch_refuses_a_frame_that_is_not_a_whole_number_from_one_test) {
    const std::string needs = "--capture-after needs a whole number of frames from 1 up";
    for (const char* frame : { "0", "-3", "2.5", "ten", "12x", "" }) {
        BOOST_TEST_CONTEXT(frame) {
            BOOST_CHECK_EQUAL(refusal({ "--capture", "f.png", "--capture-after", frame }), needs);
        }
    }
    BOOST_CHECK_EQUAL(refusal({ "--capture-after" }), needs);
}

};  // namespace
