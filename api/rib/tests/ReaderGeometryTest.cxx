/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/log/Logger.h>
#include <api/rib/Accepted.h>
#include <api/rib/Bases.h>
#include <api/rib/Handler.h>
#include <api/rib/Parameters.h>
#include <api/rib/Reader.h>
#include <api/rib/requests/Basis.h>
#include <api/rib/requests/Curves.h>
#include <api/rib/requests/Volume.h>
#include <api/rib/tests/Handlers.h>

#include <spdlog/sinks/ringbuffer_sink.h>

#include <array>
#include <cstddef>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include <boost/test/unit_test.hpp>
#include <boost/make_shared.hpp>

namespace v3d::rib::reading {
namespace {

/**
 * Takes the curves and the bases a reader hands it.
 **/
class CurveHandler final : public v3d::rib::Handler {
 public:
    v3d::rib::Accepted basis(const v3d::rib::requests::Basis & request) override {
        bases_.push_back(request);
        return {};
    }
    v3d::rib::Accepted curves(const v3d::rib::requests::Curves & request, const v3d::rib::ParameterList & parameters) override {
        curves_.push_back(request);
        points_.push_back(parameters.floats("P").size() / 3);
        widths_.push_back(parameters.floats("constantwidth"));
        return {};
    }
    std::vector<v3d::rib::requests::Basis> bases_;
    std::vector<v3d::rib::requests::Curves> curves_;
    std::vector<std::size_t> points_;
    std::vector<std::vector<float>> widths_;
};

/**
 * Takes the volumes a reader hands it, and the parameters of each.
 **/
class VolumeHandler final : public v3d::rib::Handler {
 public:
    v3d::rib::Accepted volume(const v3d::rib::requests::Volume & request, const v3d::rib::ParameterList & parameters) override {
        volumes_.push_back(request);
        parameters_.push_back(parameters);
        return {};
    }
    std::vector<v3d::rib::requests::Volume> volumes_;
    std::vector<v3d::rib::ParameterList> parameters_;
};

/**
 * RIB carries no vertex count. The count is the length of the position array.
 **/
BOOST_AUTO_TEST_CASE(ribreader_polygon_test) {
    CountingHandler handler;
    v3d::rib::Reader reader(boost::make_shared<v3d::log::Logger>());

    BOOST_REQUIRE(read(
        "Polygon \"P\" [-1 -1 5  1 -1 5  1 1 5  -1 1 5]\n", &handler, &reader));

    BOOST_CHECK_EQUAL(handler.count("Polygon"), 1U);
    BOOST_CHECK_EQUAL(handler.vertices_, 4U);
    BOOST_REQUIRE_EQUAL(handler.points_.size(), 4U);
    BOOST_CHECK_EQUAL(handler.points_[2].x, 1.0F);
    BOOST_CHECK_EQUAL(handler.points_[2].y, 1.0F);
    BOOST_CHECK_EQUAL(handler.points_[2].z, 5.0F);
}

/**
 * A polygon's count is the length of "P" or "Pw". RI gives "Pz" a position only on a patch, so
 * a polygon of "Pz" alone counts no vertices.
 **/
BOOST_AUTO_TEST_CASE(ribreader_pz_counts_no_vertices_test) {
    CountingHandler handler;
    v3d::rib::Reader reader(boost::make_shared<v3d::log::Logger>());

    BOOST_REQUIRE(read("Polygon \"Pw\" [0 0 0 1  1 0 0 1  1 1 0 1]\n", &handler, &reader));
    BOOST_CHECK_EQUAL(handler.vertices_, 3U);
    BOOST_REQUIRE(read("Polygon \"Pz\" [1 2 3]\n", &handler, &reader));
    BOOST_CHECK_EQUAL(handler.vertices_, 0U);
}

/**
 * A varying parameter carries one element per vertex, so a colour per corner reads back as
 * four colours, although the file never states the count.
 **/
BOOST_AUTO_TEST_CASE(ribreader_varying_parameter_test) {
    CountingHandler handler;
    v3d::rib::Reader reader(boost::make_shared<v3d::log::Logger>());

    BOOST_REQUIRE(read(
        "Polygon \"P\" [0 0 1  1 0 1  1 1 1]\n"
        "        \"Cs\" [1 0 0  0 1 0  0 0 1]\n", &handler, &reader));

    BOOST_CHECK_EQUAL(handler.vertices_, 3U);
    BOOST_REQUIRE_EQUAL(handler.colors_.size(), 3U);
    BOOST_CHECK_EQUAL(handler.colors_[2].z, 1.0F);
}

BOOST_AUTO_TEST_CASE(ribreader_points_polygons_test) {
    CountingHandler handler;
    v3d::rib::Reader reader(boost::make_shared<v3d::log::Logger>());

    BOOST_REQUIRE(read(
        "PointsPolygons [3 3] [0 1 2  0 2 3] \"P\" [0 0 0  1 0 0  1 1 0  0 1 0]\n", &handler, &reader));

    BOOST_REQUIRE_EQUAL(handler.perPolygon_.size(), 2U);
    BOOST_CHECK_EQUAL(handler.perPolygon_[0], 3U);
    BOOST_REQUIRE_EQUAL(handler.indices_.size(), 6U);
    BOOST_CHECK_EQUAL(handler.indices_[4], 2U);
    BOOST_CHECK_EQUAL(handler.points_.size(), 4U);
}

/**
 * A uniform parameter holds a value for each face of a mesh and each curve of a curves primitive.
 * The reader warns of an array of any other length, and reads as many bare values.
 **/
BOOST_AUTO_TEST_CASE(ribreader_a_uniform_parameter_holds_a_value_for_each_face_test) {
    const std::string corners = "\"P\" [0 0 0  1 0 0  1 1 0  0 1 0] ";
    const std::string mesh = "PointsPolygons [3 3] [0 1 2  0 2 3] " + corners;
    const std::string subdivision = "SubdivisionMesh \"loop\" [3 3] [0 1 2  0 2 3] [] [] [] [] " + corners;
    const std::string curves = "Curves \"linear\" [2 2] \"nonperiodic\" " + corners;
    for (const std::string & primitive : { mesh, subdivision, curves }) {
        for (const auto & [values, warned] : { std::pair { "[4 5]", false }, std::pair { "4 5", false }, std::pair { "[4]", true } }) {
            const boost::shared_ptr<v3d::log::Logger> logger = boost::make_shared<v3d::log::Logger>();
            const std::shared_ptr<spdlog::sinks::ringbuffer_sink_mt> sink = std::make_shared<spdlog::sinks::ringbuffer_sink_mt>(8);
            logger->get()->sinks().push_back(sink);
            CountingHandler handler;
            v3d::rib::Reader reader(logger);
            const std::string request = primitive + "\"uniform int slot\" " + values + "\n";
            BOOST_TEST(stopped(request, &handler, &reader) == "", request);
            bool heard = false;
            for (const std::string & line : sink->last_formatted()) {
                heard = heard || line.find("'slot'") != std::string::npos;
            }
            BOOST_TEST(heard == warned, request);
        }
    }
}

/**
 * A quadric has four varying values, one at each corner of its parameter space, so a sphere's
 * varying "Cs" holds four colours, and the reader does not warn that the array is the wrong
 * length.
 **/
BOOST_AUTO_TEST_CASE(ribreader_a_sphere_reads_four_varying_values_test) {
    CountingHandler handler;
    const boost::shared_ptr<v3d::log::Logger> logger = boost::make_shared<v3d::log::Logger>();
    const std::shared_ptr<spdlog::sinks::ringbuffer_sink_mt> heard = std::make_shared<spdlog::sinks::ringbuffer_sink_mt>(16);
    logger->get()->sinks().push_back(heard);
    v3d::rib::Reader reader(logger);
    BOOST_REQUIRE(read("Sphere 1 -1 1 360 \"Cs\" [1 0 0  0 1 0  0 0 1  1 1 1]\n", &handler, &reader));
    logger->get()->sinks().pop_back();

    BOOST_CHECK_EQUAL(handler.count("Sphere"), 1U);
    BOOST_CHECK_EQUAL(handler.colors_.size(), 4U);
    for (const std::string & line : heard->last_formatted()) {
        BOOST_CHECK_MESSAGE(!line.contains("carries"), line);
    }
}

/**
 * A basis is a name RI defines or sixteen numbers, each followed by its step, and a curve is
 * its type, its counts, its wrap and its parameters.
 **/
BOOST_AUTO_TEST_CASE(ribreader_basis_and_curves_test) {
    CurveHandler handler;
    v3d::rib::Reader reader(boost::make_shared<v3d::log::Logger>());
    BOOST_REQUIRE(read(
        "Basis \"catmull-rom\" 1 [1 0 0 0  0 1 0 0  0 0 1 0  0 0 0 1] 4\n"
        "Curves \"cubic\" [4 5] \"nonperiodic\" \"P\" [0 0 0 1 0 0 2 0 0 3 0 0  0 1 0 1 1 0 2 1 0 3 1 0 4 1 0]"
        " \"constantwidth\" 0.1\n"
        "Curves \"linear\" [3] \"periodic\" \"P\" [0 0 0 1 0 0 0 1 0]\n", &handler, &reader));

    BOOST_REQUIRE_EQUAL(handler.bases_.size(), 1U);
    v3d::rib::requests::Basis::Matrix catmullRom{};
    BOOST_REQUIRE(v3d::rib::namedBasis("catmull-rom", &catmullRom));
    BOOST_CHECK((handler.bases_[0].u == catmullRom));
    BOOST_CHECK_EQUAL(handler.bases_[0].ustep, 1U);
    BOOST_CHECK_EQUAL(v3d::rib::basisName(handler.bases_[0].v), "power");
    BOOST_CHECK_EQUAL(handler.bases_[0].vstep, 4U);

    BOOST_REQUIRE_EQUAL(handler.curves_.size(), 2U);
    BOOST_CHECK(handler.curves_[0].cubic);
    BOOST_CHECK(!handler.curves_[0].periodic);
    BOOST_CHECK((handler.curves_[0].vertices == std::vector<unsigned int>{ 4, 5 }));
    BOOST_CHECK_EQUAL(handler.points_[0], 9U);
    BOOST_REQUIRE_EQUAL(handler.widths_[0].size(), 1U);
    BOOST_CHECK_CLOSE(handler.widths_[0][0], 0.1F, 0.001F);
    BOOST_CHECK(!handler.curves_[1].cubic);
    BOOST_CHECK(handler.curves_[1].periodic);
}

/**
 * A basis RI does not name, a step outside 1 to 4, and a curve type or wrap RI does not define
 * are errors in the scene.
 **/
BOOST_AUTO_TEST_CASE(ribreader_bad_basis_and_curves_test) {
    for (const char* source : { "Basis \"wobbly\" 1 \"bezier\" 3\n", "Basis \"bezier\" 3 \"bezier\" 5\n",
        "Curves \"quintic\" [4] \"nonperiodic\" \"P\" [0 0 0 1 0 0 2 0 0 3 0 0]\n",
        "Curves \"cubic\" [4] \"wrapped\" \"P\" [0 0 0 1 0 0 2 0 0 3 0 0]\n" }) {
        CurveHandler handler;
        v3d::rib::Reader reader(boost::make_shared<v3d::log::Logger>());
        BOOST_CHECK_MESSAGE(!read(source, &handler, &reader), source);
        BOOST_CHECK(handler.curves_.empty());
        BOOST_CHECK(handler.bases_.empty());
    }
}

/**
 * The name of each basis RI defines gives back its matrix, and the matrix its name.
 **/
BOOST_AUTO_TEST_CASE(ribreader_basis_names_test) {
    for (const char* name : { "bezier", "b-spline", "catmull-rom", "hermite", "power" }) {
        v3d::rib::requests::Basis::Matrix matrix{};
        BOOST_REQUIRE(v3d::rib::namedBasis(name, &matrix));
        BOOST_CHECK_EQUAL(v3d::rib::basisName(matrix), name);
    }
    v3d::rib::requests::Basis::Matrix matrix{};
    BOOST_CHECK(v3d::rib::namedBasis("bezier", &matrix));
    BOOST_CHECK((matrix == v3d::rib::requests::Basis::BEZIER));
    matrix[0] = 7;
    BOOST_CHECK(v3d::rib::basisName(matrix).empty());
}

/**
 * A volume is its type, its box, its three voxel counts and its parameters. RenderMan's OpenVDB
 * volume names its file and grid in its string arguments, and each grid it reads by an empty
 * varying array. A shape's varying value is one per voxel, so a bare one has a length.
 **/
BOOST_AUTO_TEST_CASE(ribreader_volume_test) {
    VolumeHandler handler;
    v3d::rib::Reader reader(boost::make_shared<v3d::log::Logger>());
    BOOST_REQUIRE(read(
        "Volume \"blobbydso:impl_openvdb\" [-1 1 -2 2 -3 3] [0 0 0]"
        " \"constant string[2] blobbydso:stringargs\" [\"smoke.vdb\" \"density:fogvolume\"] \"varying float temperature\" []\n"
        "Volume \"box\" [0 1 0 1 0 1] [2 1 1] \"varying float density\" 0.25 0.5\n", &handler, &reader));
    BOOST_TEST(reader.unrecognised().empty());

    BOOST_TEST_REQUIRE(handler.volumes_.size() == 2U);
    BOOST_TEST(handler.volumes_[0].type == "blobbydso:impl_openvdb");
    BOOST_TEST((handler.volumes_[0].bound == std::array<float, 6> { -1, 1, -2, 2, -3, 3 }));
    BOOST_TEST((handler.volumes_[0].voxels == std::array<unsigned int, 3> { 0, 0, 0 }));
    BOOST_TEST((handler.parameters_[0].strings("blobbydso:stringargs") == std::vector<std::string> { "smoke.vdb", "density:fogvolume" }));
    BOOST_TEST(handler.parameters_[0].has("temperature"));
    BOOST_TEST(handler.parameters_[0].floats("temperature").empty());
    BOOST_TEST(handler.volumes_[1].type == "box");
    BOOST_TEST((handler.volumes_[1].voxels == std::array<unsigned int, 3> { 2, 1, 1 }));
    BOOST_TEST((handler.parameters_[1].floats("density") == std::vector<float> { 0.25F, 0.5F }));
}

/**
 * A volume that gives two voxel counts, or four, is an error in the scene.
 **/
BOOST_AUTO_TEST_CASE(ribreader_volume_of_other_than_three_counts_test) {
    for (const char* source : { "Volume \"box\" [0 1 0 1 0 1] [2 2]\n", "Volume \"box\" [0 1 0 1 0 1] [2 2 2 2]\n" }) {
        VolumeHandler handler;
        v3d::rib::Reader reader(boost::make_shared<v3d::log::Logger>());
        BOOST_CHECK_MESSAGE(!read(source, &handler, &reader), source);
        BOOST_CHECK(handler.volumes_.empty());
    }
}

/**
 * The geometry and instancing requests are recognised, so a scene that uses them reports none of
 * them as unrecognised.
 **/
BOOST_AUTO_TEST_CASE(ribreader_geometry_and_instancing_are_recognised_test) {
    CountingHandler handler;
    v3d::rib::Reader reader(boost::make_shared<v3d::log::Logger>());
    BOOST_REQUIRE(read("ObjectBegin 1\nCone 1 1 360\nObjectEnd\nObjectInstance 1\nCylinder 1 -1 1 360\nHyperboloid 1 0 -1 1 0 1 360\n"
        "Paraboloid 1 0 1 360\nDisk 0 1 360\nTorus 1 0.25 0 360 360\nPoints \"P\" [0 0 0 1 1 1]\n"
        "SubdivisionMesh \"catmull-clark\" [3] [0 1 2] [] [] [] [] \"P\" [0 0 0 1 0 0 0 1 0]\n", &handler, &reader));
    BOOST_TEST(reader.unrecognised().empty());
}

/**
 * The fuzzer's fixture of the geometry and instancing requests reads whole, with nothing
 * unrecognised.
 **/
BOOST_AUTO_TEST_CASE(ribreader_the_geometry_fixture_reads_test) {
    CountingHandler handler;
    v3d::rib::Reader reader(boost::make_shared<v3d::log::Logger>());
    BOOST_REQUIRE(reader.read("data/geometry.rib", &handler).has_value());
    BOOST_TEST(reader.unrecognised().empty());
}

/**
 * A malformed geometry or instancing request is an error, not a crash. The cases are a quadric
 * short of its numbers, an object with no handle, and a subdivision mesh whose tags' counts do
 * not match the arguments it gives.
 **/
BOOST_AUTO_TEST_CASE(ribreader_malformed_geometry_and_instancing_test) {
    const std::vector<std::pair<std::string, std::string>> cases = {
        { "Torus 1 0.25 0 360\n", "expected a number" },
        { "Hyperboloid 1 0 -1 1 0\n", "expected a number" },
        { "ObjectBegin\n", "expected a quoted string" },
        { "ObjectInstance [1]\n", "expected a quoted string" },
        { "SubdivisionMesh \"loop\" [3] [0 1 2] [\"corner\"] [1] [2] []\n", "two or three argument counts" },
        { "SubdivisionMesh \"loop\" [3] [0 1 2] [\"corner\"] [1 1] [2] []\n", "more or fewer arguments" },
        { "SubdivisionMesh \"loop\" [3] [0 1 2] [\"corner\"] [1 0 1] [2] []\n", "expected '['" },
        { "SubdivisionMesh \"loop\" [3] [0 1 2] [corner] [] [] []\n", "expected a quoted string" } };
    for (const auto & [source, error] : cases) {
        CountingHandler handler;
        v3d::rib::Reader reader(boost::make_shared<v3d::log::Logger>());
        const std::string why = stopped(source, &handler, &reader);
        BOOST_CHECK_MESSAGE(why.contains(error), source << " gave " << why);
    }
}

};  // namespace
};  // namespace v3d::rib::reading
