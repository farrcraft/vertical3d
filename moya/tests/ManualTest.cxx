/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/log/Logger.h>
#include <api/rib/Reader.h>
#include <api/type/Failure.h>
#include <moya/libmoya/colour/Config.h>
#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/integrate/Render.h>
#include <moya/libmoya/output/Output.h>
#include <moya/libmoya/output/Outputs.h>
#include <moya/libmoya/ri/SceneClient.h>
#include <moya/libmoya/scene/Kinds.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/Value.h>
#include <spdlog/common.h>

#include <algorithm>
#include <cstdint>
#include <expected>
#include <fstream>
#include <ios>
#include <iterator>
#include <regex>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include <boost/filesystem.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>

#include "Heard.h"

namespace v3d::moya::tracing {
namespace {

namespace integrate = v3d::moya::integrate;
namespace output = v3d::moya::output;
namespace scene = v3d::moya::scene;

/** The size every manual scene is rendered at. The whole manual then takes seconds. **/
constexpr int kWidth = 64;
constexpr int kHeight = 36;

/** The samples a pixel takes, whatever its scene names. The case looks for problems, not grain. **/
constexpr std::int32_t kSamples = 4;

/** A path in moya's form, with forward slashes. **/
std::string slashed(const boost::filesystem::path & path) {
    return path.generic_string();
}

/** Every RIB file under the manual, in order. **/
std::vector<boost::filesystem::path> manualScenes() {
    std::vector<boost::filesystem::path> scenes;
    for (const boost::filesystem::directory_entry & entry : boost::filesystem::recursive_directory_iterator(V3D_MOYA_MANUAL)) {
        if (boost::filesystem::is_regular_file(entry.path()) && entry.path().extension() == ".rib") {
            scenes.push_back(entry.path());
        }
    }
    std::sort(scenes.begin(), scenes.end());
    return scenes;
}

/**
 * A manual scene as a render of it reads it. The shaders directory beside the scene, when there is
 * one, comes first on the shader search path. A quoted string can be the bare name of a file in the
 * data directory beside the scene. It then names that file by its absolute path, since moya opens
 * an IES profile and an OpenVDB file as named.
 **/
std::string asRendered(const boost::filesystem::path & file) {
    std::ifstream stream(file.string(), std::ios::binary);
    std::string text((std::istreambuf_iterator<char>(stream)), std::istreambuf_iterator<char>());
    const boost::filesystem::path data = file.parent_path() / "data";
    if (boost::filesystem::is_directory(data)) {
        std::set<std::string> named;
        for (const boost::filesystem::directory_entry & entry : boost::filesystem::directory_iterator(data)) {
            named.insert(entry.path().filename().string());
        }
        static const std::regex kQuoted("\"([^\"\\n]*)\"");
        std::string replaced;
        std::sregex_iterator at(text.begin(), text.end(), kQuoted);
        std::string::const_iterator from = text.cbegin();
        for (; at != std::sregex_iterator(); ++at) {
            const std::smatch & match = *at;
            replaced.append(from, match[0].first);
            replaced.append(named.contains(match[1].str()) ? "\"" + slashed(data / match[1].str()) + "\"" : match[0].str());
            from = match[0].second;
        }
        replaced.append(from, text.cend());
        text = replaced;
    }
    const boost::filesystem::path shaders = file.parent_path() / "shaders";
    if (boost::filesystem::is_directory(shaders)) {
        text = "Option \"searchpath\" \"shader\" [\"" + slashed(shaders) + ":&\"]\n" + text;
    }
    return text;
}

/**
 * Every RIB file under the manual renders at a small size with nothing logged as a warning or an
 * error, and writes its picture. moya logs a warning for a request it does not read, a shader it
 * cannot find and a data file it cannot open. A change to moya that breaks a manual scene then
 * fails here, not when the manual's pictures are made again.
 *
 * Covers the base: 147080bc added the last manual scene before this case. Adding a request moya
 * does not read, FooBar 1, to focus.rib fails this case. Taking the shaders directory off the
 * search path fails it too, since moya then logs that stripes and ripple are RI's own shaders.
 **/
BOOST_AUTO_TEST_CASE(moya_manual_every_scene_renders_test) {
    const std::vector<boost::filesystem::path> scenes = manualScenes();
    BOOST_TEST_REQUIRE(!scenes.empty());
    const boost::filesystem::path scratch = boost::filesystem::temp_directory_path() / "v3d_moya_manual";
    boost::filesystem::create_directories(scratch);
    for (const boost::filesystem::path & file : scenes) {
        BOOST_TEST_CONTEXT(file.string()) {
            const boost::filesystem::path copy = scratch / file.filename();
            const boost::filesystem::path picture = scratch / (file.stem().string() + ".png");
            boost::system::error_code ignored;
            boost::filesystem::remove(picture, ignored);
            {
                std::ofstream written(copy.string(), std::ios::binary);
                written << asRendered(file);
            }
            const boost::shared_ptr<v3d::log::Logger> logger = boost::make_shared<v3d::log::Logger>();
            const v3d::moya::handling::Heard heard(logger->get(), spdlog::level::warn);
            scene::Scene made(scene::kinds());
            ri::SceneClient client(made, logger);
            BOOST_TEST_REQUIRE(client.resolution(kWidth, kHeight));
            device::CpuDevice device;
            client.frame([&]() {
                made.apply();
                made.set(made.objects("options").front(), "samples", scene::Value::integer(kSamples));
                made.commit();
                made.apply();
                const integrate::Rendered rendered = integrate::render(device, made, logger, colour::Config());
                BOOST_TEST_REQUIRE(rendered.has_value(), (rendered ? std::string() : rendered.error().describe()));
                for (const output::Output & out : output::outputsWritten(made, picture.string(), picture.string())) {
                    const std::expected<void, v3d::type::Failure> wrote = output::write(out, *rendered, colour::Config(), logger);
                    BOOST_TEST(wrote.has_value(), (wrote ? std::string() : wrote.error().describe()));
                }
            });
            v3d::rib::Reader reader(logger);
            const std::expected<void, v3d::type::Failure> read = reader.read(copy.string(), &client);
            BOOST_TEST(read.has_value(), (read ? std::string() : read.error().describe()));
            std::ostringstream logged;
            for (const std::string & line : heard.lines()) {
                logged << line;
            }
            BOOST_TEST(logged.str().empty(), logged.str());
            BOOST_TEST((boost::filesystem::exists(picture) && boost::filesystem::file_size(picture) > 0U));
            boost::filesystem::remove(picture, ignored);
            boost::filesystem::remove(copy, ignored);
        }
    }
}

};  // namespace
};  // namespace v3d::moya::tracing
