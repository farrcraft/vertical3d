/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/colour/Config.h>
#include <api/log/Logger.h>
#include <api/rib/Reader.h>
#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/geometry/Prototypes.h>
#include <moya/libmoya/geometry/Surfaces.h>
#include <moya/libmoya/kernel/geometry/Ray.h>
#include <moya/libmoya/kernel/surface/Geometry.h>
#include <moya/libmoya/kernel/surface/Primvar.h>
#include <moya/libmoya/kernel/surface/Surfaces.h>
#include <moya/libmoya/ri/SceneClient.h>
#include <moya/libmoya/scene/Kinds.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/view/Traced.h>
#include <moya/libmoya/view/Tracing.h>

#include <algorithm>
#include <cstddef>
#include <expected>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>

#include <glm/geometric.hpp>
#include <glm/vec3.hpp>

namespace {

namespace colour = v3d::colour;
namespace geometry = v3d::moya::geometry;
namespace kernel = v3d::moya::kernel;
namespace scene = v3d::moya::scene;
namespace view = v3d::moya::view;

/** A request that makes a row of squares in z = 0, each a face of side one, and its name. **/
struct Row {
    std::string name;
    std::string request;
};

/** The colour a hit reads, or nothing when it reads none. **/
typedef std::optional<glm::vec3> Read;

/** What each square of the row is given. **/
constexpr glm::vec3 kRed { 1.0F, 0.0F, 0.0F };
constexpr glm::vec3 kGreen { 0.0F, 1.0F, 0.0F };
constexpr glm::vec3 kBlue { 0.0F, 0.0F, 1.0F };

/**
 * Three squares side by side along x from zero, as a polygon mesh and as a subdivision mesh of
 * each scheme that takes faces of four corners.
 **/
std::vector<Row> rows() {
    const std::string faces = "[4 4 4] [0 1 5 4  1 2 6 5  2 3 7 6] ";
    const std::string points = "\"P\" [0 0 0  1 0 0  2 0 0  3 0 0  0 1 0  1 1 0  2 1 0  3 1 0] ";
    const std::string boundary = "[\"interpolateboundary\"] [1 0] [1] [] ";
    return { { .name = "a polygon mesh", .request = "PointsPolygons " + faces + points },
        { .name = "a catmull-clark mesh", .request = "SubdivisionMesh \"catmull-clark\" " + faces + boundary + points },
        { .name = "a bilinear mesh", .request = "SubdivisionMesh \"bilinear\" " + faces + boundary + points } };
}

/** The prototypes a world of one request makes. **/
geometry::Prototypes gathered(const std::string & request) {
    scene::Scene made(scene::kinds());
    const boost::shared_ptr<v3d::log::Logger> logger = boost::make_shared<v3d::log::Logger>();
    v3d::moya::ri::SceneClient client(made, logger);
    client.frame([&made]() { made.apply(); });
    std::istringstream stream("WorldBegin\n" + request + "\nWorldEnd\n");
    v3d::rib::Reader reader(logger);
    BOOST_TEST_REQUIRE(reader.read(stream, &client).has_value(), request);
    return geometry::gather(made, {});
}

/** The Cs a ray down at the middle of each square reads. **/
std::vector<Read> coloursOf(const geometry::Prototypes & prototypes) {
    std::vector<kernel::geometry::Ray> rays;
    for (const float x : { 0.5F, 1.5F, 2.5F }) {
        kernel::geometry::Ray ray;
        ray.origin = glm::vec3 { x, 0.45F, 3.0F };
        ray.direction = glm::vec3 { 0.0F, 0.0F, -1.0F };
        rays.push_back(ray);
    }
    v3d::moya::device::CpuDevice device;
    const view::Traced traced = view::trace(device, prototypes, rays, view::Tracer::Hierarchy).value();
    const geometry::Surfaces surfaces(device, prototypes, colour::Config());
    const kernel::surface::Surfaces held = surfaces.view();
    std::vector<Read> out;
    for (std::size_t i = 0; i < rays.size(); ++i) {
        BOOST_TEST_REQUIRE(traced.nearest[i].found());
        float value[3] {};
        const bool found = held.read(held.at(traced.nearest[i], rays[i]), kernel::surface::kColour, value, 3U);
        out.push_back(found ? Read(glm::vec3 { value[0], value[1], value[2] }) : std::nullopt);
    }
    return out;
}

/** Whether a report of what gather() left out holds a phrase. **/
bool reported(const geometry::Prototypes & prototypes, const std::string & phrase) {
    return std::ranges::any_of(prototypes.reports, [&phrase](const std::string & report) { return report.find(phrase) != std::string::npos; });
}

/**
 * A uniform colour read from RIB is each face's own on a polygon mesh and on a subdivision mesh,
 * whether its values are in an array or bare. A constant one is the same on every face.
 *
 * Covers the base: 59b1fd9d5 brought spreadOverMesh() and spreadOverSurface(). Checked by having
 * spreadOverMesh() and Surface::at() read the first face's value for every face, which fails this
 * case on each of the three meshes.
 **/
BOOST_AUTO_TEST_CASE(moya_sceneuniform_each_face_reads_its_own_value_test) {
    const std::vector<Read> each { kRed, kGreen, kBlue };
    const std::vector<Read> same { kGreen, kGreen, kGreen };
    for (const Row & row : rows()) {
        BOOST_TEST_CONTEXT(row.name) {
            BOOST_TEST((coloursOf(gathered(row.request + "\"uniform color Cs\" [1 0 0  0 1 0  0 0 1]")) == each));
            BOOST_TEST((coloursOf(gathered(row.request + "\"uniform color Cs\" 1 0 0  0 1 0  0 0 1")) == each));
            BOOST_TEST((coloursOf(gathered(row.request + "\"constant color Cs\" [0 1 0]")) == same));
        }
    }
}

/**
 * A uniform array of too few or too many values for the faces is reported and left out, so every
 * face reads none. An empty one is too.
 *
 * Covers the base: 59b1fd9d5 brought the count check. Checked by having spreadOverMesh() and
 * spreadOverSurface() keep the first value as every face's, with no report, where the count is
 * wrong. That fails this case on each mesh for every array but the empty one, which has no first
 * value to keep.
 **/
BOOST_AUTO_TEST_CASE(moya_sceneuniform_values_that_are_not_one_for_each_face_are_left_out_test) {
    const std::vector<Read> none(3);
    const std::vector<std::string> arrays { "[]", "[1 0 0]", "[1 0 0  0 1 0]", "[1 0 0  0 1 0  0 0]", "[1 0 0  0 1 0  0 0 1  1 1 1]" };
    for (const Row & row : rows()) {
        for (const std::string & array : arrays) {
            BOOST_TEST_CONTEXT(row.name << " of " << array) {
                const geometry::Prototypes prototypes = gathered(row.request + "\"uniform color Cs\" " + array);
                BOOST_TEST(reported(prototypes, "primvar Cs of "));
                BOOST_TEST(reported(prototypes, "values where it needs 3"));
                BOOST_TEST((coloursOf(prototypes) == none));
            }
        }
    }
}

/**
 * A slot array of too few or too many values for the faces is reported, and every face is then in
 * slot 0.
 *
 * Covers the base: 1a35b48a0 brought the check of the slots' count. Checked by having faceSlots()
 * put every face in the first slot given, with no report, where the count is wrong. That fails
 * this case on each mesh for every array.
 **/
BOOST_AUTO_TEST_CASE(moya_sceneuniform_slots_that_are_not_one_for_each_face_are_left_out_test) {
    const std::vector<std::string> arrays { "[1]", "[1 0]", "[1 0 1 0]" };
    for (const Row & row : rows()) {
        for (const std::string & array : arrays) {
            BOOST_TEST_CONTEXT(row.name << " of " << array) {
                const geometry::Prototypes prototypes = gathered(row.request + "\"uniform int slot\" " + array);
                BOOST_TEST(reported(prototypes, "has a slot for some of its faces but not all"));
                BOOST_TEST_REQUIRE(prototypes.geometries.size() == 1U);
                BOOST_TEST(prototypes.geometries.front().slots == kernel::surface::kNoSlots);
            }
        }
    }
}

/**
 * A hole keeps its place among the uniform values of a subdivision mesh, so each face after it
 * reads its own.
 *
 * Covers the base: 49be55695 brought Surface::at(). Checked by having it read the first face's
 * value, which is the hole's, for every face, which fails this case.
 **/
BOOST_AUTO_TEST_CASE(moya_sceneuniform_a_hole_keeps_its_place_test) {
    const geometry::Prototypes prototypes = gathered("SubdivisionMesh \"bilinear\" [4 4 4 4] [0 1 5 4  0 1 5 4  1 2 6 5  2 3 7 6] "
        "[\"interpolateboundary\" \"hole\"] [1 0 1 0] [1 0] [] \"P\" [0 0 0  1 0 0  2 0 0  3 0 0  0 1 0  1 1 0  2 1 0  3 1 0] "
        "\"uniform color Cs\" [1 1 1  1 0 0  0 1 0  0 0 1]");
    const std::vector<Read> each { kRed, kGreen, kBlue };
    BOOST_TEST((coloursOf(prototypes) == each));
}

};  // namespace
