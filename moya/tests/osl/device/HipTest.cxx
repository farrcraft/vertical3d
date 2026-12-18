/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/log/Logger.h>
#include <api/type/Failure.h>
#include <moya/libmoya/colour/Config.h>
#include <moya/libmoya/device/Choosing.h>
#include <moya/libmoya/device/Device.h>
#include <moya/libmoya/device/Devices.h>
#include <moya/libmoya/integrate/Session.h>
#include <moya/libmoya/scene/Declaration.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/Value.h>
#include <moya/tests/osl/support/Pictures.h>
#include <moya/tests/support/Heard.h>
#include <moya/tests/support/Staged.h>

#include <cstddef>
#include <fstream>
#include <ios>
#include <iterator>
#include <optional>
#include <string>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/system/error_code.hpp>
#include <boost/test/unit_test.hpp>

namespace {

namespace device = v3d::moya::device;
namespace integrate = v3d::moya::integrate;
namespace scene = v3d::moya::scene;
using v3d::moya::tracing::Staged;
using v3d::moya::tracing::osl::apart;
using v3d::moya::tracing::osl::Picture;
using v3d::moya::tracing::osl::rendered;

/** What moya.exe logs of a material whose OSL the device does not run. **/
constexpr const char * kWithout = "renders without its OSL, because the device runs no OSL";

/** The arguments that render on the HIP device. **/
constexpr const char * kOnHip = "--device gpu --gpu hip";

/** The devices of this machine, whose GPU is the HIP device's first. **/
device::Choosing hipChosen() {
    device::Choosing out = device::Choosing::machine();
    out.gpu = "hip";
    return out;
}

/** Whether a HIP device opens here, as moya.exe opens one, and why not when it does not. **/
boost::test_tools::assertion_result hipOpens(boost::unit_test::test_unit_id /* case */) {
    device::Devices devices(hipChosen());
    devices.chosen(device::Kind::Gpu);
    const std::optional<v3d::type::Failure> unopened = devices.unopened();
    boost::test_tools::assertion_result out(!unopened.has_value());
    if (unopened) {
        out.message() << "no HIP device opens: " << unopened->describe();
    }
    return out;
}

/** How many times a text holds another. **/
std::size_t mentions(const std::string & text, const std::string & part) {
    std::size_t out = 0;
    for (std::size_t at = text.find(part); at != std::string::npos; at = text.find(part, at + part.size())) {
        ++out;
    }
    return out;
}

/** A text with one part, which it holds once, replaced. **/
std::string replaced(const std::string & text, const std::string & part, const std::string & with) {
    BOOST_TEST_REQUIRE(mentions(text, part) == 1U, part);
    std::string out = text;
    return out.replace(out.find(part), part.size(), with);
}

// the HIP device runs no OSL. There the pattern of materials-osl gives its output's default and
// its OSL surface is diffuse, as a twin that writes the default in renders. The log names each
// material once. The CPU renders both shaders and names neither
BOOST_AUTO_TEST_CASE(moya_osl_the_hip_device_gives_each_groups_defaults_test, *boost::unit_test::precondition(hipOpens)) {
    std::string scene;
    {
        std::ifstream stream("data/materials/materials-osl.rib", std::ios::binary);
        scene.assign(std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>());
    }
    // the pattern's colour output defaults to black, and a surface MaterialX does not define is
    // diffuse, as an OSL surface is where no OSL runs
    std::string twin = replaced(scene, "Pattern \"data/osl/banded.osl\" \"bands\" \"float scale\" [4] \"color tint\" [0.2 0.4 0.8]\n", "");
    twin = replaced(twin, "\"reference color base_color\" [\"bands:Cout\"]", "\"color base_color\" [0 0 0]");
    twin = replaced(twin, "Bxdf \"data/osl/glazed.osl\" \"glazed\" \"float roughness\" [0.2]", "Bxdf \"ND_undefined_surface\" \"glazed\"");
    const boost::filesystem::path written = boost::filesystem::temp_directory_path() / boost::filesystem::unique_path("v3d_moya_osl_twin_%%%%%%%%.rib");
    {
        std::ofstream stream(written.string(), std::ios::binary);
        stream << twin;
    }

    const Picture hip = rendered("data/materials/materials-osl.rib", kOnHip);
    const Picture defaults = rendered(written.string(), kOnHip);
    const Picture cpu = rendered("data/materials/materials-osl.rib", "--device cpu");
    boost::system::error_code ignored;
    boost::filesystem::remove(written, ignored);

    // the left sphere's pattern and the right one's surface
    const std::size_t half = hip.width / 2U;
    BOOST_TEST(apart(hip, defaults, 0, half) == 0.0F);
    BOOST_TEST(apart(hip, defaults, half) == 0.0F);
    BOOST_TEST(apart(hip, cpu, 0, half) > 0.01F);
    BOOST_TEST(apart(hip, cpu, half) > 0.01F);
    BOOST_TEST(mentions(hip.logged, kWithout) == 2U, hip.logged);
    BOOST_TEST(mentions(defaults.logged, kWithout) == 0U, defaults.logged);
    BOOST_TEST(mentions(cpu.logged, kWithout) == 0U, cpu.logged);
}

// a session on the HIP device records, at every build, the material whose OSL it leaves out, and
// not one without OSL, and logs it at the first build alone
BOOST_AUTO_TEST_CASE(moya_osl_a_hip_session_names_each_material_without_its_osl_test, *boost::unit_test::precondition(hipOpens)) {
    Staged staged(2, 4);
    scene::Scene & made = staged.made;
    const scene::Handle surface = made.create("shader", "ramped surface");
    made.set(surface, "shader", scene::Value::string(Staged::kOpenPbr));
    const scene::Handle ramp = made.create("shader", "ramp");
    made.set(ramp, "shader", scene::Value::string(V3D_MOYA_OSL_RAMP));
    made.set(ramp, "language", scene::Value::string("osl"));
    const scene::Value gain = scene::Value::number(0.5F);
    made.declare(ramp, scene::Declaration { .name = "gain", .type = gain.type(), .count = 1, .fallback = gain });
    made.set(ramp, "gain", gain);
    const scene::Handle connection = made.create("connection", "ramp into base_color");
    made.set(connection, "from", scene::Value::handle(ramp));
    made.set(connection, "to", scene::Value::handle(surface));
    made.set(connection, "input", scene::Value::string("base_color"));
    made.set(connection, "output", scene::Value::string("Cout"));
    const scene::Handle ramped = made.create("material", "ramped");
    made.set(ramped, "surface", scene::Value::handle(surface));
    staged.quad("left", { { -1.0F, -1.0F, 0.0F }, { 0.0F, -1.0F, 0.0F }, { 0.0F, 1.0F, 0.0F }, { -1.0F, 1.0F, 0.0F } }, ramped);
    staged.quad("right", { { 0.0F, -1.0F, 0.0F }, { 1.0F, -1.0F, 0.0F }, { 1.0F, 1.0F, 0.0F }, { 0.0F, 1.0F, 0.0F } }, staged.material("plain", {}));
    staged.light("domeLight", "sky", "");
    made.commit();

    device::Devices devices(hipChosen());
    device::Device & hip = devices.chosen(device::Kind::Gpu);
    const boost::shared_ptr<v3d::log::Logger> logger = boost::make_shared<v3d::log::Logger>();
    const v3d::moya::handling::Heard heard(logger->get());
    const v3d::moya::colour::Config config;
    integrate::Session session(hip, made, logger, config);
    BOOST_TEST_REQUIRE(session.advance().value());
    BOOST_TEST(session.lastBuild().withoutOsl == std::vector<std::string> { "ramped" }, boost::test_tools::per_element());

    made.set(ramp, "gain", scene::Value::number(0.25F));
    made.commit();
    session.edited();
    BOOST_TEST_REQUIRE(session.advance().value());
    BOOST_TEST(session.lastBuild().compiled == 1U);
    BOOST_TEST(session.lastBuild().withoutOsl == std::vector<std::string> { "ramped" }, boost::test_tools::per_element());
    BOOST_TEST(heard.times(kWithout) == 1U);
    BOOST_TEST(heard.said("material ramped " + std::string(kWithout)));
}

};  // namespace
