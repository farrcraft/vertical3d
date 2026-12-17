/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/colour/Config.h>
#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/film/Snapshot.h>
#include <moya/libmoya/integrate/Built.h>
#include <moya/libmoya/integrate/Render.h>
#include <moya/libmoya/integrate/Session.h>
#include <moya/libmoya/scene/Declaration.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/Value.h>
#include <moya/tests/support/Staged.h>

#include <cstdint>
#include <cstring>
#include <functional>
#include <string>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/system/error_code.hpp>
#include <boost/test/unit_test.hpp>

namespace v3d::moya::tracing {
namespace {

namespace colour = v3d::moya::colour;
namespace device = v3d::moya::device;
namespace film = v3d::moya::film;
namespace integrate = v3d::moya::integrate;
namespace scene = v3d::moya::scene;

/** An edit of a scene whose objects have been applied. It commits nothing. **/
using Edit = std::function<void(Staged &)>;

/**
 * A material of an OpenPBR surface whose base colour an OSL node of the shader given feeds, and
 * that node in pattern.
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the name, then the shader
scene::Handle fed(Staged & staged, const std::string & name, const std::string & shader, scene::Handle & pattern) {
    scene::Scene & made = staged.made;
    const scene::Handle surface = made.create("shader", name + " surface");
    made.set(surface, "shader", scene::Value::string(Staged::kOpenPbr));
    pattern = made.create("shader", name);
    made.set(pattern, "shader", scene::Value::string(shader));
    made.set(pattern, "language", scene::Value::string("osl"));
    const scene::Handle connection = made.create("connection", name + " into base_color");
    made.set(connection, "from", scene::Value::handle(pattern));
    made.set(connection, "to", scene::Value::handle(surface));
    made.set(connection, "input", scene::Value::string("base_color"));
    made.set(connection, "output", scene::Value::string("Cout"));
    const scene::Handle out = made.create("material", name);
    made.set(out, "surface", scene::Value::handle(surface));
    return out;
}

/**
 * Stages two quads under a dome, in a scene of two bounces and 64 samples, which four passes
 * take. The left one's base colour is the shader ramp's, of a gain declared on its node, and the
 * right one's is the shader in the file given. Everything is committed and nothing applied.
 **/
void lit(Staged & out, const std::string & right) {
    scene::Handle ramp;
    const scene::Handle ramped = fed(out, "ramped", V3D_MOYA_OSL_RAMP, ramp);
    scene::Handle tint;
    const scene::Value gain = scene::Value::number(0.5F);
    out.made.declare(ramp, scene::Declaration { .name = "gain", .type = gain.type(), .count = 1, .fallback = gain });
    out.made.set(ramp, "gain", gain);
    out.quad("left", { { -1.0F, -1.0F, 0.0F }, { 0.0F, -1.0F, 0.0F }, { 0.0F, 1.0F, 0.0F }, { -1.0F, 1.0F, 0.0F } }, ramped);
    out.quad("right", { { 0.0F, -1.0F, 0.0F }, { 1.0F, -1.0F, 0.0F }, { 1.0F, 1.0F, 0.0F }, { 0.0F, 1.0F, 0.0F } }, fed(out, "tinted", right, tint));
    out.light("domeLight", "sky", "");
    out.made.commit();
}

/** The picture of the scene with the edits made, rendered from nothing. **/
film::Snapshot fresh(const std::string & right, const Edit & edit) {
    Staged made(2, 64);
    lit(made, right);
    made.made.apply();
    if (edit) {
        edit(made);
        made.made.commit();
        made.made.apply();
    }
    device::CpuDevice device;
    return integrate::render(device, made.made, {}, colour::Config()).value();
}

/**
 * The picture of a session over the scene that takes one pass, then the edit, and samples to
 * its end, and the build that took the edit.
 **/
film::Snapshot edited(const std::string & right, const Edit & edit, integrate::Built & build) {
    Staged made(2, 64);
    lit(made, right);
    device::CpuDevice device;
    const colour::Config config;
    integrate::Session session(device, made.made, {}, config);
    BOOST_TEST_REQUIRE(session.advance().value());
    BOOST_TEST(session.passes() == 1U);
    edit(made);
    made.made.commit();
    session.edited();
    BOOST_TEST_REQUIRE(session.advance().value());
    build = session.lastBuild();
    while (session.advance().value()) {
    }
    BOOST_TEST(session.version() == made.made.version());
    return session.picture();
}

/** Whether two pictures hold the same samples and the same bytes in every channel. **/
bool sameBytes(const film::Snapshot & one, const film::Snapshot & other) {
    return one.values.size() == other.values.size() && one.samples == other.samples &&
        std::memcmp(one.values.data(), other.values.data(), one.values.size() * sizeof(float)) == 0;
}

/** A directory of the system's temporary one, emptied. **/
boost::filesystem::path emptied(const std::string & name) {
    const boost::filesystem::path out = boost::filesystem::temp_directory_path() / name;
    boost::system::error_code ignored;
    boost::filesystem::remove_all(out, ignored);
    boost::filesystem::create_directories(out);
    return out;
}

// a parameter of an OSL node changed while a session renders takes effect at the next pass, and
// compiles its own material alone, so the other material keeps its group
BOOST_AUTO_TEST_CASE(moya_osl_edit_a_parameter_takes_effect_between_passes_test) {
    const Edit gained = [](Staged & staged) { staged.made.set(*staged.made.find("shader", "ramped"), "gain", scene::Value::number(0.25F)); };
    const film::Snapshot want = fresh(V3D_MOYA_OSL_TINT, gained);
    BOOST_TEST(!sameBytes(want, fresh(V3D_MOYA_OSL_TINT, {})), "the gain changes the picture");

    integrate::Built build;
    BOOST_TEST(sameBytes(edited(V3D_MOYA_OSL_TINT, gained, build), want));
    BOOST_TEST(build.compiled == 1U);
    BOOST_TEST(build.madeSurfaces);
    BOOST_TEST(!build.madeFilm);
}

// a compiled shader written again is read again when the scene sets its node's shader, even to
// the path it held, and the session renders what a render of the new file renders
BOOST_AUTO_TEST_CASE(moya_osl_edit_a_shader_written_again_is_read_when_its_node_changes_test) {
    const boost::filesystem::path directory = emptied("v3d_osl_edited");
    const boost::filesystem::path file = directory / "pattern.oso";
    const std::string path = file.string();
    const Edit rewritten = [&](Staged & staged) {
        boost::filesystem::copy_file(V3D_MOYA_OSL_CONSTANT, file, boost::filesystem::copy_options::overwrite_existing);
        staged.made.set(*staged.made.find("shader", "tinted"), "shader", scene::Value::string(path));
    };
    boost::filesystem::copy_file(V3D_MOYA_OSL_TINT, file, boost::filesystem::copy_options::overwrite_existing);
    const film::Snapshot before = fresh(path, {});
    boost::filesystem::copy_file(V3D_MOYA_OSL_CONSTANT, file, boost::filesystem::copy_options::overwrite_existing);
    const film::Snapshot want = fresh(path, {});
    BOOST_TEST(!sameBytes(want, before), "the new file changes the picture");

    boost::filesystem::copy_file(V3D_MOYA_OSL_TINT, file, boost::filesystem::copy_options::overwrite_existing);
    integrate::Built build;
    BOOST_TEST(sameBytes(edited(path, rewritten, build), want));
    BOOST_TEST(build.compiled == 1U);

    boost::system::error_code ignored;
    boost::filesystem::remove_all(directory, ignored);
}

};  // namespace
};  // namespace v3d::moya::tracing
