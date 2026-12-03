/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/log/Logger.h>
#include <api/rib/Reader.h>
#include <api/type/Failure.h>
#include <moya/libmoya/colour/Config.h>
#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/device/Device.h>
#include <moya/libmoya/device/Devices.h>
#include <moya/libmoya/device/gpu/HipDevice.h>
#include <moya/libmoya/integrate/Render.h>
#include <moya/libmoya/output/Output.h>
#include <moya/libmoya/output/Outputs.h>
#include <moya/libmoya/ri/SceneClient.h>
#include <moya/libmoya/scene/Kinds.h>
#include <moya/libmoya/scene/Scene.h>

#include <cstdint>
#include <cstdlib>
#include <expected>
#include <fstream>
#include <ios>
#include <iterator>
#include <string>
#include <vector>

#include <boost/filesystem.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>

#include "Hip.h"

namespace v3d::moya::tracing::hip {
namespace {

/** The scene each device renders, from the suite's data, which names no output of its own. **/
const char * const kScene = "reference-glass";

/** A file's bytes. **/
std::string bytesOf(const boost::filesystem::path & path) {
    std::ifstream stream(path.string(), std::ios::binary);
    return { std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>() };
}

/**
 * Runs the moya executable with the arguments, from the suite's directory, and gives what the run
 * added to the log, v3d.log in that directory, where moya writes its log.
 *
 * @param succeeded set to whether moya exited with success
 **/
std::string logged(const std::string & arguments, bool * succeeded) {
    const boost::filesystem::path log("v3d.log");
    boost::system::error_code ignored;
    const std::uintmax_t before = boost::filesystem::exists(log) ? boost::filesystem::file_size(log, ignored) : 0;
    std::string command = "\"" + std::string(V3D_MOYA_EXECUTABLE) + "\" " + arguments;
#ifdef _WIN32
    // cmd.exe drops the first and last quote of a command that starts with one
    command = "\"" + command + "\"";
#endif
    // NOLINTNEXTLINE(bugprone-command-processor) - the case runs the real executable
    *succeeded = std::system(command.c_str()) == 0;
    std::ifstream stream(log.string(), std::ios::binary);
    stream.seekg(static_cast<std::streamoff>(before));
    return { std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>() };
}

/** The scene rendered on a device and written to a file, as moya.exe renders and writes it. **/
void written(v3d::moya::device::Device & on, const boost::filesystem::path & file) {
    const boost::shared_ptr<v3d::log::Logger> logger = boost::make_shared<v3d::log::Logger>();
    const v3d::moya::colour::Config config;
    v3d::moya::scene::Scene scene(v3d::moya::scene::kinds());
    v3d::moya::ri::SceneClient client(scene, logger);
    client.frame([&]() {
        scene.apply();
        const v3d::moya::integrate::Rendered rendered = v3d::moya::integrate::render(on, scene, logger, config, {});
        BOOST_REQUIRE_MESSAGE(rendered.has_value(), (rendered ? std::string() : rendered.error().describe()));
        const std::vector<v3d::moya::output::Output> outputs = v3d::moya::output::outputsWritten(scene, file.string(), std::string(kScene) + ".exr");
        BOOST_REQUIRE_EQUAL(outputs.size(), 1U);
        BOOST_REQUIRE(v3d::moya::output::write(outputs.front(), *rendered, config, logger).has_value());
    });
    v3d::rib::Reader reader(logger);
    const std::expected<void, v3d::type::Failure> read = reader.read("data/" + std::string(kScene) + ".rib", &client);
    BOOST_REQUIRE_MESSAGE(read.has_value(), (read ? std::string() : read.error().describe()));
}

// the devices open the GPU for a render that asks for it, and the CPU for one that asks for the CPU
BOOST_AUTO_TEST_CASE(moya_hip_devices_open_the_gpu_test) {
    v3d::moya::device::Devices devices;
    BOOST_TEST(devices.chosen(v3d::moya::device::Kind::Cpu).name() == "CPU");
    v3d::moya::device::Device & gpu = devices.chosen(v3d::moya::device::Kind::Gpu);
    BOOST_TEST(gpu.name().starts_with("HIP on "), gpu.name());
    BOOST_TEST(!devices.unopened().has_value());
    BOOST_TEST(&devices.chosen(v3d::moya::device::Kind::Gpu) == &gpu);
}

// moya.exe renders a reference scene on the device --device names, and on the one the scene's
// option names without it. Each picture holds the bytes of the same render on that device, and
// the log names the device
BOOST_AUTO_TEST_CASE(moya_hip_moya_renders_on_each_device_test) {
    const boost::filesystem::path directory = boost::filesystem::temp_directory_path();
    const boost::filesystem::path expectedCpu = directory / "v3d_moya_hip_choosing_cpu_expected.exr";
    const boost::filesystem::path expectedGpu = directory / "v3d_moya_hip_choosing_gpu_expected.exr";
    v3d::moya::device::CpuDevice host;
    written(host, expectedCpu);
    written(*opened(host), expectedGpu);
    BOOST_REQUIRE(!bytesOf(expectedCpu).empty());
    BOOST_REQUIRE(!bytesOf(expectedGpu).empty());
    // the two devices' pictures differ in some pixels, as HIP RT asks about the glass's cut-out
    // quad in another order, so each picture shows which device made it
    BOOST_REQUIRE(bytesOf(expectedCpu) != bytesOf(expectedGpu));

    struct Asked {
        const char * arguments;
        const char * device;
        boost::filesystem::path expected;
    };
    const boost::filesystem::path option = directory / "v3d_moya_hip_choosing.rib";
    {
        std::ofstream scene(option.string(), std::ios::binary);
        scene << "Option \"moya\" \"string device\" [\"gpu\"]\n" << bytesOf("data/" + std::string(kScene) + ".rib");
    }
    const std::string file = "--file data/" + std::string(kScene) + ".rib";
    const std::string optioned = "--file \"" + option.string() + "\"";
    for (const Asked & asked : { Asked { "--device cpu", "CPU", expectedCpu }, Asked { "--device gpu", "HIP on ", expectedGpu } }) {
        BOOST_TEST_CONTEXT(asked.arguments) {
            const boost::filesystem::path made = directory / "v3d_moya_hip_choosing_made.exr";
            bool succeeded = false;
            const std::string log = logged(file + " --silent " + asked.arguments + " --output \"" + made.string() + "\"", &succeeded);
            BOOST_TEST(succeeded);
            BOOST_TEST(log.find(std::string("s on ") + asked.device) != std::string::npos, log);
            BOOST_TEST(log.find("no GPU could be opened") == std::string::npos, log);
            BOOST_TEST((bytesOf(made) == bytesOf(asked.expected)));
        }
    }
    // the scene's option names the GPU, which --device cpu replaces
    for (const Asked & asked : { Asked { "", "HIP on ", expectedGpu }, Asked { "--device cpu", "CPU", expectedCpu } }) {
        BOOST_TEST_CONTEXT("the option, and " << asked.arguments) {
            const boost::filesystem::path made = directory / "v3d_moya_hip_choosing_made.exr";
            bool succeeded = false;
            const std::string log = logged(optioned + " --silent " + asked.arguments + " --output \"" + made.string() + "\"", &succeeded);
            BOOST_TEST(succeeded);
            BOOST_TEST(log.find(std::string("s on ") + asked.device) != std::string::npos, log);
            BOOST_TEST((bytesOf(made) == bytesOf(asked.expected)));
        }
    }
    boost::system::error_code ignored;
    for (const boost::filesystem::path & each : { expectedCpu, expectedGpu, option, directory / "v3d_moya_hip_choosing_made.exr" }) {
        boost::filesystem::remove(each, ignored);
    }
}

};  // namespace
};  // namespace v3d::moya::tracing::hip
