/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

/**
 * The cases that render through Blender with moya's add-on, built when the build names Blender
 * and the add-on is built. Blender runs as a user runs it from a command line, with the add-on
 * loaded from the build tree in place of an installed one.
 **/
#if defined(V3D_MOYA_BLENDER) && !defined(MOYA_RGB)

#include <api/type/Failure.h>
#include <moya/libmoya/colour/Config.h>
#include <moya/libmoya/colour/Transform.h>
#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/film/Compare.h>
#include <moya/libmoya/film/Film.h>
#include <moya/libmoya/film/Snapshot.h>
#include <moya/libmoya/film/State.h>
#include <moya/libmoya/output/Checkpoint.h>
#include <moya/tests/support/References.h>
#include <moya/tests/support/Runs.h>
#include <OpenEXR/ImfHeader.h>
#include <OpenEXR/ImfInputFile.h>
#include <OpenEXR/ImfStringAttribute.h>

#include <cstdint>
#include <cstdlib>
#include <expected>
#include <fstream>
#include <ios>
#include <iterator>
#include <string>

#include <boost/filesystem.hpp>
#include <boost/test/unit_test.hpp>

namespace {

using v3d::moya::tracing::runs::moya;
using v3d::moya::tracing::runs::Run;
namespace film = v3d::moya::film;
namespace references = v3d::moya::tracing::references;

/** Runs Blender in the background with the arguments, and keeps what it printed. **/
Run blender(const std::string & arguments) {
    const boost::filesystem::path printed = boost::filesystem::temp_directory_path() / boost::filesystem::unique_path("v3d_moya_blender_%%%%%%%%.txt");
    // Blender loads its user's add-ons from BLENDER_USER_SCRIPTS, which names the build's
    std::string command = "set \"BLENDER_USER_SCRIPTS=" + std::string(V3D_MOYA_BLENDER_SCRIPTS) + "\" && \"" + std::string(V3D_MOYA_BLENDER) +
        "\" --background --factory-startup --addons moya " + arguments + " > \"" + printed.string() + "\" 2>&1";
    // cmd.exe drops the first and last quote of a command that starts with one
    command = "\"" + command + "\"";
    Run run;
    // NOLINTNEXTLINE(bugprone-command-processor) - the case runs the real executable
    run.succeeded = std::system(command.c_str()) == 0;
    std::ifstream stream(printed.string(), std::ios::binary);
    run.printed.assign(std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>());
    stream.close();
    boost::system::error_code ignored;
    boost::filesystem::remove(printed, ignored);
    return run;
}

/** The picture a checkpoint holds, with each pixel's error, as the film it was taken from. **/
film::Snapshot checkpointed(const std::string & path) {
    const Imf::InputFile file(path.c_str());
    const auto * fingerprint = file.header().findTypedAttribute<Imf::StringAttribute>("moya/fingerprint");
    BOOST_TEST_REQUIRE(fingerprint != nullptr, path << " holds no fingerprint");
    const std::expected<film::State, v3d::type::Failure> state = v3d::moya::output::readCheckpoint(path, {}, std::stoull(fingerprint->value(), nullptr, 16));
    // the message is built whether or not the check passes
    BOOST_TEST_REQUIRE(state.has_value(), (state ? std::string() : state.error().describe()));
    v3d::moya::device::CpuDevice cpu;
    film::Film film(cpu, state->resolution, {});
    film.restore(*state);
    return film.snapshot();
}

};  // namespace

/**
 * A scene Blender renders with the add-on agrees with moya.exe's render of the scene Blender's
 * USD exporter wrote: every pixel, and the picture's mean, within kAllowed of moya.exe's errors.
 * The add-on takes the same samples as the exported stage's settings prim, and Blender's export
 * gives the delegate the same scene, so the two draw the same samples. Blender writes its picture
 * in its working space, Linear Rec.709, which the case converts to the film's ACEScg. A render
 * that differs is kept in data_out/ as blender-scene.exr.
 **/
BOOST_AUTO_TEST_CASE(moya_blender_renders_a_scene_as_moya_renders_its_export_test) {
    const boost::filesystem::path directory = boost::filesystem::temp_directory_path() / boost::filesystem::unique_path("v3d_moya_blender_%%%%%%%%");
    boost::filesystem::create_directories(directory);
    const Run rendered = blender("data/blender/scene.blend --engine MOYA --render-output \"" + (directory / "blender_").string() + "\" --render-frame 1");
    const boost::filesystem::path picture = directory / "blender_0001.exr";
    BOOST_TEST_REQUIRE((rendered.succeeded && boost::filesystem::exists(picture)), rendered.printed);

    const boost::filesystem::path checkpoint = directory / "moya-checkpoint.exr";
    const Run run = moya("--file data/blender/scene.usda --output \"" + (directory / "moya.exr").string() + "\" --checkpoint \"" + checkpoint.string() + "\"");
    BOOST_TEST_REQUIRE(run.succeeded, run.printed);
    const film::Snapshot reference = checkpointed(checkpoint.string());

    film::Snapshot drawn = references::pictureIn(picture.string());
    const v3d::moya::colour::Config colours;
    const std::string blenders = colours.spaceOf("lin_rec709_scene");
    BOOST_TEST_REQUIRE(!blenders.empty());
    const std::expected<v3d::moya::colour::Transform, v3d::type::Failure> toFilm = colours.input(blenders);
    BOOST_TEST_REQUIRE(toFilm.has_value(), (toFilm ? std::string() : toFilm.error().describe()));
    toFilm->apply(drawn.values.data(), drawn.values.size() / drawn.stride, drawn.stride);

    BOOST_TEST_REQUIRE((drawn.resolution == reference.resolution));
    const film::Furthest furthest = film::furthest(drawn, reference);
    const float apart = references::apart(drawn, reference);
    const bool alike = furthest.sigmas < references::kAllowed && furthest.unmeasured == 0U && apart < references::kAllowed;
    BOOST_TEST(alike, "pixel " << furthest.pixel.x << ", " << furthest.pixel.y << " lies " << furthest.sigmas << " errors away, and the picture " << apart);
    if (!alike) {
        boost::filesystem::create_directories("data_out");
        boost::filesystem::copy_file(picture, "data_out/blender-scene.exr", boost::filesystem::copy_options::overwrite_existing);
    }
    boost::system::error_code ignored;
    boost::filesystem::remove_all(directory, ignored);
}

#endif
