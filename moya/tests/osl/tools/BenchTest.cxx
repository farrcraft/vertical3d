/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/tests/support/Benched.h>

#include <string>
#include <vector>

#include <boost/test/unit_test.hpp>

namespace v3d::moya::tracing {
namespace {

/** The one row of a table that starts with a scene's name and then a cell given, or fails. **/
std::vector<std::string> rowOf(const benched::Run & run, const std::string & scene, const std::string & cell) {
    const std::vector<std::vector<std::string>> rows = benched::rowsOf(run.printed, scene, cell);
    BOOST_TEST_REQUIRE(rows.size() == 1U, scene + " " + cell + " in " + run.printed);
    return rows.front();
}

// a short pass of moya_bench built with OSL times the OSL room and its twin in MaterialX. Both
// trace rays at a rate, and the programs take a share of each one's time, which holds the OSL
// groups the OSL room's programs run. Each room's materials compile in a time, and so do the OSL
// room's shaders, from their sources
BOOST_AUTO_TEST_CASE(moya_osl_bench_times_the_osl_room_beside_its_twin_test) {
    const benched::Run run = benched::bench(V3D_MOYA_BENCH_EXECUTABLE, "--quick --isa " + benched::oldestIsa());
    BOOST_TEST_REQUIRE(run.succeeded, run.printed);
    for (const char * scene : { "OSL room", "OSL room in MaterialX" }) {
        // the cells after the leading bar: scene, isa, primitives, pixels, samples per pixel,
        // samples and rays a second, rays per sample, and the shares in traversal, programs and
        // texture lookups
        const std::vector<std::string> cells = rowOf(run, scene, benched::oldestIsa());
        BOOST_TEST_REQUIRE(cells.size() >= 12U, scene);
        BOOST_TEST(std::stod(cells[6]) > 0.0, scene);
        BOOST_TEST(std::stod(cells[7]) > std::stod(cells[6]), scene);
        BOOST_TEST(std::stod(cells[10]) > 0.0, scene);
        BOOST_TEST(std::stod(cells[10]) < 100.0, scene);
    }
    for (const char * material : { "floor", "walls" }) {
        // the cells after the leading bar: room, material, the shader's milliseconds from its
        // source, and the material's
        const std::vector<std::string> written = rowOf(run, "OSL room", material);
        BOOST_TEST_REQUIRE(written.size() >= 5U, material);
        BOOST_TEST(std::stod(written[3]) > 0.0, material);
        BOOST_TEST(std::stod(written[4]) > 0.0, material);
        const std::vector<std::string> twin = rowOf(run, "OSL room in MaterialX", material);
        BOOST_TEST_REQUIRE(twin.size() >= 5U, material);
        BOOST_TEST(twin[3] == "-", material);
        BOOST_TEST(std::stod(twin[4]) > 0.0, material);
    }
}

};  // namespace
};  // namespace v3d::moya::tracing
