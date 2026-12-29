/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/log/Logger.h>
#include <api/rib/Accepted.h>
#include <api/rib/Geometry.h>
#include <api/rib/Handler.h>
#include <api/rib/Parameters.h>
#include <api/rib/Reader.h>
#include <api/rib/requests/ReadArchive.h>
#include <api/rib/requests/Sphere.h>
#include <api/rib/tests/Handlers.h>
#include <api/type/Failure.h>
#include <api/type/Place.h>

#include <expected>
#include <fstream>
#include <ios>
#include <optional>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include <boost/filesystem.hpp>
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
 * A handler whose archives lie in one directory. It keeps each sphere's radius in order, where each
 * archive was named, and how many poses of a deforming sphere it was given.
 **/
class ArchiveHandler final : public v3d::rib::Handler {
 public:
    explicit ArchiveHandler(boost::filesystem::path directory) : directory_(std::move(directory)) {
    }
    std::optional<std::string> archive(const v3d::rib::requests::ReadArchive & request) override {
        named_.push_back(request.name + "|" + boost::filesystem::path(request.source).filename().string());
        const boost::filesystem::path file = directory_ / request.name;
        return request.name.starts_with("absent") ? std::nullopt : std::optional<std::string>(file.string());
    }
    v3d::rib::Accepted sphere(const v3d::rib::requests::Sphere & request, const v3d::rib::ParameterList & parameters) override {
        radii_.push_back(request.radius);
        frequency_ = parameters.number("frequency", 0.0F);
        return {};
    }
    v3d::rib::Geometry* deformation() override {
        return &poses_;
    }

    class Poses final : public v3d::rib::Geometry {
     public:
        v3d::rib::Accepted sphere(const v3d::rib::requests::Sphere & request, const v3d::rib::ParameterList & parameters) override {
            (void)parameters;
            radii_.push_back(request.radius);
            return {};
        }
        std::vector<float> radii_;
    };

    boost::filesystem::path directory_;
    std::vector<std::string> named_;
    std::vector<float> radii_;
    float frequency_ = 0.0F;
    Poses poses_;
};

/** A directory of RIB files in the system's temporary directory, removed with this. **/
class Archives final {
 public:
    explicit Archives(const std::string & name) : directory_(boost::filesystem::temp_directory_path() / ("v3d_rib_" + name)) {
        boost::filesystem::create_directories(directory_);
    }
    Archives(const Archives &) = delete;
    Archives & operator=(const Archives &) = delete;
    ~Archives() {
        boost::system::error_code ignored;
        boost::filesystem::remove_all(directory_, ignored);
    }

    /** A file of the directory: its name, and the RIB it holds. **/
    struct Archive {
        std::string name;
        std::string source;
    };

    /** Write a file, and return its path. **/
    std::string write(const Archive & archive) const {
        const boost::filesystem::path file = directory_ / archive.name;
        std::ofstream stream(file.string(), std::ios::binary);
        stream << archive.source;
        return file.string();
    }
    const boost::filesystem::path & directory() const {
        return directory_;
    }

 private:
    boost::filesystem::path directory_;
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

/**
 * An archive's requests arrive between those before and after the ReadArchive, and an archive may
 * read another. What an archive declares holds after it, and each archive is asked for with the
 * file that names it.
 **/
BOOST_AUTO_TEST_CASE(ribreader_archive_is_read_in_place_test) {
    const Archives archives("in_place");
    archives.write({ .name = "inner.rib", .source = "Declare \"frequency\" \"float\"\nSphere 3 -3 3 360\n" });
    archives.write({ .name = "outer.rib", .source = "Sphere 2 -2 2 360\nReadArchive \"inner.rib\"\nSphere 4 -4 4 360" });
    const std::string scene = archives.write({ .name = "scene.rib",
        .source = "Sphere 1 -1 1 360\nReadArchive \"outer.rib\"\nSphere 5 -5 5 360 \"frequency\" [6]\nReadArchive \"inner.rib\"\n" });
    ArchiveHandler handler(archives.directory());
    v3d::rib::Reader reader(boost::make_shared<v3d::log::Logger>());

    BOOST_REQUIRE(reader.read(scene, &handler).has_value());
    BOOST_TEST(handler.radii_ == (std::vector<float> { 1.0F, 2.0F, 3.0F, 4.0F, 5.0F, 3.0F }), boost::test_tools::per_element());
    BOOST_TEST(handler.named_ == (std::vector<std::string> { "outer.rib|scene.rib", "inner.rib|outer.rib", "inner.rib|scene.rib" }), boost::test_tools::per_element());
    BOOST_TEST(reader.unrecognised().empty());

    // the declaration made inside the archives types the parameter of the sphere after them
    ArchiveHandler typed(archives.directory());
    std::istringstream stream("ReadArchive \"outer.rib\"\nSphere 5 -5 5 360 \"frequency\" [6]\n");
    BOOST_REQUIRE(reader.read(stream, &typed).has_value());
    BOOST_TEST(typed.frequency_ == 6.0F);
}

/** Each pose of a motion block may be an archive, since the block stays open across it. **/
BOOST_AUTO_TEST_CASE(ribreader_archive_inside_a_motion_block_test) {
    const Archives archives("motion");
    archives.write({ .name = "first.rib", .source = "Sphere 1 -1 1 360\n" });
    archives.write({ .name = "second.rib", .source = "Sphere 2 -2 2 360\n" });
    ArchiveHandler handler(archives.directory());
    v3d::rib::Reader reader(boost::make_shared<v3d::log::Logger>());

    BOOST_REQUIRE(read("MotionBegin [0 1]\nReadArchive \"first.rib\"\nReadArchive \"second.rib\"\nMotionEnd\n", &handler, &reader));
    BOOST_TEST(handler.radii_ == (std::vector<float> { 1.0F }), boost::test_tools::per_element());
    BOOST_TEST(handler.poses_.radii_ == (std::vector<float> { 2.0F }), boost::test_tools::per_element());
}

/** An archive the handler does not find is listed once, and the request after it is still read. **/
BOOST_AUTO_TEST_CASE(ribreader_archive_not_found_is_skipped_test) {
    ArchiveHandler handler("data");
    v3d::rib::Reader reader(boost::make_shared<v3d::log::Logger>());

    BOOST_REQUIRE(read("ReadArchive \"absent.rib\"\nReadArchive \"absent.rib\"\nSphere 1 -1 1 360\n", &handler, &reader));
    BOOST_TEST(reader.unsupported() == (std::vector<std::string> { "ReadArchive absent.rib" }), boost::test_tools::per_element());
    BOOST_TEST(reader.unrecognised().empty());
    BOOST_TEST(handler.radii_.size() == 1U);
}

/**
 * What stops an archive stops the read, and the failure names the archive with the line in it. An
 * error in the text after the ReadArchive does not replace it. An archive that ends inside a
 * request fails there, rather than taking arguments from the file that names it.
 **/
BOOST_AUTO_TEST_CASE(ribreader_archive_failure_names_the_archive_test) {
    const Archives archives("failure");
    archives.write({ .name = "bad.rib", .source = "Sphere 1 -1 1 360\n  Clipping 1 \"far\"\n" });
    archives.write({ .name = "short.rib", .source = "Sphere 1 -1 1\n" });
    archives.write({ .name = "binary.rib", .source = "\x1f\x8b" });
    const std::vector<std::pair<std::string, unsigned int>> cases = { { "bad.rib", 2U }, { "short.rib", 2U }, { "binary.rib", 0U } };
    for (const auto & [name, line] : cases) {
        for (const std::string & after : { " 360\n", " -\n" }) {
            BOOST_TEST_CONTEXT(name << after) {
                ArchiveHandler handler(archives.directory());
                v3d::rib::Reader reader(boost::make_shared<v3d::log::Logger>());
                std::stringstream stream;
                stream << "\n\n\nReadArchive \"" << name << "\"" << after;
                const std::expected<void, v3d::type::Failure> read = reader.read(stream, &handler, "scene.rib");
                BOOST_REQUIRE(!read.has_value());
                BOOST_REQUIRE(read.error().place.has_value());
                const v3d::type::Place place = read.error().place.value_or(v3d::type::Place{});
                BOOST_TEST(place.source == (archives.directory() / name).string());
                BOOST_TEST(place.line == line);
            }
        }
    }
}

/** An archive that reads itself, at once or through another, is refused where it does. **/
BOOST_AUTO_TEST_CASE(ribreader_archive_that_reads_itself_is_refused_test) {
    const Archives archives("cycle");
    const std::string first = archives.write({ .name = "first.rib", .source = "ReadArchive \"second.rib\"\n" });
    const std::string second = archives.write({ .name = "second.rib", .source = "\nReadArchive \"first.rib\"\n" });
    ArchiveHandler handler(archives.directory());
    v3d::rib::Reader reader(boost::make_shared<v3d::log::Logger>());

    const std::expected<void, v3d::type::Failure> read = reader.read(first, &handler);
    BOOST_REQUIRE(!read.has_value());
    BOOST_TEST(read.error().reason.contains("'" + first + "' is being read already"), read.error().reason);
    const v3d::type::Place place = read.error().place.value_or(v3d::type::Place{});
    BOOST_TEST(place.source == second);
    BOOST_TEST(place.line == 2U);
}

/** A file the handler names that cannot be opened stops the read at the ReadArchive. **/
BOOST_AUTO_TEST_CASE(ribreader_archive_that_cannot_be_opened_stops_the_read_test) {
    ArchiveHandler handler("data");
    v3d::rib::Reader reader(boost::make_shared<v3d::log::Logger>());
    const std::string why = stopped("\nReadArchive \"no-such-archive.rib\"\n", &handler, &reader);
    BOOST_TEST(why.contains("could not open"), why);
    BOOST_TEST(why.contains("line 2"), why);
}

};  // namespace
};  // namespace v3d::rib::reading
