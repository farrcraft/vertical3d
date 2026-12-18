/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "GpuChoosing.h"

#include <api/log/Logger.h>
#include <api/rib/Reader.h>
#include <api/type/Failure.h>
#include <moya/libmoya/colour/Config.h>
#include <moya/libmoya/device/Choosing.h>
#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/device/Device.h>
#include <moya/libmoya/device/Devices.h>
#include <moya/libmoya/device/gpu/GpuDevice.h>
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
#include <optional>
#include <string>
#include <vector>

#include <boost/filesystem.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>

namespace v3d::moya::tracing::cases {

namespace {

/** The scene each device renders, from the suite's data, which names no output of its own. **/
const char * const kScene = "reference-glass";

/** The RIB file of the scene each device renders. **/
const char * const kFile = "data/reference/reference-glass.rib";

/** An index no machine's back end has a GPU of. **/
const char * const kMissing = "64";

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
void written(device::Device & on, const boost::filesystem::path & file) {
    const boost::shared_ptr<v3d::log::Logger> logger = boost::make_shared<v3d::log::Logger>();
    const colour::Config config;
    scene::Scene scene(scene::kinds());
    ri::SceneClient client(scene, logger);
    client.frame([&]() {
        scene.apply();
        const integrate::Rendered rendered = integrate::render(on, scene, logger, config, {});
        BOOST_REQUIRE_MESSAGE(rendered.has_value(), (rendered ? std::string() : rendered.error().describe()));
        const std::vector<output::Output> outputs = output::outputsWritten(scene, file.string(), std::string(kScene) + ".exr");
        BOOST_REQUIRE_EQUAL(outputs.size(), 1U);
        BOOST_REQUIRE(output::write(outputs.front(), *rendered, config, logger).has_value());
    });
    v3d::rib::Reader reader(logger);
    const std::expected<void, v3d::type::Failure> read = reader.read(std::string(kFile), &client);
    BOOST_REQUIRE_MESSAGE(read.has_value(), (read ? std::string() : read.error().describe()));
}

/** The machine's choosing, with the GPU named. **/
device::Choosing choosing(const std::string & gpu) {
    device::Choosing out = device::Choosing::machine();
    out.gpu = gpu;
    return out;
}

};  // namespace

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the back end, then its devices' names
void theChosenGpuOpens(const std::string & backend, const std::string & named) {
    for (const std::string & gpu : { backend, backend + ":0" }) {
        BOOST_TEST_CONTEXT(gpu) {
            device::Devices devices(choosing(gpu));
            BOOST_TEST(devices.chosen(device::Kind::Cpu).name() == "CPU");
            device::Device & opened = devices.chosen(device::Kind::Gpu);
            BOOST_TEST(opened.name().starts_with(named), opened.name());
            BOOST_TEST(!devices.unopened().has_value());
            BOOST_TEST(&devices.chosen(device::Kind::Gpu) == &opened);
        }
    }
}

void anIndexTheMachineLacksRendersOnTheCpu(const std::string & backend) {
    device::Devices devices(choosing(backend + ":" + kMissing));
    BOOST_TEST(&devices.chosen(device::Kind::Gpu) == static_cast<device::Device *>(&devices.cpu()));
    const std::optional<v3d::type::Failure> unopened = devices.unopened();
    const std::string reason = unopened ? unopened->reason : std::string();
    BOOST_TEST(reason.find(std::string("no GPU of index ") + kMissing) != std::string::npos, reason);
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the back end, then its devices' names
void moyaRendersOnEachDevice(device::gpu::GpuDevice & gpu, const std::string & backend, const std::string & named) {
    const boost::filesystem::path directory = boost::filesystem::temp_directory_path();
    const std::string stem = "v3d_moya_" + backend + "_choosing";
    const boost::filesystem::path expectedCpu = directory / (stem + "_cpu_expected.exr");
    const boost::filesystem::path expectedGpu = directory / (stem + "_gpu_expected.exr");
    device::CpuDevice host;
    written(host, expectedCpu);
    written(gpu, expectedGpu);
    BOOST_REQUIRE(!bytesOf(expectedCpu).empty());
    BOOST_REQUIRE(!bytesOf(expectedGpu).empty());
    // the two devices' pictures differ in some pixels, as the GPU asks about the glass's cut-out
    // quad in another order, so each picture shows which device made it
    BOOST_REQUIRE(bytesOf(expectedCpu) != bytesOf(expectedGpu));

    struct Asked {
        std::string arguments;
        std::string device;
        boost::filesystem::path expected;
    };
    const boost::filesystem::path option = directory / (stem + ".rib");
    {
        std::ofstream scene(option.string(), std::ios::binary);
        scene << "Option \"moya\" \"string device\" [\"gpu\"]\n" << bytesOf(std::string(kFile));
    }
    const boost::filesystem::path made = directory / (stem + "_made.exr");
    const std::string chosen = " --gpu " + backend;
    const std::string file = "--file " + std::string(kFile);
    const std::string optioned = "--file \"" + option.string() + "\"";
    for (const Asked & asked : { Asked { "--device cpu", "CPU", expectedCpu }, Asked { "--device gpu" + chosen, named, expectedGpu } }) {
        BOOST_TEST_CONTEXT(asked.arguments) {
            bool succeeded = false;
            const std::string log = logged(file + " --silent " + asked.arguments + " --output \"" + made.string() + "\"", &succeeded);
            BOOST_TEST(succeeded);
            BOOST_TEST(log.find("s on " + asked.device) != std::string::npos, log);
            BOOST_TEST(log.find("no GPU could be opened") == std::string::npos, log);
            BOOST_TEST((bytesOf(made) == bytesOf(asked.expected)));
        }
    }
    // the scene's option names the GPU, which --device cpu replaces
    for (const Asked & asked : { Asked { chosen, named, expectedGpu }, Asked { "--device cpu" + chosen, "CPU", expectedCpu } }) {
        BOOST_TEST_CONTEXT("the option, and" << asked.arguments) {
            bool succeeded = false;
            const std::string log = logged(optioned + " --silent " + asked.arguments + " --output \"" + made.string() + "\"", &succeeded);
            BOOST_TEST(succeeded);
            BOOST_TEST(log.find("s on " + asked.device) != std::string::npos, log);
            BOOST_TEST((bytesOf(made) == bytesOf(asked.expected)));
        }
    }
    boost::system::error_code ignored;
    for (const boost::filesystem::path & each : { expectedCpu, expectedGpu, option, made }) {
        boost::filesystem::remove(each, ignored);
    }
}

void moyaRendersOnTheCpuWhenTheChosenGpuIsMissing(const std::string & backend) {
    const boost::filesystem::path made = boost::filesystem::temp_directory_path() / ("v3d_moya_" + backend + "_choosing_missing.exr");
    bool succeeded = false;
    const std::string log = logged("--file " + std::string(kFile) + " --silent --width 8 --height 8 --device gpu --gpu " + backend + ":" + kMissing +
        " --output \"" + made.string() + "\"", &succeeded);
    BOOST_TEST(succeeded);
    BOOST_TEST(log.find("no GPU could be opened, so the CPU renders") != std::string::npos, log);
    BOOST_TEST(log.find(std::string("no GPU of index ") + kMissing) != std::string::npos, log);
    BOOST_TEST(log.find("s on CPU") != std::string::npos, log);
    boost::system::error_code ignored;
    boost::filesystem::remove(made, ignored);
}

};  // namespace v3d::moya::tracing::cases
