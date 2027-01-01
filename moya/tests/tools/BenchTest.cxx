/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/bench/Written.h>
#include <moya/tests/support/Benched.h>
#include <moya/tests/support/Traced.h>

#include <array>
#include <cstddef>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include <boost/test/unit_test.hpp>

namespace v3d::moya::bench {
namespace {

using tracing::benched::Run;

/** The CPU's rows of a scene in what moya_bench printed, those at the oldest instruction set. **/
std::vector<std::vector<std::string>> rowsOf(const std::string & printed, const std::string & scene) {
    return tracing::benched::rowsOf(printed, scene, tracing::benched::oldestIsa());
}

/**
 * One short pass at the oldest instruction set, run by the first case that asks for it. Each
 * case that reads the short pass's table reads this one, since every run prints the same rows.
 * OpenUSD traces it, for the case that looks at how it ends.
 **/
const Run & shortPass() {
    static const Run run = [] {
        const tracing::Traced traced;
        return tracing::benched::bench(V3D_MOYA_BENCH_EXECUTABLE, "--quick --isa " + tracing::benched::oldestIsa());
    }();
    return run;
}

// a rate too low for its places is written to two significant digits, so a slow machine's rate is
// told from none. Any other rate is written to its places
BOOST_AUTO_TEST_CASE(moya_bench_a_low_rate_is_not_written_as_zero_test) {
    BOOST_TEST(rated(12.375, 2) == "12.38");
    BOOST_TEST(rated(0.25, 2) == "0.25");
    BOOST_TEST(rated(0.0034, 2) == "0.0034");
    BOOST_TEST(rated(0.00012, 3) == "0.00012");
    BOOST_TEST(rated(0.0, 2) == "0.00");
}

// a short pass times every scene at the instruction set it is asked for. Each row holds its
// primitives, both kinds of ray are traced at a rate, and the incoherent rays meet something
BOOST_AUTO_TEST_CASE(moya_bench_a_short_pass_times_every_scene_test) {
    const Run & run = shortPass();
    BOOST_TEST_REQUIRE(run.succeeded, run.printed);
    for (const char * scene : { "small triangles", "large triangles", "curves", "instances", "cards", "figure", "motion" }) {
        const std::vector<std::vector<std::string>> rows = rowsOf(run.printed, scene);
        BOOST_TEST_REQUIRE(rows.size() == 1U, scene);
        // the cells after the leading bar: scene, isa, primitives, gather, build, bytes, coherent
        // rate and hits, incoherent rate and hits
        const std::vector<std::string> & cells = rows.front();
        BOOST_TEST_REQUIRE(cells.size() >= 11U, scene);
        BOOST_TEST(cells[2] == tracing::benched::oldestIsa(), scene);
        BOOST_TEST(std::stod(cells[3]) > 0.0, scene);
        BOOST_TEST(std::stod(cells[7]) > 0.0, scene);
        BOOST_TEST(std::stod(cells[9]) > 0.0, scene);
        BOOST_TEST(std::stod(cells[10]) > 0.0, scene);
    }
}

// a short pass times the lit room with its outputs, at a rate of samples, and the shares of its
// time in adding Cryptomatte coverage and deep lists lie between none and all
BOOST_AUTO_TEST_CASE(moya_bench_a_short_pass_times_the_room_with_outputs_test) {
    const Run & run = shortPass();
    BOOST_TEST_REQUIRE(run.succeeded, run.printed);
    const std::vector<std::vector<std::string>> rows = rowsOf(run.printed, "lit room with outputs");
    BOOST_TEST_REQUIRE(rows.size() == 1U);
    // the cells after the leading bar: scene, isa, samples a second, the plain room's rate as a
    // share, and the shares in coverage and in deep lists
    const std::vector<std::string> & cells = rows.front();
    BOOST_TEST_REQUIRE(cells.size() >= 7U);
    BOOST_TEST(cells[2] == tracing::benched::oldestIsa());
    BOOST_TEST(std::stod(cells[3]) > 0.0);
    BOOST_TEST(std::stod(cells[4]) > 0.0);
    for (std::size_t i = 5; i < 7U; ++i) {
        BOOST_TEST(std::stod(cells[i]) > 0.0);
        BOOST_TEST(std::stod(cells[i]) < 100.0);
    }
}

// a short pass times the integrator over the lit room, at a rate of samples and of rays. There
// are more rays than samples, since a sample traces a camera ray and its lights' shadow rays. The
// share of the time in traversal lies between none and all
BOOST_AUTO_TEST_CASE(moya_bench_a_short_pass_times_the_lit_room_test) {
    const Run & run = shortPass();
    BOOST_TEST_REQUIRE(run.succeeded, run.printed);
    const std::vector<std::vector<std::string>> rows = rowsOf(run.printed, "lit room");
    BOOST_TEST_REQUIRE(rows.size() == 1U);
    // the cells after the leading bar: scene, isa, primitives, pixels, samples per pixel, samples
    // and rays a second, rays per sample, and the share in traversal
    const std::vector<std::string> & cells = rows.front();
    BOOST_TEST_REQUIRE(cells.size() >= 10U);
    BOOST_TEST(cells[2] == tracing::benched::oldestIsa());
    BOOST_TEST(std::stod(cells[3]) > 0.0);
    BOOST_TEST(std::stod(cells[4]) == 256.0);
    BOOST_TEST(std::stod(cells[5]) == 4.0);
    BOOST_TEST(std::stod(cells[6]) > 0.0);
    BOOST_TEST(std::stod(cells[7]) > std::stod(cells[6]));
    BOOST_TEST(std::stod(cells[8]) > 1.0);
    BOOST_TEST(std::stod(cells[9]) > 0.0);
    BOOST_TEST(std::stod(cells[9]) < 100.0);
}

// a short pass times the integrator over the textured room too. Its materials' programs and its
// texture lookups each take a share of the time, and the lookups' share lies within the
// programs', since a program's time holds the lookups it makes
BOOST_AUTO_TEST_CASE(moya_bench_a_short_pass_times_the_textured_room_test) {
    const Run & run = shortPass();
    BOOST_TEST_REQUIRE(run.succeeded, run.printed);
    const std::vector<std::vector<std::string>> rows = rowsOf(run.printed, "textured room");
    BOOST_TEST_REQUIRE(rows.size() == 1U);
    // the cells after the leading bar: as the lit room's, then the shares in programs and in
    // texture lookups
    const std::vector<std::string> & cells = rows.front();
    BOOST_TEST_REQUIRE(cells.size() >= 12U);
    BOOST_TEST(std::stod(cells[6]) > 0.0);
    BOOST_TEST(std::stod(cells[10]) > 0.0);
    BOOST_TEST(std::stod(cells[10]) < 100.0);
    BOOST_TEST(std::stod(cells[11]) > 0.0);
    BOOST_TEST(std::stod(cells[11]) < std::stod(cells[10]));
}

// a short pass times the integrator over the scenes of media, subsurface and hair, and each one's
// time falls in its own shares. The fog room's tracking holds its grid lookups, the statue's walk
// is tracking through a medium of no grid, and the lock's time is in the hair model and not in
// tracking
BOOST_AUTO_TEST_CASE(moya_bench_a_short_pass_times_media_subsurface_and_hair_test) {
    const Run & run = shortPass();
    BOOST_TEST_REQUIRE(run.succeeded, run.printed);
    // the cells after the leading bar: as the lit room's to the share in traversal, then the
    // shares in tracking, grid lookups, programs and the hair model
    const auto cellsOf = [&](const std::string & scene) {
        const std::vector<std::vector<std::string>> rows = rowsOf(run.printed, scene);
        BOOST_TEST_REQUIRE(rows.size() == 1U, scene);
        BOOST_TEST_REQUIRE(rows.front().size() >= 14U, scene);
        BOOST_TEST(std::stod(rows.front()[6]) > 0.0, scene);
        return rows.front();
    };
    const std::vector<std::string> fog = cellsOf("fog room");
    BOOST_TEST(std::stod(fog[11]) > 0.0);
    BOOST_TEST(std::stod(fog[11]) < std::stod(fog[10]));
    BOOST_TEST(std::stod(fog[10]) < 100.0);
    BOOST_TEST(std::stod(fog[13]) == 0.0);
    const std::vector<std::string> statue = cellsOf("subsurface room");
    BOOST_TEST(std::stod(statue[10]) > 0.0);
    BOOST_TEST(std::stod(statue[11]) == 0.0);
    BOOST_TEST(std::stod(statue[13]) == 0.0);
    const std::vector<std::string> lock = cellsOf("hair lock");
    BOOST_TEST(std::stod(lock[13]) > 0.0);
    BOOST_TEST(std::stod(lock[13]) < 100.0);
    BOOST_TEST(std::stod(lock[10]) == 0.0);
}

// a short pass times a render session over the painted room: its build from nothing, and after
// each kind of edit. Each build rebuilds only what its edit touched, a camera move nothing at all,
// and each edit gives a picture in a time
BOOST_AUTO_TEST_CASE(moya_bench_a_short_pass_times_each_edit_test) {
    const Run & run = shortPass();
    BOOST_TEST_REQUIRE(run.succeeded, run.printed);
    const std::vector<std::vector<std::string>> rows = rowsOf(run.printed, "painted room");
    BOOST_TEST_REQUIRE(rows.size() == 5U, run.printed);
    // the cells after the leading bar: scene, isa, edit, the milliseconds of the geometry,
    // surfaces, volumes, textures, lights, filter and film, what was rebuilt, and the first
    // picture's milliseconds
    std::map<std::string, std::vector<std::string>> byEdit;
    for (const std::vector<std::string> & cells : rows) {
        BOOST_TEST_REQUIRE(cells.size() >= 13U);
        BOOST_TEST(cells[2] == tracing::benched::oldestIsa());
        BOOST_TEST(std::stod(cells[12]) > 0.0, cells[3]);
        byEdit[cells[3]] = cells;
    }
    const auto rebuilt = [&byEdit](const std::string & edit) {
        BOOST_TEST_REQUIRE(byEdit.contains(edit), edit);
        return byEdit[edit][11];
    };
    BOOST_TEST(rebuilt("from nothing").find("geometries") != std::string::npos);
    BOOST_TEST(rebuilt("from nothing").find("film") != std::string::npos);
    BOOST_TEST(rebuilt("from nothing").find("surfaces") != std::string::npos);
    BOOST_TEST(rebuilt("from nothing").find("filter") != std::string::npos);
    BOOST_TEST(std::stod(byEdit["from nothing"][4]) > 0.0);
    BOOST_TEST(rebuilt("camera move") == "nothing");
    BOOST_TEST(rebuilt("instance move").find("geometries") == std::string::npos);
    BOOST_TEST(rebuilt("instance move").find("film") == std::string::npos);
    BOOST_TEST(rebuilt("material change").find("materials") != std::string::npos);
    BOOST_TEST(rebuilt("material change").find("geometries") == std::string::npos);
    BOOST_TEST(rebuilt("light change").find("lights") != std::string::npos);
    BOOST_TEST(rebuilt("light change").find("materials") == std::string::npos);
}

// a short pass times hdMoya's sync of each scene written as a stage, and its interactive render of
// the painted room's stage. Each edit made through USD rebuilds what the same edit rebuilds in a
// render session, a camera move nothing, and gives a picture in a time, beside the session's
BOOST_AUTO_TEST_CASE(moya_bench_a_short_pass_times_the_delegate_over_stages_test) {
    const Run & run = shortPass();
    BOOST_TEST_REQUIRE(run.succeeded, run.printed);
    // a row of the sync table has the cell before the leading bar, the stage, its primitives and
    // the sync's milliseconds, and one after the last bar where a line ends in a carriage return.
    // A row of the interactive table has eight cells or more
    const auto ofSize = [&run](const std::string & stage, bool synced) {
        std::vector<std::vector<std::string>> out;
        for (std::vector<std::string> & cells : tracing::benched::rowsOf(run.printed, stage + " stage", "")) {
            if ((cells.size() < 8U) == synced) {
                out.push_back(std::move(cells));
            }
        }
        return out;
    };
    for (const char * scene : { "small triangles", "large triangles", "curves", "instances", "cards", "figure", "motion", "painted room" }) {
        const std::vector<std::vector<std::string>> rows = ofSize(scene, true);
        BOOST_TEST_REQUIRE(rows.size() == 1U, scene << " has " << rows.size() << " rows in:\n" << run.printed);
        BOOST_TEST(std::stod(rows.front()[2]) > 0.0, scene);
        BOOST_TEST(std::stod(rows.front()[3]) > 0.0, scene);
    }

    // the cells after the leading bar: stage, isa, edit, the milliseconds to the end of the sync,
    // what was rebuilt, and the milliseconds to the delegate's first picture and the session's
    const std::vector<std::vector<std::string>> rows = ofSize("painted room", false);
    BOOST_TEST_REQUIRE(rows.size() == 5U, run.printed);
    std::map<std::string, std::string> sessionRebuilt;
    for (const std::vector<std::string> & cells : rowsOf(run.printed, "painted room")) {
        BOOST_TEST_REQUIRE(cells.size() >= 13U);
        sessionRebuilt[cells[3]] = cells[11];
    }
    for (const std::vector<std::string> & cells : rows) {
        BOOST_TEST_REQUIRE(cells.size() >= 8U);
        BOOST_TEST(std::stod(cells[4]) > 0.0, cells[3]);
        BOOST_TEST(std::stod(cells[6]) >= std::stod(cells[4]), cells[3]);
        BOOST_TEST(std::stod(cells[7]) > 0.0, cells[3]);
        BOOST_TEST_REQUIRE(sessionRebuilt.contains(cells[3]), cells[3]);
        BOOST_TEST(cells[5] == sessionRebuilt[cells[3]], cells[3]);
        if (cells[3] == "camera move") {
            BOOST_TEST(cells[5] == "nothing");
        }
    }
}

// a short pass times the guided room beside its unguided twin, and the caustic ball walked beside
// its twin with walks off, at the same samples. Each row has a time, a rate and an error against
// the converged picture. The two of a scene differ in error, since each samples its own way, and
// a twin's error at its own time is its error
BOOST_AUTO_TEST_CASE(moya_bench_a_short_pass_times_guiding_and_walks_test) {
    const Run & run = shortPass();
    BOOST_TEST_REQUIRE(run.succeeded, run.printed);
    for (const auto & [scene, off, on] : { std::array<const char *, 3> { "guided room", "unguided", "guided" },
             std::array<const char *, 3> { "caustic ball", "unwalked", "walked" } }) {
        const std::vector<std::vector<std::string>> rows = rowsOf(run.printed, scene);
        BOOST_TEST_REQUIRE(rows.size() == 2U, scene);
        // the cells after the leading bar: scene, isa, sampling, pixels, samples per pixel, the
        // milliseconds, the samples a second, the error and the error at the twin's time
        for (const std::vector<std::string> & cells : rows) {
            BOOST_TEST_REQUIRE(cells.size() >= 10U, scene);
            BOOST_TEST(std::stod(cells[4]) == 64.0, scene);
            BOOST_TEST(std::stod(cells[5]) == 32.0, scene);
            BOOST_TEST(std::stod(cells[6]) > 0.0, scene);
            BOOST_TEST(std::stod(cells[7]) > 0.0, scene);
            BOOST_TEST(std::stod(cells[8]) > 0.0, scene);
            BOOST_TEST(std::stod(cells[9]) > 0.0, scene);
        }
        BOOST_TEST(rows[0][3] == off, scene);
        BOOST_TEST(rows[1][3] == on, scene);
        BOOST_TEST(rows[0][9] == rows[0][8], scene);
        BOOST_TEST(rows[0][8] != rows[1][8], scene);
    }
}

// the short pass ends without the teardown of the libraries it loaded, which can wait for ever on
// Windows. It would print the trace's report
BOOST_AUTO_TEST_CASE(moya_bench_ends_without_the_libraries_teardown_test) {
    const Run & run = shortPass();
    BOOST_TEST_REQUIRE(run.succeeded, run.printed);
    BOOST_TEST(!tracing::Traced::reported(run.printed), run.printed);
}

// an instruction set the processor does not run, or one that has no such name, is refused
BOOST_AUTO_TEST_CASE(moya_bench_refuses_an_instruction_set_it_cannot_run_test) {
    const Run run = tracing::benched::bench(V3D_MOYA_BENCH_EXECUTABLE, "--quick --isa mmx");
    BOOST_TEST(!run.succeeded);
    BOOST_TEST(run.printed.find("runs no instruction set named mmx") != std::string::npos, run.printed);
}

};  // namespace
};  // namespace v3d::moya::bench
