/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/log/Logger.h>
#include <api/rib/Accepted.h>
#include <api/rib/Handler.h>
#include <api/rib/Parameters.h>
#include <api/rib/Reader.h>
#include <api/rib/requests/Sphere.h>
#include <api/rib/tests/Handlers.h>
#include <api/type/Failure.h>
#include <api/type/Place.h>

#include <expected>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include <boost/test/unit_test.hpp>
#include <boost/make_shared.hpp>

namespace v3d::rib::reading {
namespace {

/**
 * A handler that refuses each sphere and each attribute, as a renderer refuses a request whose
 * values its scene does not admit.
 **/
class RefusingHandler final : public v3d::rib::Handler {
 public:
    v3d::rib::Accepted sphere(const v3d::rib::requests::Sphere & request, const v3d::rib::ParameterList & parameters) override {
        (void)request;
        (void)parameters;
        return v3d::type::fail("a sphere cannot be made here");
    }
    v3d::rib::Accepted attribute(const std::string & name, const v3d::rib::ParameterList & parameters) override {
        (void)parameters;
        return v3d::type::fail("no attribute " + name);
    }
    v3d::rib::Accepted worldEnd() override {
        ended_ = true;
        return {};
    }
    bool ended_ = false;
};

/**
 * The standard's own example file end to end: two frames, nested attribute blocks, a matrix
 * spanning lines, structure comments, an inline declaration and unbracketed values.
 **/
BOOST_AUTO_TEST_CASE(ribreader_example_file_test) {
    CountingHandler handler;
    v3d::rib::Reader reader(boost::make_shared<v3d::log::Logger>());

    BOOST_REQUIRE(reader.read("data/example.rib", &handler).has_value());

    BOOST_CHECK_EQUAL(handler.count("FrameBegin"), 2U);
    BOOST_CHECK_EQUAL(handler.count("FrameEnd"), 2U);
    BOOST_CHECK_EQUAL(handler.count("WorldBegin"), 2U);
    BOOST_CHECK_EQUAL(handler.count("Transform"), 2U);
    BOOST_CHECK_EQUAL(handler.count("Sphere"), 4U);
    BOOST_CHECK_EQUAL(handler.count("Polygon"), 1U);
    BOOST_CHECK_EQUAL(handler.count("Option"), 2U);
    BOOST_CHECK_EQUAL(handler.count("Declare"), 2U);
    BOOST_CHECK_EQUAL(handler.count("LightSource"), 3U);
    BOOST_CHECK_EQUAL(handler.count("Illuminate"), 2U);
    BOOST_CHECK_EQUAL(handler.count("Imager"), 1U);
    // the floor polygon is the only geometry with vertices in the file
    BOOST_CHECK_EQUAL(handler.vertices_, 4U);

    // the file's displacement shader reaches the handler with its name
    BOOST_CHECK_EQUAL(handler.count("Displacement"), 1U);
    BOOST_CHECK_EQUAL(handler.displacement_, "MyUserShader");
}

BOOST_AUTO_TEST_CASE(ribreader_missing_file_test) {
    CountingHandler handler;
    v3d::rib::Reader reader(boost::make_shared<v3d::log::Logger>());

    const std::expected<void, v3d::type::Failure> read = reader.read("data/no-such-scene.rib", &handler);
    BOOST_REQUIRE(!read.has_value());
    BOOST_CHECK(read.error().reason.contains("could not open"));
}

/**
 * An unrecognised request is reported once per name and its arguments are skipped, so the
 * request after it is still read.
 **/
BOOST_AUTO_TEST_CASE(ribreader_unrecognised_request_test) {
    CountingHandler handler;
    v3d::rib::Reader reader(boost::make_shared<v3d::log::Logger>());

    BOOST_REQUIRE(read(
        "Orientation \"lh\"\n"
        "Exterior \"MyShader\" \"squish\" [5]\n"
        "Orientation \"rh\"\n"
        "WorldBegin\n"
        "Polygon \"P\" [0 0 1  1 0 1  1 1 1]\n"
        "WorldEnd\n", &handler, &reader));

    BOOST_REQUIRE_EQUAL(reader.unrecognised().size(), 2U);
    BOOST_CHECK_EQUAL(reader.unrecognised()[0], "Orientation");
    BOOST_CHECK_EQUAL(reader.unrecognised()[1], "Exterior");
    // everything after them still arrived
    BOOST_CHECK_EQUAL(handler.count("WorldBegin"), 1U);
    BOOST_CHECK_EQUAL(handler.vertices_, 3U);
}

/**
 * A parse error gives the problem and its position, rather than leaving a scene that silently
 * rendered nothing.
 **/
BOOST_AUTO_TEST_CASE(ribreader_error_position_test) {
    CountingHandler handler;
    v3d::rib::Reader reader(boost::make_shared<v3d::log::Logger>());

    const std::string why = stopped("Format 640 480 1\nClipping 1 \"near\"\n", &handler, &reader);
    BOOST_CHECK(why.contains("expected a number"));
    BOOST_CHECK(why.contains("line 2"));
}

/**
 * A lexer error inside a request's arguments is reported as itself, not as the failure of the
 * request that read the end it left.
 **/
BOOST_AUTO_TEST_CASE(ribreader_lexer_error_is_the_cause_test) {
    CountingHandler handler;
    v3d::rib::Reader reader(boost::make_shared<v3d::log::Logger>());

    const std::string string = stopped("Format 640 480 1\nProjection \"perspective\n", &handler, &reader);
    BOOST_TEST(string.contains("unterminated string"));
    BOOST_TEST(!string.contains("expected"));

    v3d::rib::Reader number(boost::make_shared<v3d::log::Logger>());
    const std::string sign = stopped("Clipping 1 -\n", &handler, &number);
    BOOST_TEST(sign.contains("is not a number"));
    BOOST_TEST(!sign.contains("expected"));
}

/**
 * A count or a light handle too large for an integer is an error, rather than a conversion
 * that is undefined.
 **/
BOOST_AUTO_TEST_CASE(ribreader_counts_and_handles_out_of_range_test) {
    CountingHandler handler;
    v3d::rib::Reader reader(boost::make_shared<v3d::log::Logger>());
    BOOST_CHECK(stopped("PointsPolygons [1e39] [0 1 2] \"P\" [0 0 0 1 0 0 0 1 0]\n", &handler, &reader).contains("expected a count"));

    v3d::rib::Reader second(boost::make_shared<v3d::log::Logger>());
    BOOST_CHECK(stopped("Illuminate 1e39 1\n", &handler, &second).contains("expected a handle"));
}

/**
 * A request the handler refuses stops the read there. The failure gives the handler's reason, the
 * request it refused, and the request's line and column in the source named, and no later request
 * reaches the handler. A primitive and a request of a name and a parameter list are refused alike.
 **/
BOOST_AUTO_TEST_CASE(ribreader_refusal_stops_the_read_test) {
    const std::vector<std::pair<std::string, std::string>> cases = {
        { "WorldBegin\n  Sphere 1 -1 1 360\nWorldEnd\n", "Sphere was refused - a sphere cannot be made here" },
        { "WorldBegin\n  Attribute \"shade\" \"float intersectpriority\" [1]\nWorldEnd\n", "Attribute was refused - no attribute shade" } };
    for (const auto & [source, reason] : cases) {
        RefusingHandler handler;
        v3d::rib::Reader reader(boost::make_shared<v3d::log::Logger>());
        std::istringstream stream(source);
        const std::expected<void, v3d::type::Failure> read = reader.read(stream, &handler, "refused.rib");
        BOOST_REQUIRE_MESSAGE(!read.has_value(), source);
        BOOST_TEST(read.error().reason == reason);
        BOOST_REQUIRE(read.error().place.has_value());
        const v3d::type::Place place = read.error().place.value_or(v3d::type::Place{});
        BOOST_TEST(place.source == "refused.rib");
        BOOST_TEST(place.line == 2U);
        BOOST_TEST(place.column == 3U);
        BOOST_TEST(!handler.ended_);
    }
}

};  // namespace
};  // namespace v3d::rib::reading
