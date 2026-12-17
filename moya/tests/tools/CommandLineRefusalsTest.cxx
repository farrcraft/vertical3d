/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/tests/support/Runs.h>
#include <moya/tests/tools/Commands.h>

#include <string>
#include <vector>

#include <boost/test/unit_test.hpp>

namespace {

using v3d::moya::tracing::commands::kScene;
using v3d::moya::tracing::runs::moya;
using v3d::moya::tracing::runs::Run;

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

};  // namespace
