/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/tests/support/Runs.h>
#include <moya/tests/tools/Commands.h>

#include <cstddef>
#include <fstream>
#include <ios>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

#include <boost/filesystem.hpp>
#include <boost/test/unit_test.hpp>

namespace {

using v3d::moya::tracing::commands::bytesOf;
using v3d::moya::tracing::commands::kScene;
using v3d::moya::tracing::commands::logged;
using v3d::moya::tracing::runs::moya;
using v3d::moya::tracing::runs::Run;

/** The command line's scene with displays before it, in the system's temporary directory. **/
boost::filesystem::path sceneDisplaying(const std::string & displays) {
    std::ifstream original("data/raytrace/raytrace-spheres.rib", std::ios::binary);
    const std::string body((std::istreambuf_iterator<char>(original)), std::istreambuf_iterator<char>());
    const boost::filesystem::path made = boost::filesystem::temp_directory_path() / "v3d_moya_command_line_displays.rib";
    std::ofstream written(made.string(), std::ios::binary);
    written << displays << body;
    return made;
}

/** Whether a file starts with the eight bytes every PNG file starts with. **/
bool isPng(const boost::filesystem::path & file) {
    std::ifstream stream(file.string(), std::ios::binary);
    std::string start(8, '\0');
    stream.read(start.data(), static_cast<std::streamsize>(start.size()));
    return stream.good() && start == "\x89PNG\r\n\x1a\n";
}

// a render writes every output the scene names, each in its own format, and --output replaces the
// first one's file
BOOST_AUTO_TEST_CASE(moya_command_line_writes_every_output_the_scene_names_test) {
    const boost::filesystem::path directory = boost::filesystem::temp_directory_path();
    const boost::filesystem::path first = directory / "v3d_moya_command_line_first.exr";
    const boost::filesystem::path second = directory / "v3d_moya_command_line_second.png";
    const boost::filesystem::path replaced = directory / "v3d_moya_command_line_replaced.png";
    boost::system::error_code ignored;
    for (const boost::filesystem::path & file : { first, second, replaced }) {
        boost::filesystem::remove(file, ignored);
    }
    const boost::filesystem::path scene = sceneDisplaying("Display \"" + first.generic_string() + "\" \"file\" \"rgba\"\n" + "Display \"+" +
        second.generic_string() + "\" \"file\" \"rgb\"\n");

    const Run both = moya("--file \"" + scene.string() + "\"");
    BOOST_TEST(both.succeeded, both.printed);
    BOOST_TEST((boost::filesystem::exists(first) && boost::filesystem::file_size(first) > 0U));
    BOOST_TEST(isPng(second));

    boost::filesystem::remove(first, ignored);
    boost::filesystem::remove(second, ignored);
    const Run output = moya("--file \"" + scene.string() + "\" --output \"" + replaced.string() + "\"");
    BOOST_TEST(output.succeeded, output.printed);
    BOOST_TEST(!boost::filesystem::exists(first));
    BOOST_TEST(isPng(replaced));
    BOOST_TEST(isPng(second));

    for (const boost::filesystem::path & file : { first, second, replaced, scene }) {
        boost::filesystem::remove(file, ignored);
    }
}

/** The width and height a PNG file's header holds, or zero when it holds none. **/
std::pair<unsigned int, unsigned int> pngSize(const boost::filesystem::path & file) {
    std::ifstream stream(file.string(), std::ios::binary);
    std::string header(24, '\0');
    stream.read(header.data(), static_cast<std::streamsize>(header.size()));
    if (!stream.good()) {
        return { 0U, 0U };
    }
    // the IHDR chunk follows the signature, and holds the width and height, each in four bytes
    // with the most significant first
    const auto side = [&header](std::size_t at) {
        unsigned int value = 0U;
        for (std::size_t index = at; index < at + 4U; ++index) {
            value = (value << 8U) | static_cast<unsigned char>(header[index]);
        }
        return value;
    };
    return { side(16U), side(20U) };
}

/**
 * --width and --height replace the size the scene's Format names.
 *
 * Passes before the change: the hiders took the same two options, and this case holds that the
 * path tracer keeps them.
 **/
BOOST_AUTO_TEST_CASE(moya_command_line_width_and_height_replace_the_format_test) {
    const boost::filesystem::path written = boost::filesystem::temp_directory_path() / "v3d_moya_command_line_sized.png";
    boost::system::error_code ignored;
    boost::filesystem::remove(written, ignored);
    const Run run = moya(std::string(kScene) + " --width 16 --height 12 --output \"" + written.string() + "\"");
    BOOST_TEST(run.succeeded, run.printed);
    const std::pair<unsigned int, unsigned int> size = pngSize(written);
    BOOST_TEST(size.first == 16U);
    BOOST_TEST(size.second == 12U);
    boost::filesystem::remove(written, ignored);
}

// a scene that names no output writes its beauty to an EXR file named after the scene, in the
// working directory, and --silent prints no progress line
BOOST_AUTO_TEST_CASE(moya_command_line_a_scene_with_no_output_writes_one_named_after_it_test) {
    const boost::filesystem::path written = boost::filesystem::current_path() / "raytrace-spheres.exr";
    boost::system::error_code ignored;
    boost::filesystem::remove(written, ignored);
    const Run run = moya(std::string(kScene) + " --silent");
    BOOST_TEST(run.succeeded, run.printed);
    BOOST_TEST((boost::filesystem::exists(written) && boost::filesystem::file_size(written) > 0U));
    BOOST_TEST(run.printed.find("Rendering scene file") == std::string::npos, run.printed);
    boost::filesystem::remove(written, ignored);
}

// a render writes the path tracer's picture as EXR, and says which scene it renders
BOOST_AUTO_TEST_CASE(moya_command_line_writes_the_picture_test) {
    const boost::filesystem::path written = boost::filesystem::temp_directory_path() / "v3d_moya_command_line_paths.exr";
    boost::system::error_code ignored;
    boost::filesystem::remove(written, ignored);
    const Run run = moya(std::string(kScene) + " --output \"" + written.string() + "\"");
    BOOST_TEST(run.succeeded, run.printed);
    BOOST_TEST((boost::filesystem::exists(written) && boost::filesystem::file_size(written) > 0U));
    BOOST_TEST(run.printed.find("Rendering scene file: data/raytrace/raytrace-spheres.rib") != std::string::npos, run.printed);
    boost::filesystem::remove(written, ignored);
}

// a render prints Pixar's notice even when silent, since moya reads RIB and is not RenderMan
// compliant
BOOST_AUTO_TEST_CASE(moya_command_line_a_render_prints_the_renderman_notice_test) {
    const boost::filesystem::path written = boost::filesystem::temp_directory_path() / "v3d_moya_command_line_notice.exr";
    boost::system::error_code ignored;
    const Run run = moya(std::string(kScene) + " --silent --output \"" + written.string() + "\"");
    BOOST_TEST(run.succeeded, run.printed);
    BOOST_TEST(run.printed.find("Copyright 1988, 1989, Pixar") != std::string::npos, run.printed);
    boost::filesystem::remove(written, ignored);
}

/**
 * A picture that cannot be written is named once the scene is read, and the render fails.
 *
 * Passes before the change: the hiders' handler reported an unwritten picture the same way, and
 * this case holds that a render through the path tracer still does.
 **/
BOOST_AUTO_TEST_CASE(moya_command_line_a_picture_it_cannot_write_fails_the_render_test) {
    const boost::filesystem::path written = boost::filesystem::temp_directory_path() / "v3d_moya_command_line_absent" / "picture.png";
    const Run run = moya(std::string(kScene) + " --silent --output \"" + written.string() + "\"");
    BOOST_TEST(!run.succeeded, run.printed);
    BOOST_TEST(run.printed.find("error writing the picture - cannot write " + written.string()) != std::string::npos, run.printed);
}

// a frame renders on the device --device names, in place of the one the scene's options name,
// and the log names the device that rendered. A frame asked of the GPU renders on the GPU, or on
// the CPU, saying why, where no GPU opens
BOOST_AUTO_TEST_CASE(moya_command_line_renders_on_the_device_asked_for_test) {
    const boost::filesystem::path written = boost::filesystem::temp_directory_path() / "v3d_moya_command_line_device.exr";
    const std::string scene = "--file \"" + sceneDisplaying("Option \"moya\" \"string device\" [\"gpu\"]\n").string() + "\"";
    const std::string picture = " --width 8 --height 8 --output \"" + written.string() + "\"";

    Run cpu;
    std::string arguments = scene;
    arguments.append(picture).append(" --device cpu");
    const std::string onCpu = logged(arguments, &cpu);
    BOOST_TEST(cpu.succeeded, cpu.printed);
    BOOST_TEST(onCpu.find("rendered 8 by 8 pixels in") != std::string::npos, onCpu);
    BOOST_TEST(onCpu.find("s on CPU") != std::string::npos, onCpu);
    BOOST_TEST(onCpu.find("no GPU could be opened") == std::string::npos, onCpu);

    for (const std::string & asked : { std::string(" --device gpu"), std::string() }) {
        Run gpu;
        arguments = scene;
        arguments.append(picture).append(asked);
        const std::string onGpu = logged(arguments, &gpu);
        BOOST_TEST(gpu.succeeded, asked << ": " << gpu.printed);
        const bool opened = onGpu.find("s on HIP on ") != std::string::npos || onGpu.find("s on CUDA on ") != std::string::npos;
        const bool fell = onGpu.find("no GPU could be opened, so the CPU renders - ") != std::string::npos && onGpu.find("s on CPU") != std::string::npos;
        BOOST_TEST(opened != fell, asked << ": " << onGpu);
    }
    boost::system::error_code ignored;
    boost::filesystem::remove(written, ignored);
}

// --checkpoint writes the checkpoint beside the picture. --resume continues from it, and
// a render it holds the end of writes the same picture again
BOOST_AUTO_TEST_CASE(moya_command_line_writes_and_resumes_a_checkpoint_test) {
    const boost::filesystem::path written = boost::filesystem::temp_directory_path() / "v3d_moya_command_line_resumed.exr";
    const boost::filesystem::path kept = boost::filesystem::temp_directory_path() / "v3d_moya_command_line_checkpoint.exr";
    boost::system::error_code ignored;
    boost::filesystem::remove(written, ignored);
    boost::filesystem::remove(kept, ignored);
    const std::string files = " --output \"" + written.string() + "\" --checkpoint \"" + kept.string() + "\"";
    const Run run = moya(std::string(kScene) + files);
    BOOST_TEST(run.succeeded, run.printed);
    BOOST_TEST(boost::filesystem::exists(kept));
    const std::string picture = bytesOf(written);
    boost::filesystem::remove(written, ignored);
    const Run resumed = moya(std::string(kScene) + files + " --resume");
    BOOST_TEST(resumed.succeeded, resumed.printed);
    BOOST_TEST((!picture.empty() && bytesOf(written) == picture));
    boost::filesystem::remove(written, ignored);
    boost::filesystem::remove(kept, ignored);
}

// --resume from a checkpoint that cannot be read names it once the scene is read, and the render
// fails
BOOST_AUTO_TEST_CASE(moya_command_line_a_checkpoint_it_cannot_read_fails_the_render_test) {
    const boost::filesystem::path written = boost::filesystem::temp_directory_path() / "v3d_moya_command_line_unresumed.exr";
    const boost::filesystem::path kept = boost::filesystem::temp_directory_path() / "v3d_moya_command_line_no_checkpoint.exr";
    boost::system::error_code ignored;
    boost::filesystem::remove(kept, ignored);
    const Run run = moya(std::string(kScene) + " --silent --output \"" + written.string() + "\" --checkpoint \"" + kept.string() + "\" --resume");
    BOOST_TEST(!run.succeeded, run.printed);
    BOOST_TEST(run.printed.find("error rendering the scene - cannot read the checkpoint " + kept.string()) != std::string::npos, run.printed);
    boost::filesystem::remove(written, ignored);
}

// --threads limits the render's threads, the log says to how many, and a picture is the same on
// one thread and on four
BOOST_AUTO_TEST_CASE(moya_command_line_renders_the_same_picture_on_any_count_of_threads_test) {
    const boost::filesystem::path written = boost::filesystem::temp_directory_path() / "v3d_moya_command_line_threads.exr";
    boost::system::error_code ignored;
    std::vector<std::string> pictures;
    for (const std::string count : { "1", "4" }) {
        boost::filesystem::remove(written, ignored);
        Run run;
        const std::string log = logged(std::string(kScene) + " --silent --width 32 --height 24 --threads " + count + " --output \"" + written.string() + "\"", &run);
        BOOST_TEST(run.succeeded, count << ": " << run.printed);
        const std::string limited = "rendering on at most " + count + (count == "1" ? " thread" : " threads");
        BOOST_TEST(log.find(limited) != std::string::npos, count << ": " << log);
        pictures.push_back(bytesOf(written));
    }
    BOOST_TEST(!pictures.front().empty());
    BOOST_TEST((pictures.front() == pictures.back()));
    boost::filesystem::remove(written, ignored);
}

/**
 * --hits writes an output named .exr in any case.
 *
 * Passes before the change: an output refused for its extension is possible only under the
 * check of --hits' output that the same change adds, and this case keeps that check from
 * refusing an upper-case extension.
 **/
BOOST_AUTO_TEST_CASE(moya_command_line_hits_writes_an_exr_named_in_any_case_test) {
    const boost::filesystem::path written = boost::filesystem::temp_directory_path() / "v3d_moya_command_line_hits.EXR";
    boost::system::error_code ignored;
    boost::filesystem::remove(written, ignored);
    const Run run = moya(std::string(kScene) + " --hits --output \"" + written.string() + "\"");
    BOOST_TEST(run.succeeded, run.printed);
    BOOST_TEST(boost::filesystem::exists(written));
    boost::filesystem::remove(written, ignored);
}

// --maketexture makes a tiled texture from an image, with the wrap modes and filter it is given
BOOST_AUTO_TEST_CASE(moya_command_line_maketexture_makes_a_texture_test) {
    const boost::filesystem::path made = boost::filesystem::temp_directory_path() / "v3d_moya_command_line_texture.tx";
    boost::system::error_code ignored;
    boost::filesystem::remove(made, ignored);
    const Run run = moya("--maketexture data/images/blocks.png \"" + made.string() + "\" --swrap periodic --twrap clamp --filter gaussian --swidth 2 --twidth 2");
    BOOST_TEST(run.succeeded, run.printed);
    BOOST_TEST((boost::filesystem::exists(made) && boost::filesystem::file_size(made) > 0U));
    boost::filesystem::remove(made, ignored);

    const Run absent = moya("--maketexture data/images/absent.png \"" + made.string() + "\"");
    BOOST_TEST(!absent.succeeded);
    BOOST_TEST(absent.printed.find("error making the texture - ") != std::string::npos, absent.printed);
}

};  // namespace
