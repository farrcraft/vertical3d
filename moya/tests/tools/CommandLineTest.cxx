/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/tests/support/Runs.h>

#include <cstddef>
#include <cstdint>
#include <fstream>
#include <ios>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

#include <boost/filesystem.hpp>
#include <boost/test/unit_test.hpp>

namespace {

using v3d::moya::tracing::runs::moya;
using v3d::moya::tracing::runs::Run;

/** The scene every case reads, from the suite's data. **/
const char * const kScene = "--file data/raytrace-spheres.rib";

/** A stage of a wall that fills its camera's view, lit by a distant light. **/
const char * const kLitWall = R"(def Camera "camera" {
}
def Mesh "wall" {
    uniform token subdivisionScheme = "none"
    point3f[] points = [(-100, -100, -10), (100, -100, -10), (100, 100, -10), (-100, 100, -10)]
    int[] faceVertexCounts = [4]
    int[] faceVertexIndices = [0, 1, 2, 3]
}
def DistantLight "sun" {
    float inputs:intensity = 1
}
)";

// --scene and --hits each replace the render, so they are refused together
BOOST_AUTO_TEST_CASE(moya_command_line_refuses_scene_with_hits_test) {
    const Run run = moya(std::string(kScene) + " --scene --hits");
    BOOST_TEST(!run.succeeded);
    BOOST_TEST(run.printed.find("--scene and --hits cannot be given together") != std::string::npos, run.printed);
}

// a size is refused with --scene or --hits, which take the scene's own Format, rather than ignored
BOOST_AUTO_TEST_CASE(moya_command_line_refuses_render_options_with_scene_or_hits_test) {
    const std::vector<std::string> options { "--width 64", "--height 64" };
    for (const std::string mode : { "--scene", "--hits" }) {
        for (const std::string & option : options) {
            std::string arguments = kScene;
            arguments.append(" ").append(mode).append(" ").append(option);
            const Run run = moya(arguments);
            BOOST_TEST(!run.succeeded, mode << " " << option);
            const std::string expected = option.substr(0, option.find(' ')) + " cannot be given with " + mode;
            BOOST_TEST(run.printed.find(expected) != std::string::npos, mode << " " << option << ": " << run.printed);
        }
    }
}

// --scene prints and writes no file, so an --output is refused. --hits writes an EXR file and a
// render an EXR or a PNG file, so an output of another kind is refused
BOOST_AUTO_TEST_CASE(moya_command_line_refuses_an_output_the_mode_cannot_write_test) {
    const Run scene = moya(std::string(kScene) + " --scene --output picture.exr");
    BOOST_TEST(!scene.succeeded);
    BOOST_TEST(scene.printed.find("--output cannot be given with --scene") != std::string::npos, scene.printed);

    const Run hits = moya(std::string(kScene) + " --hits --output hits.png");
    BOOST_TEST(!hits.succeeded);
    BOOST_TEST(hits.printed.find("--output has to name an .exr file with --hits") != std::string::npos, hits.printed);

    const Run rendered = moya(std::string(kScene) + " --output picture.tif");
    BOOST_TEST(!rendered.succeeded);
    BOOST_TEST(rendered.printed.find("--output has to name an .exr or a .png file") != std::string::npos, rendered.printed);
}

/** The command line's scene with displays before it, in the system's temporary directory. **/
boost::filesystem::path sceneDisplaying(const std::string & displays) {
    std::ifstream original("data/raytrace-spheres.rib", std::ios::binary);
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

// a side alone, or one the renderer cannot make, is refused rather than ignored
BOOST_AUTO_TEST_CASE(moya_command_line_refuses_a_size_it_cannot_use_test) {
    for (const std::string option : { "--width 16", "--height 12" }) {
        const Run run = moya(std::string(kScene) + " " + option);
        BOOST_TEST(!run.succeeded, option);
        BOOST_TEST(run.printed.find("--width and --height have to be given together") != std::string::npos, option << ": " << run.printed);
    }
    for (const std::string option : { "--width 0 --height 12", "--width 16 --height 65537" }) {
        const Run run = moya(std::string(kScene) + " " + option);
        BOOST_TEST(!run.succeeded, option);
        BOOST_TEST(run.printed.find("--width and --height have to be between 1 and 65536") != std::string::npos, option << ": " << run.printed);
    }
}

// the path tracer is moya's only renderer, so the options of the hiders and the option that
// chose the path tracer are refused, each by name
BOOST_AUTO_TEST_CASE(moya_command_line_refuses_the_options_of_the_hiders_test) {
    for (const std::string option : { "--paths", "--grid", "--bucket" }) {
        const std::string value = option == "--paths" ? "" : " 8";
        std::string arguments = kScene;
        arguments.append(" ").append(option).append(value);
        const Run run = moya(arguments);
        BOOST_TEST(!run.succeeded, option);
        BOOST_TEST(run.printed.find("'" + option + "'") != std::string::npos, option << ": " << run.printed);
    }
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
    BOOST_TEST(run.printed.find("Rendering scene file: data/raytrace-spheres.rib") != std::string::npos, run.printed);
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

// --scene and --hits render no picture, so they keep no checkpoint, and the interval and
// --resume need the file a checkpoint names
BOOST_AUTO_TEST_CASE(moya_command_line_refuses_checkpoints_it_cannot_keep_test) {
    for (const std::string mode : { "--scene", "--hits" }) {
        for (const std::string option : { "--checkpoint c.exr", "--checkpoint-interval 5", "--resume" }) {
            std::string arguments = kScene;
            arguments.append(" ").append(mode).append(" ").append(option);
            const Run run = moya(arguments);
            BOOST_TEST(!run.succeeded, mode << " " << option);
            const std::string expected = "cannot be given with " + mode + ", which renders no picture";
            BOOST_TEST(run.printed.find(expected) != std::string::npos, mode << " " << option << ": " << run.printed);
        }
    }
    for (const std::string option : { "--checkpoint-interval 5", "--resume" }) {
        const Run run = moya(std::string(kScene) + " " + option);
        BOOST_TEST(!run.succeeded, option);
        BOOST_TEST(run.printed.find("needs --checkpoint") != std::string::npos, option << ": " << run.printed);
    }
    const Run below = moya(std::string(kScene) + " --checkpoint c.exr --checkpoint-interval -1");
    BOOST_TEST(!below.succeeded);
    BOOST_TEST(below.printed.find("--checkpoint-interval cannot be below zero") != std::string::npos, below.printed);
}

// --denoise denoises the path tracer's picture. It is refused with --scene, which renders none,
// and with --maketexture, which reads no scene
BOOST_AUTO_TEST_CASE(moya_command_line_refuses_denoise_without_a_render_test) {
    const Run scene = moya(std::string(kScene) + " --scene --denoise");
    BOOST_TEST(!scene.succeeded);
    BOOST_TEST(scene.printed.find("--denoise cannot be given with --scene, which renders no picture") != std::string::npos, scene.printed);
    const Run texture = moya("--maketexture a.png a.tx --denoise");
    BOOST_TEST(!texture.succeeded);
    BOOST_TEST(texture.printed.find("--denoise cannot be given with --maketexture") != std::string::npos, texture.printed);
}

// --device names cpu or gpu. It is refused with --scene, which renders nothing, and with
// --maketexture, which reads no scene
BOOST_AUTO_TEST_CASE(moya_command_line_refuses_a_device_it_cannot_use_test) {
    const Run other = moya(std::string(kScene) + " --device tpu");
    BOOST_TEST(!other.succeeded);
    BOOST_TEST(other.printed.find("--device has to be cpu or gpu") != std::string::npos, other.printed);
    const Run scene = moya(std::string(kScene) + " --scene --device cpu");
    BOOST_TEST(!scene.succeeded);
    BOOST_TEST(scene.printed.find("--device cannot be given with --scene, which renders nothing") != std::string::npos, scene.printed);
    const Run texture = moya("--maketexture a.png a.tx --device cpu");
    BOOST_TEST(!texture.succeeded);
    BOOST_TEST(texture.printed.find("--device cannot be given with --maketexture") != std::string::npos, texture.printed);
}

// --gpu names a back end, with an optional index after a colon. It is refused with --scene, which
// renders nothing, and with --maketexture, which reads no scene
BOOST_AUTO_TEST_CASE(moya_command_line_refuses_a_gpu_it_cannot_use_test) {
    for (const char * const other : { "optix", "cuda:", "hip:one" }) {
        const Run named = moya(std::string(kScene) + " --gpu " + other);
        BOOST_TEST(!named.succeeded, other);
        BOOST_TEST(named.printed.find("--gpu has to be cuda or hip, with an optional index after a colon") != std::string::npos, named.printed);
    }
    const Run scene = moya(std::string(kScene) + " --scene --gpu cuda");
    BOOST_TEST(!scene.succeeded);
    BOOST_TEST(scene.printed.find("--gpu cannot be given with --scene, which renders nothing") != std::string::npos, scene.printed);
    const Run texture = moya("--maketexture a.png a.tx --gpu hip");
    BOOST_TEST(!texture.succeeded);
    BOOST_TEST(texture.printed.find("--gpu cannot be given with --maketexture") != std::string::npos, texture.printed);
}

/**
 * Runs moya as moya() does, and gives what the run added to the log, v3d.log in the suite's
 * directory, where moya writes its log.
 **/
std::string logged(const std::string & arguments, Run * run) {
    const boost::filesystem::path log("v3d.log");
    boost::system::error_code ignored;
    const std::uintmax_t before = boost::filesystem::exists(log) ? boost::filesystem::file_size(log, ignored) : 0;
    *run = moya(arguments);
    std::ifstream stream(log.string(), std::ios::binary);
    stream.seekg(static_cast<std::streamoff>(before));
    return { std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>() };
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

/** A file's bytes. **/
std::string bytesOf(const boost::filesystem::path & path) {
    std::ifstream stream(path.string(), std::ios::binary);
    return { std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>() };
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

// --threads names a whole number above zero. It is refused with --scene, which renders nothing,
// and with --maketexture, which reads no scene
BOOST_AUTO_TEST_CASE(moya_command_line_refuses_a_thread_count_it_cannot_use_test) {
    for (const char * const count : { "0", "four", "2.5", "+2", "4x" }) {
        const Run run = moya(std::string(kScene) + " --threads " + count);
        BOOST_TEST(!run.succeeded, count);
        BOOST_TEST(run.printed.find("--threads has to be a whole number above 0") != std::string::npos, count << ": " << run.printed);
    }
    const Run scene = moya(std::string(kScene) + " --scene --threads 2");
    BOOST_TEST(!scene.succeeded);
    BOOST_TEST(scene.printed.find("--threads cannot be given with --scene, which renders nothing") != std::string::npos, scene.printed);
    const Run texture = moya("--maketexture a.png a.tx --threads 2");
    BOOST_TEST(!texture.succeeded);
    BOOST_TEST(texture.printed.find("--threads cannot be given with --maketexture") != std::string::npos, texture.printed);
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
    const Run run = moya("--maketexture data/blocks.png \"" + made.string() + "\" --swrap periodic --twrap clamp --filter gaussian --swidth 2 --twidth 2");
    BOOST_TEST(run.succeeded, run.printed);
    BOOST_TEST((boost::filesystem::exists(made) && boost::filesystem::file_size(made) > 0U));
    boost::filesystem::remove(made, ignored);

    const Run absent = moya("--maketexture data/absent.png \"" + made.string() + "\"");
    BOOST_TEST(!absent.succeeded);
    BOOST_TEST(absent.printed.find("error making the texture - ") != std::string::npos, absent.printed);
}

// --maketexture reads no scene, names two files, and is the only mode its options go with
BOOST_AUTO_TEST_CASE(moya_command_line_refuses_maketexture_options_it_cannot_use_test) {
    const Run file = moya(std::string(kScene) + " --maketexture a.png a.tx");
    BOOST_TEST(!file.succeeded);
    BOOST_TEST(file.printed.find("--file cannot be given with --maketexture") != std::string::npos, file.printed);

    const Run one = moya("--maketexture a.png");
    BOOST_TEST(!one.succeeded);
    BOOST_TEST(one.printed.find("--maketexture names two files") != std::string::npos, one.printed);

    for (const std::string option : { "--swrap clamp", "--twrap clamp", "--filter box", "--swidth 1", "--twidth 1", "--colorspace Raw" }) {
        const Run run = moya(std::string(kScene) + " " + option);
        BOOST_TEST(!run.succeeded, option);
        BOOST_TEST(run.printed.find("can only be given with --maketexture") != std::string::npos, option << ": " << run.printed);
    }

    const Run wrap = moya("--maketexture a.png a.tx --swrap mirror");
    BOOST_TEST(!wrap.succeeded);
    BOOST_TEST(wrap.printed.find("--swrap has to be black, clamp or periodic") != std::string::npos, wrap.printed);
    const Run filter = moya("--maketexture a.png a.tx --filter mitchell");
    BOOST_TEST(!filter.succeeded);
    BOOST_TEST(filter.printed.find("--filter has to be box") != std::string::npos, filter.printed);
    const Run width = moya("--maketexture a.png a.tx --swidth 0");
    BOOST_TEST(!width.succeeded);
    BOOST_TEST(width.printed.find("--swidth and --twidth have to be above zero and at most 64") != std::string::npos, width.printed);
}

/** A USD file holding a text, in the system's temporary directory. **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the file's name, then what it holds
boost::filesystem::path stageOf(const std::string & name, const std::string & text) {
    const boost::filesystem::path made = boost::filesystem::temp_directory_path() / ("v3d_moya_command_line_" + name + ".usda");
    std::ofstream written(made.string(), std::ios::binary);
    written << "#usda 1.0\n" << text;
    return made;
}

/** Whether a run printed a text, with what it printed as the message of a failed check. **/
void printedIn(const Run & run, const std::string & text) {
    BOOST_TEST(run.printed.find(text) != std::string::npos, "expected \"" << text << "\" in: " << run.printed);
}

// a stage with nothing in it renders through the delegate to the file named
BOOST_AUTO_TEST_CASE(moya_command_line_renders_an_empty_stage_test) {
    const boost::filesystem::path stage = stageOf("empty", "");
    const boost::filesystem::path picture = boost::filesystem::temp_directory_path() / "v3d_moya_command_line_empty.exr";
    boost::system::error_code ignored;
    boost::filesystem::remove(picture, ignored);

    const Run run = moya("--file \"" + stage.string() + "\" --width 8 --height 6 --output \"" + picture.string() + "\"");
    BOOST_TEST(run.succeeded, run.printed);
    printedIn(run, "with no settings prim and no camera");
    BOOST_TEST((boost::filesystem::exists(picture) && boost::filesystem::file_size(picture) > 0U));

    const Run described = moya("--file \"" + stage.string() + "\" --scene");
    BOOST_TEST(described.succeeded, described.printed);
    printedIn(described, "options \"options\"");

    for (const boost::filesystem::path & file : { stage, picture }) {
        boost::filesystem::remove(file, ignored);
    }
}

// a stage that cannot be opened fails with OpenUSD's reason
BOOST_AUTO_TEST_CASE(moya_command_line_fails_on_a_stage_it_cannot_open_test) {
    const boost::filesystem::path missing = boost::filesystem::temp_directory_path() / "v3d_moya_command_line_missing.usda";
    boost::system::error_code ignored;
    boost::filesystem::remove(missing, ignored);
    const Run absent = moya("--file \"" + missing.string() + "\"");
    BOOST_TEST(!absent.succeeded);
    printedIn(absent, "error reading usd file - could not open " + missing.string() + " as USD: ");

    const boost::filesystem::path broken = stageOf("broken", "def Xform \"unclosed\" {\n");
    const Run unread = moya("--file \"" + broken.string() + "\"");
    BOOST_TEST(!unread.succeeded);
    printedIn(unread, "error reading usd file - could not open " + broken.string() + " as USD: ");
    boost::filesystem::remove(broken, ignored);
}

// the settings prim is the one named, then the stage's renderSettingsPrimPath, then the first
// under /Render
BOOST_AUTO_TEST_CASE(moya_command_line_chooses_the_settings_prim_test) {
    std::string prims = "def Scope \"Render\" {\n";
    for (const char * const name : { "a", "b", "c" }) {
        prims.append("    def RenderSettings \"").append(name).append("\" {\n        int2 resolution = (8, 6)\n    }\n");
    }
    prims.append("}\n");
    const boost::filesystem::path first = stageOf("settings_first", prims);
    const boost::filesystem::path stated = stageOf("settings_stated", "(\n    renderSettingsPrimPath = \"/Render/b\"\n)\n" + prims);
    const std::string output = " --output \"" + (boost::filesystem::temp_directory_path() / "v3d_moya_command_line_settings.exr").string() + "\"";

    printedIn(moya("--file \"" + first.string() + "\"" + output), "with the settings prim /Render/a and no camera");
    printedIn(moya("--file \"" + stated.string() + "\"" + output), "with the settings prim /Render/b and no camera");
    printedIn(moya("--file \"" + stated.string() + "\" --settings /Render/c" + output), "with the settings prim /Render/c and no camera");

    const Run wrong = moya("--file \"" + stated.string() + "\" --settings /Render" + output);
    BOOST_TEST(!wrong.succeeded);
    printedIn(wrong, "--settings names /Render, which is no RenderSettings prim of the stage");
    const Run missing = moya("--file \"" + stated.string() + "\" --settings /Render/missing" + output);
    BOOST_TEST(!missing.succeeded);
    printedIn(missing, "--settings names /Render/missing, which is no RenderSettings prim of the stage");

    boost::system::error_code ignored;
    for (const boost::filesystem::path & file : { first, stated }) {
        boost::filesystem::remove(file, ignored);
    }
    boost::filesystem::remove(boost::filesystem::temp_directory_path() / "v3d_moya_command_line_settings.exr", ignored);
}

// the camera is the one named, then the settings prim's, then the stage's only one, and a stage
// of several cameras with none named fails with their paths
BOOST_AUTO_TEST_CASE(moya_command_line_chooses_the_camera_test) {
    const std::string cameras = "def Scope \"cams\" {\n    def Camera \"a\" {}\n    def Camera \"b\" {}\n}\n";
    const boost::filesystem::path only = stageOf("camera_only", "def Camera \"shot\" {}\n");
    const boost::filesystem::path several = stageOf("camera_several", cameras);
    const boost::filesystem::path given = stageOf("camera_given", cameras + "def RenderSettings \"settings\" {\n    rel camera = </cams/b>\n"
        "    int2 resolution = (8, 6)\n}\n");
    const std::string output = " --width 8 --height 6 --output \"" +
        (boost::filesystem::temp_directory_path() / "v3d_moya_command_line_camera.exr").string() + "\"";

    printedIn(moya("--file \"" + only.string() + "\"" + output), "and the camera /shot");
    printedIn(moya("--file \"" + given.string() + "\" --settings /settings" + output), "and the camera /cams/b");
    printedIn(moya("--file \"" + several.string() + "\" --camera /cams/a" + output), "and the camera /cams/a");

    const Run unnamed = moya("--file \"" + several.string() + "\"" + output);
    BOOST_TEST(!unnamed.succeeded);
    printedIn(unnamed, "the stage has 2 cameras and --camera names none of them: /cams/a /cams/b");

    const Run wrong = moya("--file \"" + several.string() + "\" --camera /cams" + output);
    BOOST_TEST(!wrong.succeeded);
    printedIn(wrong, "--camera names /cams, which is no Camera prim of the stage");
    const Run missing = moya("--file \"" + several.string() + "\" --camera /cams/missing" + output);
    BOOST_TEST(!missing.succeeded);
    printedIn(missing, "--camera names /cams/missing, which is no Camera prim of the stage");

    boost::system::error_code ignored;
    for (const boost::filesystem::path & file : { only, several, given }) {
        boost::filesystem::remove(file, ignored);
    }
    boost::filesystem::remove(boost::filesystem::temp_directory_path() / "v3d_moya_command_line_camera.exr", ignored);
}

// a range of frames renders through one delegate, each frame to a file with its number
BOOST_AUTO_TEST_CASE(moya_command_line_renders_a_range_of_frames_test) {
    const boost::filesystem::path stage = stageOf("frames", "");
    const boost::filesystem::path directory = boost::filesystem::temp_directory_path();
    std::vector<boost::filesystem::path> pictures;
    for (const char * const frame : { "0003", "0005", "0007" }) {
        pictures.push_back(directory / ("v3d_moya_command_line_frames." + std::string(frame) + ".exr"));
    }
    boost::system::error_code ignored;
    for (const boost::filesystem::path & picture : pictures) {
        boost::filesystem::remove(picture, ignored);
    }

    const Run run = moya("--file \"" + stage.string() + "\" --width 8 --height 6 --frame 3 --frame-count 3 --frame-inc 2 --output \"" +
        (directory / "v3d_moya_command_line_frames.exr").string() + "\"");
    BOOST_TEST(run.succeeded, run.printed);
    for (const char * const frame : { "0003", "0005", "0007" }) {
        printedIn(run, "Rendering frame " + std::string(frame));
    }
    for (const boost::filesystem::path & picture : pictures) {
        BOOST_TEST(boost::filesystem::exists(picture), picture.string());
        boost::filesystem::remove(picture, ignored);
    }
    boost::filesystem::remove(stage, ignored);
}

/**
 * The parameters of one object of a description moya printed, without the line that names it, or
 * empty when it printed no such object. Its lines end in LF, as Windows' CRLF is read as one.
 **/
std::string parametersIn(std::string printed, const std::string & object) {
    std::erase(printed, '\r');
    // an object's line starts a line, where a handle naming it is within one
    printed.insert(0, "\n");
    const std::size_t named = printed.find("\n" + object + "\n");
    if (named == std::string::npos) {
        return {};
    }
    const std::size_t start = named + object.size() + 2;
    std::size_t end = start;
    while (end < printed.size() && printed[end] == ' ') {
        end = printed.find('\n', end) + 1;
    }
    return printed.substr(start, end - start);
}

// a USD camera and a RIB file of the same camera make the same camera. RI's camera looks down +z
// and USD's down -z. A USD camera's screen is its aperture over its focal length
BOOST_AUTO_TEST_CASE(moya_command_line_a_camera_and_its_rib_file_make_the_same_camera_test) {
    const boost::filesystem::path stage = stageOf("camera_usd", R"(def Xform "World" {
    double3 xformOp:translate = (1, 2, 3)
    uniform token[] xformOpOrder = ["xformOp:translate"]
    def Camera "camera" {
        float horizontalAperture = 40
        float verticalAperture = 20
        float horizontalApertureOffset = 4
        float focalLength = 20
        float fStop = 2.8
        float focusDistance = 400
        float2 clippingRange = (0.5, 500)
        double shutter:open = -0.25
        double shutter:close = 0.25
    }
}
def RenderSettings "settings" {
    uniform int2 resolution = (400, 200)
}
)");
    const boost::filesystem::path rib = boost::filesystem::temp_directory_path() / "v3d_moya_command_line_camera_rib.rib";
    {
        std::ofstream written(rib.string(), std::ios::binary);
        written << "Format 400 200 1\n"
                   "Projection \"perspective\" \"fov\" [90]\n"
                   "ScreenWindow -0.8 1.2 -0.5 0.5\n"
                   "Clipping 0.5 500\n"
                   "DepthOfField 2.8 2 400\n"
                   "Shutter -0.25 0.25\n"
                   "Transform [1 0 0 0  0 1 0 0  0 0 -1 0  -1 -2 3 1]\n"
                   "WorldBegin\nWorldEnd\n";
    }

    const Run usd = moya("--file \"" + stage.string() + "\" --settings /settings --scene");
    BOOST_TEST(usd.succeeded, usd.printed);
    const Run ri = moya("--file \"" + rib.string() + "\" --scene");
    BOOST_TEST(ri.succeeded, ri.printed);
    const std::string camera = parametersIn(usd.printed, "camera \"/World/camera\"");
    BOOST_TEST(!camera.empty(), usd.printed);
    BOOST_TEST(camera == parametersIn(ri.printed, "camera \"camera\""));

    boost::system::error_code ignored;
    for (const boost::filesystem::path & file : { stage, rib }) {
        boost::filesystem::remove(file, ignored);
    }
}

// a USD mesh and subdivision surface and a RIB file of the same make the same mesh and
// subdivision, each named by the RIB file's identifier as by the prim's path, and placed alike
BOOST_AUTO_TEST_CASE(moya_command_line_a_mesh_and_its_rib_file_make_the_same_mesh_test) {
    const boost::filesystem::path stage = stageOf("mesh_usd", R"(def Xform "World" {
    double3 xformOp:translate = (1, 2, 3)
    uniform token[] xformOpOrder = ["xformOp:translate"]
    def Mesh "mesh" {
        uniform token subdivisionScheme = "none"
        point3f[] points = [(0, 0, 0), (1, 0, 0), (1, 1, 0), (0, 1, 0)]
        int[] faceVertexCounts = [4]
        int[] faceVertexIndices = [0, 1, 2, 3]
        normal3f[] normals = [(0, 0, 1), (0, 0, 1), (0, 0, 1), (0, 0, 1)] (interpolation = "varying")
        texCoord2f[] primvars:st = [(0, 0), (1, 0), (1, 1), (0, 1)] (interpolation = "faceVarying")
        color3f[] primvars:displayColor = [(1, 0, 0)]
        uniform bool doubleSided = 1
    }
}
def Mesh "surface" {
    point3f[] points = [(0, 0, 0), (1, 0, 0), (2, 0, 0), (0, 1, 0), (1, 1, 0), (2, 1, 0)]
    int[] faceVertexCounts = [4, 4]
    int[] faceVertexIndices = [0, 1, 4, 3, 1, 2, 5, 4]
    int[] creaseIndices = [0, 1, 2]
    int[] creaseLengths = [3]
    float[] creaseSharpnesses = [1, 2]
    int[] cornerIndices = [5]
    float[] cornerSharpnesses = [3]
    int[] holeIndices = [1]
    token interpolateBoundary = "edgeOnly"
    uniform bool doubleSided = 1
}
)");
    const boost::filesystem::path rib = boost::filesystem::temp_directory_path() / "v3d_moya_command_line_mesh_rib.rib";
    {
        std::ofstream written(rib.string(), std::ios::binary);
        written << "WorldBegin\n"
                   "Sides 2\n"
                   "AttributeBegin\n"
                   "Attribute \"identifier\" \"name\" [\"/World/mesh\"]\n"
                   "Translate 1 2 3\n"
                   "PointsPolygons [4] [0 1 2 3] \"P\" [0 0 0 1 0 0 1 1 0 0 1 0] \"varying normal N\" [0 0 1 0 0 1 0 0 1 0 0 1]\n"
                   "    \"facevarying float[2] st\" [0 0 1 0 1 1 0 1] \"constant color Cs\" [1 0 0]\n"
                   "AttributeEnd\n"
                   "AttributeBegin\n"
                   "Attribute \"identifier\" \"name\" [\"/surface\"]\n"
                   "SubdivisionMesh \"catmull-clark\" [4 4] [0 1 4 3 1 2 5 4] [\"crease\" \"crease\" \"corner\" \"hole\" \"interpolateboundary\"]\n"
                   "    [2 1 2 1 1 1 1 0 1 0] [0 1 1 2 5 1 2] [1 2 3] \"P\" [0 0 0 1 0 0 2 0 0 0 1 0 1 1 0 2 1 0]\n"
                   "AttributeEnd\n"
                   "WorldEnd\n";
    }

    const Run usd = moya("--file \"" + stage.string() + "\" --scene");
    BOOST_TEST(usd.succeeded, usd.printed);
    const Run ri = moya("--file \"" + rib.string() + "\" --scene");
    BOOST_TEST(ri.succeeded, ri.printed);
    for (const char * const object : { "mesh \"/World/mesh\"", "subdivision \"/surface\"" }) {
        const std::string made = parametersIn(usd.printed, object);
        BOOST_TEST(!made.empty(), usd.printed);
        BOOST_TEST(made == parametersIn(ri.printed, object));
    }
    // the RIB file's instances take its default material, and the stage's, bound to none, name none
    for (const char * const instance : { "instance \"/World/mesh\"", "instance \"/surface\"" }) {
        std::string made = parametersIn(usd.printed, instance);
        std::string ris = parametersIn(ri.printed, instance);
        BOOST_TEST(!made.empty(), usd.printed);
        for (std::string * parameters : { &made, &ris }) {
            const std::size_t material = parameters->find("    material handle");
            if (material != std::string::npos) {
                parameters->erase(material, parameters->find('\n', material) + 1 - material);
            }
        }
        BOOST_TEST(made == ris);
    }

    boost::system::error_code ignored;
    for (const boost::filesystem::path & file : { stage, rib }) {
        boost::filesystem::remove(file, ignored);
    }
}

// USD curves with normals, points and a sphere, and a RIB file of the same, make the same curves,
// points and sphere. RIB's curves are ribbons, as USD's are when they have normals.
BOOST_AUTO_TEST_CASE(moya_command_line_curves_points_and_a_sphere_and_their_rib_file_agree_test) {
    const boost::filesystem::path stage = stageOf("curves_usd", R"(def BasisCurves "hair" {
    uniform token type = "cubic"
    uniform token basis = "bspline"
    int[] curveVertexCounts = [4]
    point3f[] points = [(0, 0, 0), (1, 0, 0), (1, 1, 0), (0, 1, 0)]
    normal3f[] normals = [(0, 0, 1), (0, 0, 1)] (interpolation = "varying")
    float[] widths = [0.5] (interpolation = "constant")
}
def Points "points" {
    point3f[] points = [(0, 0, 0), (1, 0, 0)]
    float[] widths = [1, 2]
}
def Sphere "sphere" {
    double radius = 2
}
)");
    const boost::filesystem::path rib = boost::filesystem::temp_directory_path() / "v3d_moya_command_line_curves_rib.rib";
    {
        std::ofstream written(rib.string(), std::ios::binary);
        written << "WorldBegin\n"
                   "Basis \"b-spline\" 1 \"b-spline\" 1\n"
                   "Attribute \"identifier\" \"name\" [\"/hair\"]\n"
                   "Curves \"cubic\" [4] \"nonperiodic\" \"P\" [0 0 0 1 0 0 1 1 0 0 1 0] \"varying normal N\" [0 0 1 0 0 1]\n"
                   "    \"constantwidth\" [0.5]\n"
                   "Attribute \"identifier\" \"name\" [\"/points\"]\n"
                   "Points \"P\" [0 0 0 1 0 0] \"varying float width\" [1 2]\n"
                   "Attribute \"identifier\" \"name\" [\"/sphere\"]\n"
                   "Sphere 2 -2 2 360\n"
                   "WorldEnd\n";
    }

    const Run usd = moya("--file \"" + stage.string() + "\" --scene");
    BOOST_TEST(usd.succeeded, usd.printed);
    const Run ri = moya("--file \"" + rib.string() + "\" --scene");
    BOOST_TEST(ri.succeeded, ri.printed);
    for (const char * const object : { "curves \"/hair\"", "points \"/points\"", "sphere \"/sphere\"" }) {
        const std::string made = parametersIn(usd.printed, object);
        BOOST_TEST(!made.empty(), usd.printed);
        BOOST_TEST(made == parametersIn(ri.printed, object));
    }

    boost::system::error_code ignored;
    for (const boost::filesystem::path & file : { stage, rib }) {
        boost::filesystem::remove(file, ignored);
    }
}

// a USD point instancer and a RIB file of an object instanced at the same places make the same
// sphere and place it alike. The groups' names differ, as each client names its prototype.
BOOST_AUTO_TEST_CASE(moya_command_line_a_point_instancer_and_its_rib_file_agree_test) {
    const boost::filesystem::path stage = stageOf("instancer_usd", R"(def PointInstancer "trees" {
    rel prototypes = [</trees/tree>]
    int[] protoIndices = [0, 0]
    point3f[] positions = [(1, 0, 0), (2, 0, 0)]
    float3[] scales = [(1, 1, 1), (2, 2, 2)]
    def Sphere "tree" {
        double radius = 2
    }
}
)");
    const boost::filesystem::path rib = boost::filesystem::temp_directory_path() / "v3d_moya_command_line_instancer_rib.rib";
    {
        std::ofstream written(rib.string(), std::ios::binary);
        written << "WorldBegin\n"
                   "ObjectBegin \"tree\"\n"
                   "Attribute \"identifier\" \"name\" [\"/tree\"]\n"
                   "Sphere 2 -2 2 360\n"
                   "ObjectEnd\n"
                   "AttributeBegin\n"
                   "Attribute \"identifier\" \"name\" [\"/trees[0]\"]\n"
                   "Translate 1 0 0\n"
                   "ObjectInstance \"tree\"\n"
                   "AttributeEnd\n"
                   "AttributeBegin\n"
                   "Attribute \"identifier\" \"name\" [\"/trees[1]\"]\n"
                   "Translate 2 0 0\n"
                   "Scale 2 2 2\n"
                   "ObjectInstance \"tree\"\n"
                   "AttributeEnd\n"
                   "WorldEnd\n";
    }

    const Run usd = moya("--file \"" + stage.string() + "\" --scene");
    BOOST_TEST(usd.succeeded, usd.printed);
    const Run ri = moya("--file \"" + rib.string() + "\" --scene");
    BOOST_TEST(ri.succeeded, ri.printed);
    BOOST_TEST(ri.printed.find("instance \"/trees[0]\"") != std::string::npos, ri.printed);
    for (const char * const object : { "instance \"/trees[0]\"", "instance \"/trees[1]\"" }) {
        const std::string placed = parametersIn(usd.printed, object);
        BOOST_TEST(placed.find("transform matrix") != std::string::npos, usd.printed);
        const auto transformIn = [](const std::string & parameters) { return parameters.substr(parameters.find("transform matrix")); };
        BOOST_TEST(transformIn(placed) == transformIn(parametersIn(ri.printed, object)));
    }
    // the sphere is named by the prototype OpenUSD copies for the instancer
    std::string printed = usd.printed;
    std::erase(printed, '\r');
    const std::size_t sphere = printed.find("\nsphere \"/trees/tree/ForInstancer");
    BOOST_REQUIRE(sphere != std::string::npos);
    const std::string name = printed.substr(sphere + 1, printed.find('\n', sphere + 1) - sphere - 1);
    BOOST_TEST(parametersIn(printed, name) == parametersIn(ri.printed, "sphere \"/tree\""));

    boost::system::error_code ignored;
    for (const boost::filesystem::path & file : { stage, rib }) {
        boost::filesystem::remove(file, ignored);
    }
}

// a USD material of an image feeding OpenPBR's base colour, and a RIB file's Pattern and Bxdf of
// the same, make the same shaders, the material's surface and the connection between them
BOOST_AUTO_TEST_CASE(moya_command_line_a_material_and_its_rib_file_agree_test) {
    const std::string image = boost::filesystem::canonical("data/blocks.png").generic_string();
    const boost::filesystem::path stage = stageOf("material_usd", R"(def Mesh "wall" (
    prepend apiSchemas = ["MaterialBindingAPI"]
) {
    uniform token subdivisionScheme = "none"
    point3f[] points = [(0, 0, 0), (1, 0, 0), (1, 1, 0), (0, 1, 0)]
    int[] faceVertexCounts = [4]
    int[] faceVertexIndices = [0, 1, 2, 3]
    rel material:binding = </Looks/painted>
}
def Scope "Looks" {
    def Material "painted" {
        token outputs:mtlx:surface.connect = </Looks/painted/Surface.outputs:out>
        def Shader "Surface" {
            uniform token info:id = "ND_open_pbr_surface_surfaceshader"
            color3f inputs:base_color.connect = </Looks/painted/blocks.outputs:out>
            float inputs:specular_roughness = 0.4
            color3f inputs:coat_color = (0.5, 0.25, 1)
            token outputs:out
        }
        def Shader "blocks" {
            uniform token info:id = "ND_image_color3"
            asset inputs:file = @)" + image + R"(@
            color3f outputs:out
        }
    }
}
)");
    const boost::filesystem::path rib = boost::filesystem::temp_directory_path() / "v3d_moya_command_line_material_rib.rib";
    {
        std::ofstream written(rib.string(), std::ios::binary);
        written << "WorldBegin\n"
                   "AttributeBegin\n"
                   "Attribute \"identifier\" \"name\" [\"/wall\"]\n"
                   "Pattern \"ND_image_color3\" \"/Looks/painted/blocks\" \"string file\" [\""
                << image
                << "\"]\n"
                   "Bxdf \"ND_open_pbr_surface_surfaceshader\" \"/Looks/painted/Surface\" \"reference color base_color\" [\"/Looks/painted/blocks:out\"]\n"
                   "    \"float specular_roughness\" [0.4] \"color coat_color\" [0.5 0.25 1]\n"
                   "Polygon \"P\" [0 0 0 1 0 0 1 1 0 0 1 0]\n"
                   "AttributeEnd\n"
                   "WorldEnd\n";
    }

    const Run usd = moya("--file \"" + stage.string() + "\" --scene");
    BOOST_TEST(usd.succeeded, usd.printed);
    const Run ri = moya("--file \"" + rib.string() + "\" --scene");
    BOOST_TEST(ri.succeeded, ri.printed);
    for (const char * const object : { "shader \"/Looks/painted/Surface\"", "shader \"/Looks/painted/blocks\"" }) {
        const std::string made = parametersIn(usd.printed, object);
        BOOST_TEST(!made.empty(), usd.printed);
        BOOST_TEST(made == parametersIn(ri.printed, object));
    }
    // the two clients name a material and a connection differently, so each is read by its contents
    const std::string material = parametersIn(usd.printed, "material \"/Looks/painted\"");
    BOOST_TEST(material.find("    surface handle = shader \"/Looks/painted/Surface\"\n") != std::string::npos, usd.printed);
    const std::string fed = parametersIn(usd.printed, "connection \"/Looks/painted/Surface.base_color\"");
    BOOST_TEST(fed.find("    from handle = shader \"/Looks/painted/blocks\"\n") != std::string::npos, usd.printed);
    BOOST_TEST(ri.printed.find("    from handle = shader \"/Looks/painted/blocks\"") != std::string::npos, ri.printed);
    BOOST_TEST(parametersIn(usd.printed, "instance \"/wall\"").find("    material handle = material \"/Looks/painted\"\n") != std::string::npos, usd.printed);

    boost::system::error_code ignored;
    for (const boost::filesystem::path & file : { stage, rib }) {
        boost::filesystem::remove(file, ignored);
    }
}

// a USD rect light linked to one of two meshes, and a RIB file's RenderMan rect light that one
// mesh turns off with Illuminate, make the same light. RenderMan's light faces its +z, so the RIB
// file turns it round to face -z as UsdLux's does.
BOOST_AUTO_TEST_CASE(moya_command_line_a_light_and_its_rib_file_agree_test) {
    const boost::filesystem::path stage = stageOf("light_usd", R"(def RectLight "key" (
    prepend apiSchemas = ["ShapingAPI"]
) {
    double3 xformOp:translate = (1, 2, 3)
    uniform token[] xformOpOrder = ["xformOp:translate"]
    float inputs:intensity = 5
    float inputs:exposure = 1
    color3f inputs:color = (1, 0.5, 0.25)
    bool inputs:normalize = 1
    float inputs:shaping:cone:angle = 30
    float inputs:shaping:cone:softness = 0.25
    string lightGroup = "key"
    rel collection:lightLink:includes = [</a>]
    uniform bool collection:lightLink:includeRoot = 0
}
def Mesh "a" {
    uniform token subdivisionScheme = "none"
    point3f[] points = [(0, 0, 0), (1, 0, 0), (1, 1, 0)]
    int[] faceVertexCounts = [3]
    int[] faceVertexIndices = [0, 1, 2]
}
def Mesh "b" {
    uniform token subdivisionScheme = "none"
    point3f[] points = [(0, 0, 0), (1, 0, 0), (1, 1, 0)]
    int[] faceVertexCounts = [3]
    int[] faceVertexIndices = [0, 1, 2]
}
)");
    const boost::filesystem::path rib = boost::filesystem::temp_directory_path() / "v3d_moya_command_line_light_rib.rib";
    {
        std::ofstream written(rib.string(), std::ios::binary);
        written << "WorldBegin\n"
                   "TransformBegin\n"
                   "Attribute \"identifier\" \"name\" [\"/key\"]\n"
                   "Translate 1 2 3\n"
                   "Scale -1 -1 -1\n"
                   "Light \"PxrRectLight\" \"key\" \"float intensity\" [5] \"float exposure\" [1] \"color lightColor\" [1 0.5 0.25] \"int areaNormalize\" [1]\n"
                   "    \"float coneAngle\" [30] \"float coneSoftness\" [0.25] \"string lightGroup\" [\"key\"]\n"
                   "TransformEnd\n"
                   "AttributeBegin\n"
                   "Attribute \"identifier\" \"name\" [\"/a\"]\n"
                   "Polygon \"P\" [0 0 0 1 0 0 1 1 0]\n"
                   "AttributeEnd\n"
                   "AttributeBegin\n"
                   "Attribute \"identifier\" \"name\" [\"/b\"]\n"
                   "Illuminate \"key\" 0\n"
                   "Polygon \"P\" [0 0 0 1 0 0 1 1 0]\n"
                   "AttributeEnd\n"
                   "WorldEnd\n";
    }

    const Run usd = moya("--file \"" + stage.string() + "\" --scene");
    BOOST_TEST(usd.succeeded, usd.printed);
    const Run ri = moya("--file \"" + rib.string() + "\" --scene");
    BOOST_TEST(ri.succeeded, ri.printed);
    const std::string made = parametersIn(usd.printed, "rectLight \"/key\"");
    BOOST_TEST(made.find("    instances handle[1] = instance \"/a\"\n") != std::string::npos, usd.printed);
    BOOST_TEST(made == parametersIn(ri.printed, "rectLight \"/key\""));

    boost::system::error_code ignored;
    for (const boost::filesystem::path & file : { stage, rib }) {
        boost::filesystem::remove(file, ignored);
    }
}

// a USD volume of two OpenVDB fields and a RIB file's volume of the same grids make the same
// volume, fields and instance. RIB names a field by its grid, and USD by its prim's path
BOOST_AUTO_TEST_CASE(moya_command_line_a_volume_and_its_rib_file_agree_test) {
    const std::string grids = boost::filesystem::canonical("data/blender_fire.vdb").generic_string();
    const boost::filesystem::path stage = stageOf("volume_usd", R"(def Volume "fire" {
    double3 xformOp:translate = (1, 2, 3)
    uniform token[] xformOpOrder = ["xformOp:translate"]
    rel field:density = </fire/density>
    rel field:flame = </fire/flame>
    def OpenVDBAsset "density" {
        asset filePath = @)" + grids + R"(@
        token fieldName = "density"
    }
    def OpenVDBAsset "flame" {
        asset filePath = @)" + grids + R"(@
        token fieldName = "flame"
    }
}
)");
    const boost::filesystem::path rib = boost::filesystem::temp_directory_path() / "v3d_moya_command_line_volume_rib.rib";
    {
        std::ofstream written(rib.string(), std::ios::binary);
        written << "WorldBegin\n"
                   "AttributeBegin\n"
                   "Attribute \"identifier\" \"name\" [\"/fire\"]\n"
                   "Sides 1\n"
                   "Translate 1 2 3\n"
                   "Volume \"blobbydso:impl_openvdb\" [0 2 0 2 0 2] [0 0 0] \"constant string[2] blobbydso:stringargs\" [\""
                << grids
                << "\" \"density:fogvolume\"] \"varying float flame\" []\n"
                   "AttributeEnd\n"
                   "WorldEnd\n";
    }

    const Run usd = moya("--file \"" + stage.string() + "\" --scene");
    BOOST_TEST(usd.succeeded, usd.printed);
    const Run ri = moya("--file \"" + rib.string() + "\" --scene");
    BOOST_TEST(ri.succeeded, ri.printed);
    for (const std::string grid : { "density", "flame" }) {
        const std::string made = parametersIn(usd.printed, "openVDBAsset \"/fire/" + grid + "\"");
        BOOST_TEST(!made.empty(), usd.printed);
        BOOST_TEST(made == parametersIn(ri.printed, "openVDBAsset \"" + grid + "\""));
    }
    std::string volume = parametersIn(usd.printed, "volume \"/fire\"");
    BOOST_TEST(!volume.empty(), usd.printed);
    for (std::size_t at = volume.find("\"/fire/"); at != std::string::npos; at = volume.find("\"/fire/")) {
        volume.erase(at + 1, std::string("/fire/").size());
    }
    BOOST_TEST(volume == parametersIn(ri.printed, "volume \"/fire\""));
    // the RIB file's instance takes its default material, and the stage's, bound to none, has none
    std::string placed = parametersIn(usd.printed, "instance \"/fire\"");
    std::string ris = parametersIn(ri.printed, "instance \"/fire\"");
    BOOST_TEST(!placed.empty(), usd.printed);
    for (std::string * parameters : { &placed, &ris }) {
        const std::size_t material = parameters->find("    material handle");
        if (material != std::string::npos) {
            parameters->erase(material, parameters->find('\n', material) + 1 - material);
        }
    }
    BOOST_TEST(placed == ris);

    boost::system::error_code ignored;
    for (const boost::filesystem::path & file : { stage, rib }) {
        boost::filesystem::remove(file, ignored);
    }
}

// moya frames the settings prim's data window as a crop of its resolution, and its pixel aspect,
// or the one that makes the frame the camera's aperture under adjustPixelAspectRatio
BOOST_AUTO_TEST_CASE(moya_command_line_frames_the_settings_prims_data_window_test) {
    const std::string camera = "def Camera \"camera\" {\n    float horizontalAperture = 40\n    float verticalAperture = 20\n}\n";
    const boost::filesystem::path cropped = stageOf("framed_cropped", camera + R"(def RenderSettings "settings" {
    rel camera = </camera>
    uniform int2 resolution = (400, 200)
    uniform float pixelAspectRatio = 1.5
    uniform float4 dataWindowNDC = (0.25, 0, 1, 0.5)
}
)");
    const Run framed = moya("--file \"" + cropped.string() + "\" --settings /settings --scene");
    BOOST_TEST(framed.succeeded, framed.printed);
    const std::string options = parametersIn(framed.printed, "options \"options\"");
    // NDC's y rises from the bottom, and a crop window's falls from the top
    BOOST_TEST(options.find("    crop float[4] = 0.25 1 0.5 1\n") != std::string::npos, options);
    BOOST_TEST(options.find("    pixelAspect float = 1.5\n") != std::string::npos, options);
    BOOST_TEST(options.find("    resolution integer[2] = 400 200\n") != std::string::npos, options);

    const boost::filesystem::path adjusted = stageOf("framed_adjusted", camera + R"(def RenderSettings "settings" {
    rel camera = </camera>
    uniform int2 resolution = (200, 200)
    uniform token aspectRatioConformPolicy = "adjustPixelAspectRatio"
}
)");
    const Run pixel = moya("--file \"" + adjusted.string() + "\" --settings /settings --scene");
    BOOST_TEST(pixel.succeeded, pixel.printed);
    BOOST_TEST(parametersIn(pixel.printed, "options \"options\"").find("    pixelAspect float = 2\n") != std::string::npos, pixel.printed);
    BOOST_TEST(parametersIn(pixel.printed, "camera \"/camera\"").find("    screen float[4] = -0.4 0.4 -0.2 0.2\n") != std::string::npos, pixel.printed);

    const boost::filesystem::path empty = stageOf("framed_empty", R"(def RenderSettings "settings" {
    uniform int2 resolution = (8, 6)
    uniform float4 dataWindowNDC = (0.5, 0, 0.5, 1)
}
)");
    const Run nothing = moya("--file \"" + empty.string() + "\" --settings /settings --scene");
    BOOST_TEST(!nothing.succeeded);
    printedIn(nothing, "the settings prim /settings gives a dataWindowNDC that holds no pixel");

    boost::system::error_code ignored;
    for (const boost::filesystem::path & file : { cropped, adjusted, empty }) {
        boost::filesystem::remove(file, ignored);
    }
}

// a USD quad that slides over the shutter and one that deforms, and a RIB file's motion blocks of
// the same, make the same samples at the same times
BOOST_AUTO_TEST_CASE(moya_command_line_motion_and_its_rib_file_agree_test) {
    const boost::filesystem::path stage = stageOf("motion_usd", R"(def Xform "slide" {
    double3 xformOp:translate.timeSamples = { 0: (0, 0, 0), 1: (0.5, 0, 0) }
    uniform token[] xformOpOrder = ["xformOp:translate"]
    def Mesh "quad" {
        uniform token subdivisionScheme = "none"
        point3f[] points = [(-1.2, 0.1, 5), (-0.4, 0.1, 5), (-0.4, 0.8, 5), (-1.2, 0.8, 5)]
        int[] faceVertexCounts = [4]
        int[] faceVertexIndices = [0, 1, 2, 3]
    }
}
def Mesh "bend" {
    uniform token subdivisionScheme = "none"
    point3f[] points.timeSamples = { 0: [(0, 0, 5), (1, 0, 5), (1, 1, 5), (0, 1, 5)], 1: [(0, 0, 5), (1, 0, 5), (1, 1, 6), (0, 1, 6)] }
    int[] faceVertexCounts = [4]
    int[] faceVertexIndices = [0, 1, 2, 3]
}
def Camera "camera" {
    double shutter:open = 0
    double shutter:close = 1
}
def RenderSettings "settings" {
    rel camera = </camera>
}
)");
    const boost::filesystem::path rib = boost::filesystem::temp_directory_path() / "v3d_moya_command_line_motion_rib.rib";
    {
        std::ofstream written(rib.string(), std::ios::binary);
        written << "Shutter 0 1\n"
                   "WorldBegin\n"
                   "AttributeBegin\n"
                   "Attribute \"identifier\" \"name\" [\"/slide/quad\"]\n"
                   "MotionBegin [0 1]\n"
                   "Translate 0 0 0\n"
                   "Translate 0.5 0 0\n"
                   "MotionEnd\n"
                   "Polygon \"P\" [-1.2 0.1 5  -0.4 0.1 5  -0.4 0.8 5  -1.2 0.8 5]\n"
                   "AttributeEnd\n"
                   "AttributeBegin\n"
                   "Attribute \"identifier\" \"name\" [\"/bend\"]\n"
                   "MotionBegin [0 1]\n"
                   "Polygon \"P\" [0 0 5  1 0 5  1 1 5  0 1 5]\n"
                   "Polygon \"P\" [0 0 5  1 0 5  1 1 6  0 1 6]\n"
                   "MotionEnd\n"
                   "AttributeEnd\n"
                   "WorldEnd\n";
    }

    const Run usd = moya("--file \"" + stage.string() + "\" --settings /settings --scene");
    BOOST_TEST(usd.succeeded, usd.printed);
    const Run ri = moya("--file \"" + rib.string() + "\" --scene");
    BOOST_TEST(ri.succeeded, ri.printed);
    const auto transformIn = [](const std::string & parameters) { return parameters.substr(parameters.find("    transform matrix")); };
    const std::string slid = parametersIn(usd.printed, "instance \"/slide/quad\"");
    BOOST_TEST(slid.find("    transform matrix @ 0 = ") != std::string::npos, usd.printed);
    BOOST_TEST(transformIn(slid) == transformIn(parametersIn(ri.printed, "instance \"/slide/quad\"")));
    for (const char * const object : { "mesh \"/slide/quad\"", "mesh \"/bend\"" }) {
        const std::string made = parametersIn(usd.printed, object);
        BOOST_TEST(!made.empty(), usd.printed);
        BOOST_TEST(made == parametersIn(ri.printed, object));
    }
    BOOST_TEST(parametersIn(usd.printed, "mesh \"/bend\"").find("    P point[4] @ 0 = ") != std::string::npos, usd.printed);

    boost::system::error_code ignored;
    for (const boost::filesystem::path & file : { stage, rib }) {
        boost::filesystem::remove(file, ignored);
    }
}

// a USD product of the compositing scenes' channels makes the channels and outputs a RIB file of
// the same makes. They are values at the first hit with their filters, light path expressions and
// a Cryptomatte layer
BOOST_AUTO_TEST_CASE(moya_command_line_products_and_their_rib_file_agree_test) {
    const boost::filesystem::path stage = stageOf("products_usd", R"(def Camera "camera" {
}
def RenderSettings "settings" {
    rel camera = </camera>
    rel products = [</channels>, </crypto>]
}
def RenderProduct "channels" {
    token productName = "channels.exr"
    rel orderedVars = [</Vars/beauty>, </Vars/z>, </Vars/P>, </Vars/Nn>, </Vars/instance>, </Vars/face>, </Vars/near>, </Vars/far>, </Vars/facing>, </Vars/nearest>, </Vars/diffuse>, </Vars/key>]
}
def RenderProduct "crypto" {
    token productName = "crypto.exr"
    rel orderedVars = </Vars/CryptoObject>
    uniform token moya:precision = "float"
}
def Scope "Vars" {
    def RenderVar "beauty" {
        string sourceName = "Ci"
    }
    def RenderVar "z" {
        uniform token dataType = "float"
        string sourceName = "depth"
    }
    def RenderVar "P" {
        uniform token dataType = "point3f"
        string sourceName = "position"
    }
    def RenderVar "Nn" {
        uniform token dataType = "normal3f"
        string sourceName = "normal"
    }
    def RenderVar "instance" {
        uniform token dataType = "float"
        string sourceName = "instance"
    }
    def RenderVar "face" {
        uniform token dataType = "float"
        string sourceName = "face"
    }
    def RenderVar "near" {
        uniform token dataType = "float"
        string sourceName = "depth"
        uniform token moya:filter = "min"
    }
    def RenderVar "far" {
        uniform token dataType = "float"
        string sourceName = "depth"
        uniform token moya:filter = "max"
    }
    def RenderVar "facing" {
        uniform token dataType = "normal3f"
        string sourceName = "normal"
        uniform token moya:filter = "sum"
    }
    def RenderVar "nearest" {
        uniform token dataType = "point3f"
        string sourceName = "position"
        uniform token moya:filter = "closest"
    }
    def RenderVar "diffuse" {
        string sourceName = "C<.D>.*"
        uniform token sourceType = "lpe"
        uniform int moya:denoise = 1
    }
    def RenderVar "key" {
        string sourceName = "C.*<L.'key'>"
        uniform token sourceType = "lpe"
    }
    def RenderVar "CryptoObject" {
        string sourceName = "crypto_object"
    }
}
)");
    const boost::filesystem::path rib = boost::filesystem::temp_directory_path() / "v3d_moya_command_line_products_rib.rib";
    {
        std::ofstream written(rib.string(), std::ios::binary);
        written << "DisplayChannel \"float z\"\n"
                   "DisplayChannel \"point P\"\n"
                   "DisplayChannel \"normal Nn\"\n"
                   "DisplayChannel \"float instance\"\n"
                   "DisplayChannel \"float face\"\n"
                   "DisplayChannel \"float near\" \"string source\" [\"float z\"] \"string filter\" [\"min\"]\n"
                   "DisplayChannel \"float far\" \"string source\" [\"float z\"] \"string filter\" [\"max\"]\n"
                   "DisplayChannel \"normal facing\" \"string source\" [\"normal Nn\"] \"string filter\" [\"sum\"]\n"
                   "DisplayChannel \"point nearest\" \"string source\" [\"point P\"] \"string filter\" [\"zmin\"]\n"
                   "DisplayChannel \"color diffuse\" \"string source\" [\"color lpe:C<.D>.*\"] \"int denoise\" [1]\n"
                   "DisplayChannel \"color key\" \"string source\" [\"color lpe:C.*<L.'key'>\"]\n"
                   "Display \"channels.exr\" \"openexr\" \"Ci,a,z,P,Nn,instance,face,near,far,facing,nearest,diffuse,key\"\n"
                   "SampleFilter \"PxrCryptomatte\" \"objects\" \"string filename\" [\"crypto.exr\"] \"string layer\" [\"Name\"]\n"
                   "WorldBegin\n"
                   "WorldEnd\n";
    }

    const Run usd = moya("--file \"" + stage.string() + "\" --settings /settings --scene");
    BOOST_TEST(usd.succeeded, usd.printed);
    const Run ri = moya("--file \"" + rib.string() + "\" --scene");
    BOOST_TEST(ri.succeeded, ri.printed);
    for (const char * const name : { "z", "P", "Nn", "instance", "face", "near", "far", "facing", "nearest", "diffuse", "key", "CryptoObject" }) {
        const std::string object = "channel \"" + std::string(name) + "\"";
        const std::string made = parametersIn(usd.printed, object);
        BOOST_TEST(!made.empty(), usd.printed);
        BOOST_TEST(made == parametersIn(ri.printed, object), name);
    }
    // the RIB client names an output by its file, and the delegate by its product's path
    const std::string channels = parametersIn(usd.printed, "output \"/channels\"");
    BOOST_TEST(!channels.empty(), usd.printed);
    BOOST_TEST(channels == parametersIn(ri.printed, "output \"channels.exr\""));
    const std::string crypto = parametersIn(usd.printed, "output \"/crypto\"");
    BOOST_TEST(!crypto.empty(), usd.printed);
    BOOST_TEST(crypto == parametersIn(ri.printed, "output \"crypto.exr\""));

    boost::system::error_code ignored;
    for (const boost::filesystem::path & file : { stage, rib }) {
        boost::filesystem::remove(file, ignored);
    }
}

// --denoise with a USD file writes the beauty denoised beside it
BOOST_AUTO_TEST_CASE(moya_command_line_denoises_a_stage_test) {
    const boost::filesystem::path stage = stageOf("denoised", R"(def Camera "camera" {
}
def RenderSettings "settings" {
    rel camera = </camera>
    int moya:samples = 1
}
)");
    const boost::filesystem::path picture = boost::filesystem::temp_directory_path() / "v3d_moya_command_line_denoised.exr";
    boost::system::error_code ignored;
    boost::filesystem::remove(picture, ignored);

    const Run run = moya("--file \"" + stage.string() + "\" --width 8 --height 6 --denoise --output \"" + picture.string() + "\"");
    BOOST_TEST(run.succeeded, run.printed);
    std::ifstream read(picture.string(), std::ios::binary);
    const std::string bytes((std::istreambuf_iterator<char>(read)), std::istreambuf_iterator<char>());
    BOOST_TEST(bytes.find("beauty_denoised") != std::string::npos);

    read.close();
    for (const boost::filesystem::path & file : { stage, picture }) {
        boost::filesystem::remove(file, ignored);
    }
}

// a stage renders on the device --device names, in place of the one the settings prim names, and
// the log names the device. A stage asked of the GPU renders on the GPU, or on the CPU, saying
// why, where no GPU opens
BOOST_AUTO_TEST_CASE(moya_command_line_renders_a_stage_on_the_device_asked_for_test) {
    const boost::filesystem::path stage = stageOf("device", std::string(kLitWall) + R"(def Scope "Render" {
    def RenderSettings "settings" {
        rel camera = </camera>
        int moya:samples = 1
        string moya:device = "gpu"
    }
}
)");
    const boost::filesystem::path written = boost::filesystem::temp_directory_path() / "v3d_moya_command_line_stage_device.exr";
    const std::string arguments = "--file \"" + stage.string() + "\" --width 8 --height 8 --output \"" + written.string() + "\"";

    Run cpu;
    const std::string onCpu = logged(arguments + " --device cpu", &cpu);
    BOOST_TEST(cpu.succeeded, cpu.printed);
    BOOST_TEST(onCpu.find("rendered frame") != std::string::npos, onCpu);
    BOOST_TEST(onCpu.find("s on CPU") != std::string::npos, onCpu);
    BOOST_TEST(onCpu.find("no GPU could be opened") == std::string::npos, onCpu);

    for (const std::string & asked : { std::string(" --device gpu"), std::string() }) {
        Run gpu;
        const std::string onGpu = logged(arguments + asked, &gpu);
        BOOST_TEST(gpu.succeeded, asked << ": " << gpu.printed);
        const bool opened = onGpu.find("s on HIP on ") != std::string::npos || onGpu.find("s on CUDA on ") != std::string::npos;
        const bool fell = onGpu.find("no GPU could be opened, so the CPU renders - ") != std::string::npos && onGpu.find("s on CPU") != std::string::npos;
        BOOST_TEST(opened != fell, asked << ": " << onGpu);
    }
    // hip:7 names a GPU no machine of the suite has, and a build without HIP opens none
    Run named;
    const std::string onNamed = logged(arguments + " --gpu hip:7", &named);
    BOOST_TEST(named.succeeded, named.printed);
    BOOST_TEST(onNamed.find("no GPU could be opened, so the CPU renders - ") != std::string::npos, onNamed);
    boost::system::error_code ignored;
    for (const boost::filesystem::path & file : { stage, written }) {
        boost::filesystem::remove(file, ignored);
    }
}

// --checkpoint with a USD file writes the checkpoint beside the picture, and --resume continues
// from it to the same picture
BOOST_AUTO_TEST_CASE(moya_command_line_resumes_a_stage_from_its_checkpoint_test) {
    const boost::filesystem::path stage = stageOf("checkpoint", std::string(kLitWall) + R"(def Scope "Render" {
    def RenderSettings "settings" {
        rel camera = </camera>
        int moya:samples = 4
    }
}
)");
    const boost::filesystem::path written = boost::filesystem::temp_directory_path() / "v3d_moya_command_line_stage_resumed.exr";
    const boost::filesystem::path kept = boost::filesystem::temp_directory_path() / "v3d_moya_command_line_stage_checkpoint.exr";
    boost::system::error_code ignored;
    boost::filesystem::remove(written, ignored);
    boost::filesystem::remove(kept, ignored);
    const std::string arguments = "--file \"" + stage.string() + "\" --width 8 --height 8 --output \"" + written.string() + "\" --checkpoint \"" +
        kept.string() + "\" --checkpoint-interval 0";
    const Run run = moya(arguments);
    BOOST_TEST(run.succeeded, run.printed);
    BOOST_TEST(boost::filesystem::exists(kept));
    const std::string picture = bytesOf(written);
    boost::filesystem::remove(written, ignored);
    const Run resumed = moya(arguments + " --resume");
    BOOST_TEST(resumed.succeeded, resumed.printed);
    BOOST_TEST((!picture.empty() && bytesOf(written) == picture));

    boost::filesystem::remove(kept, ignored);
    const Run unread = moya(arguments + " --resume");
    BOOST_TEST(!unread.succeeded, unread.printed);
    printedIn(unread, "error rendering the stage - cannot read the checkpoint " + kept.string());
    for (const boost::filesystem::path & file : { stage, written, kept }) {
        boost::filesystem::remove(file, ignored);
    }
}

// --hits with a USD file writes the stage's hit view in place of rendering it
BOOST_AUTO_TEST_CASE(moya_command_line_writes_a_stage_hit_view_test) {
    const boost::filesystem::path stage = stageOf("hits", std::string(kLitWall) + R"(def Scope "Render" {
    def RenderSettings "settings" {
        rel camera = </camera>
        int2 resolution = (8, 6)
    }
}
)");
    const boost::filesystem::path written = boost::filesystem::temp_directory_path() / "v3d_moya_command_line_stage_hits.exr";
    boost::system::error_code ignored;
    boost::filesystem::remove(written, ignored);
    const Run run = moya("--file \"" + stage.string() + "\" --hits --output \"" + written.string() + "\"");
    BOOST_TEST(run.succeeded, run.printed);
    BOOST_TEST(run.printed.find("Rendering scene file") == std::string::npos, run.printed);
    const std::string bytes = bytesOf(written);
    BOOST_TEST(bytes.find("depth") != std::string::npos);
    BOOST_TEST(bytes.find("instance") != std::string::npos);
    for (const boost::filesystem::path & file : { stage, written }) {
        boost::filesystem::remove(file, ignored);
    }
}

// what a USD file names is refused with a RIB file, and frames a USD file cannot render are
// refused with it
BOOST_AUTO_TEST_CASE(moya_command_line_refuses_options_the_file_cannot_take_test) {
    for (const std::string option : { "--settings /Render", "--camera /camera", "--frame 1", "--frame-count 2", "--frame-inc 1" }) {
        const Run run = moya(std::string(kScene) + " " + option);
        BOOST_TEST(!run.succeeded, option);
        printedIn(run, option.substr(0, option.find(' ')) + " can only be given with a USD file");
    }
    const boost::filesystem::path stage = stageOf("refused", "");
    const Run count = moya("--file \"" + stage.string() + "\" --frame-count 0");
    BOOST_TEST(!count.succeeded);
    printedIn(count, "--frame-count has to be at least 1");
    const Run step = moya("--file \"" + stage.string() + "\" --frame-inc 0");
    BOOST_TEST(!step.succeeded);
    printedIn(step, "--frame-inc has to be above zero");
    boost::system::error_code ignored;
    boost::filesystem::remove(stage, ignored);
}

};  // namespace
