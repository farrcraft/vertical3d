/*
 * Vertical3D
 * Copyright(c) 2022 Joshua Farr(josh@farrcraft.com)
 */

#include <api/colour/Config.h>
#include <api/log/Logger.h>
#include <api/rib/Sampling.h>
#include <api/rib/Reader.h>
#include <api/type/Failure.h>
#include <api/version/Version.h>
#include <moya/libmoya/device/Choosing.h>
#include <moya/libmoya/device/Device.h>
#include <moya/libmoya/device/Devices.h>
#include <moya/libmoya/device/GpuChoice.h>
#include <moya/libmoya/film/Snapshot.h>
#include <moya/libmoya/integrate/Render.h>
#include <moya/libmoya/output/Output.h>
#include <moya/libmoya/output/Outputs.h>
#include <moya/libmoya/ri/SceneClient.h>
#include <moya/libmoya/scene/Description.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Kinds.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/Value.h>
#include <moya/libmoya/texture/Maker.h>
#include <moya/libmoya/view/Hits.h>
#include <tbb/global_control.h>

#include <algorithm>
#include <cctype>
#include <charconv>
#include <chrono>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <expected>
#include <initializer_list>
#include <iostream>
#include <optional>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#include "Ending.h"
#include "Stage.h"

#include <boost/make_shared.hpp>
#include <boost/program_options.hpp>

#include <glm/vec2.hpp>

namespace {

/**
 * Pixar's notice, which a renderer of RIB that is not RenderMan compliant prints. It is printed
 * before every render, even a silent one, and with the version.
 **/
void notice() {
    std::cout << "The RenderMan (R) Interface Procedures and Protocol are:" << "\n" <<
                 "Copyright 1988, 1989, Pixar" << "\n" <<
                 "All Rights Reserved" << "\n";
}

/**
 * Why the options of --maketexture cannot be used together, or empty when they can.
 *
 * --maketexture reads no scene, so every option that reads or renders one is refused with it,
 * and it names two files. --swrap, --twrap, --filter, --swidth, --twidth and --colorspace say how
 * a texture is made, so each is refused without it.
 **/
std::string textureConflict(const boost::program_options::variables_map& var_map) {
    if (var_map.count("maketexture") == 0) {
        for (const char* const option : { "swrap", "twrap", "filter", "swidth", "twidth", "colorspace" }) {
            if (var_map.count(option) > 0) {
                return "--" + std::string(option) + " can only be given with --maketexture";
            }
        }
        return {};
    }
    for (const char* const option : { "file", "output", "width", "height", "scene", "hits", "checkpoint", "checkpoint-interval", "resume",
             "denoise", "device", "gpu", "threads", "settings", "camera", "frame", "frame-count", "frame-inc" }) {
        if (var_map.count(option) > 0) {
            return "--" + std::string(option) + " cannot be given with --maketexture, which reads no scene";
        }
    }
    if (var_map["maketexture"].as<std::vector<std::string>>().size() != 2) {
        return "--maketexture names two files, the image and the texture made from it";
    }
    return {};
}

/**
 * Why the --output named cannot be written, or empty when it can. --hits writes an EXR file, and
 * a render an EXR or a PNG file, named in any case. An empty mode is a render.
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the mode, then the file it writes
std::string outputConflict(const std::string & mode, std::string name) {
    std::transform(name.begin(), name.end(), name.begin(), [](unsigned char letter) { return static_cast<char>(std::tolower(letter)); });
    const auto ends = [&name](const std::string & extension) {
        return name.size() >= extension.size() && name.compare(name.size() - extension.size(), extension.size(), extension) == 0;
    };
    if (mode.empty() && !ends(".exr") && !ends(".png")) {
        return "--output has to name an .exr or a .png file, which a render writes";
    }
    if (mode == "--hits" && !ends(".exr")) {
        return "--output has to name an .exr file with --hits, which writes an EXR file";
    }
    return {};
}

/**
 * The count of threads --threads gives, or nothing when it gives none or one that is not a
 * whole number above zero. A sign, a fraction or anything after the digits is not a count.
 **/
std::optional<unsigned int> threadsOf(const boost::program_options::variables_map& var_map) {
    if (var_map.count("threads") == 0) {
        return std::nullopt;
    }
    const std::string text = var_map["threads"].as<std::string>();
    unsigned int count = 0;
    const std::from_chars_result read = std::from_chars(text.data(), text.data() + text.size(), count);
    if (read.ec != std::errc() || read.ptr != text.data() + text.size() || count == 0) {
        return std::nullopt;
    }
    return count;
}

/**
 * Why the options cannot be used together, or empty when they can.
 *
 * --scene and --hits each read the scene in place of rendering it, so only one of them can be
 * given. Neither renders a picture, so --checkpoint, --checkpoint-interval, --resume and
 * --denoise are refused with them. Each takes the picture's size from the scene's Format, so
 * --width and --height are refused with them too. --scene writes no file, so --output is refused
 * with it. --hits writes an EXR file, so its --output has to end in .exr, in any case.
 *
 * A render writes an EXR or a PNG file, so its --output has to end in .exr or .png. --width and
 * --height are given together. The interval and --resume each need --checkpoint, which names
 * the file, and the interval cannot be below zero.
 **/
std::string conflict(const boost::program_options::variables_map& var_map) {
    std::vector<std::string> modes;
    for (const char* const mode : { "scene", "hits" }) {
        if (var_map.count(mode) > 0) {
            modes.push_back("--" + std::string(mode));
        }
    }
    if (modes.size() > 1) {
        return modes[0] + " and " + modes[1] + " cannot be given together";
    }
    const std::string mode = modes.empty() ? std::string() : modes.front();
    if (!mode.empty()) {
        for (const char* const option : { "checkpoint", "checkpoint-interval", "resume", "denoise" }) {
            if (var_map.count(option) > 0) {
                return "--" + std::string(option) + " cannot be given with " + mode + ", which renders no picture";
            }
        }
        for (const char* const option : { "width", "height" }) {
            if (var_map.count(option) > 0) {
                return "--" + std::string(option) + " cannot be given with " + mode + ", which takes the scene's own Format";
            }
        }
    }
    if ((var_map.count("width") > 0) != (var_map.count("height") > 0)) {
        return "--width and --height have to be given together";
    }
    for (const char* const option : { "checkpoint-interval", "resume" }) {
        if (var_map.count(option) > 0 && var_map.count("checkpoint") == 0) {
            return "--" + std::string(option) + " needs --checkpoint, which names the checkpoint";
        }
    }
    if (var_map.count("checkpoint-interval") > 0 && var_map["checkpoint-interval"].as<double>() < 0.0) {
        return "--checkpoint-interval cannot be below zero";
    }
    if (var_map.count("output") == 0) {
        return {};
    }
    if (mode == "--scene") {
        return "--output cannot be given with --scene, which prints the scene and writes no file";
    }
    return outputConflict(mode, var_map["output"].as<std::string>());
}

/**
 * Why the --device, --gpu or --threads given cannot be used, or empty when they can. --device
 * names cpu or gpu, --gpu a GPU as v3d::moya::device::gpuNamed() reads it, and --threads a whole
 * number above zero. Each is refused with --scene, which renders nothing.
 **/
std::string deviceConflict(const boost::program_options::variables_map& var_map) {
    if (var_map.count("device") > 0 && !v3d::moya::device::kindNamed(var_map["device"].as<std::string>())) {
        return "--device has to be cpu or gpu";
    }
    if (var_map.count("gpu") > 0 && !v3d::moya::device::gpuNamed(var_map["gpu"].as<std::string>())) {
        return "--gpu has to be cuda or hip, with an optional index after a colon, such as cuda:1";
    }
    if (var_map.count("threads") > 0 && !threadsOf(var_map)) {
        return "--threads has to be a whole number above 0";
    }
    for (const char* const option : { "device", "gpu", "threads" }) {
        if (var_map.count(option) > 0 && var_map.count("scene") > 0) {
            return "--" + std::string(option) + " cannot be given with --scene, which renders nothing";
        }
    }
    return {};
}

/**
 * Why the options cannot be used with the file named, or empty when they can.
 *
 * --settings, --camera, --frame, --frame-count and --frame-inc name what a USD file holds, so each
 * is refused with a RIB file. --frame-count is at least one, and --frame-inc is above zero.
 **/
std::string stageConflict(const boost::program_options::variables_map& var_map, const std::string & infile) {
    if (!v3d::moya::isStage(infile)) {
        for (const char* const option : { "settings", "camera", "frame", "frame-count", "frame-inc" }) {
            if (var_map.count(option) > 0) {
                return "--" + std::string(option) + " can only be given with a USD file";
            }
        }
        return {};
    }
    if (var_map.count("width") > 0 && (var_map["width"].as<int>() < 1 || var_map["height"].as<int>() < 1)) {
        return "--width and --height have to be at least 1";
    }
    if (var_map.count("frame-count") > 0 && var_map["frame-count"].as<int>() < 1) {
        return "--frame-count has to be at least 1";
    }
    if (var_map.count("frame-inc") > 0 && var_map["frame-inc"].as<double>() <= 0.0) {
        return "--frame-inc has to be above zero";
    }
    return {};
}

/** What a USD file is rendered with, from the options. **/
v3d::moya::StageRender stageRenderOf(const boost::program_options::variables_map& var_map, const std::string & infile, const std::string & outfile) {
    v3d::moya::StageRender out;
    out.file = infile;
    out.output = outfile;
    if (var_map.count("settings") != 0) {
        out.settings = var_map["settings"].as<std::string>();
    }
    if (var_map.count("camera") != 0) {
        out.camera = var_map["camera"].as<std::string>();
    }
    if (var_map.count("frame") != 0) {
        out.frame = var_map["frame"].as<double>();
    }
    if (var_map.count("frame-count") != 0) {
        out.count = var_map["frame-count"].as<int>();
    }
    if (var_map.count("frame-inc") != 0) {
        out.step = var_map["frame-inc"].as<double>();
    }
    if (var_map.count("width") != 0) {
        out.resolution = glm::ivec2 { var_map["width"].as<int>(), var_map["height"].as<int>() };
    }
    out.describe = var_map.count("scene") != 0;
    out.silent = var_map.count("silent") != 0;
    out.denoise = var_map.count("denoise") != 0;
    out.hits = var_map.count("hits") != 0;
    if (var_map.count("device") != 0) {
        out.device = var_map["device"].as<std::string>();
    }
    if (var_map.count("gpu") != 0) {
        out.gpu = var_map["gpu"].as<std::string>();
    }
    if (var_map.count("checkpoint") != 0) {
        out.checkpoint = var_map["checkpoint"].as<std::string>();
    }
    if (var_map.count("checkpoint-interval") != 0) {
        out.interval = var_map["checkpoint-interval"].as<double>();
    }
    out.resume = var_map.count("resume") != 0;
    return out;
}

/** How the devices choose the GPU: as the machine does, but for the GPU --gpu names. **/
v3d::moya::device::Choosing choosingOf(const boost::program_options::variables_map& var_map) {
    v3d::moya::device::Choosing out = v3d::moya::device::Choosing::machine();
    if (var_map.count("gpu") > 0) {
        out.gpu = var_map["gpu"].as<std::string>();
    }
    return out;
}

/**
 * Read a file into the scene, and print the scene's description after each frame
 * the file commits, in place of rendering it.
 **/
int describe(const std::string & infile, const boost::shared_ptr<v3d::log::Logger> & logger) {
    v3d::moya::scene::Scene scene(v3d::moya::scene::kinds());
    v3d::moya::ri::SceneClient client(scene, logger);
    client.frame([&scene]() {
        scene.apply();
        std::cout << v3d::moya::scene::describe(scene) << std::flush;
    });
    v3d::rib::Reader reader(logger);
    if (const std::expected<void, v3d::type::Failure> read = reader.read(infile, &client); !read) {
        std::cout << "error reading rib file - " << read.error().describe() << "\n";
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}

/**
 * The device that renders a frame: the one --device names, or else the one the scene's options
 * name. A frame that asks for the GPU when none opens renders on the CPU. The first such frame
 * logs why, and every frame logs the device it renders on.
 *
 * @param warned whether a frame has logged why the GPU did not open, which this sets when one does
 **/
v3d::moya::device::Device & chosen(const boost::program_options::variables_map& var_map, v3d::moya::device::Devices & devices,
    const v3d::moya::scene::Scene & scene, const boost::shared_ptr<v3d::log::Logger> & logger, bool * warned) {
    const std::string named = var_map.count("device") != 0 ? var_map["device"].as<std::string>() : v3d::moya::scene::option(scene, "device").stringArray().front();
    const v3d::moya::device::Kind kind = v3d::moya::device::kindNamed(named).value_or(v3d::moya::device::Kind::Cpu);
    v3d::moya::device::Device & device = devices.chosen(kind);
    if (const std::optional<v3d::type::Failure> unopened = devices.unopened(); kind == v3d::moya::device::Kind::Gpu && unopened && !*warned) {
        logger->get()->warn("no GPU could be opened, so the CPU renders - {}", unopened->describe());
        *warned = true;
    }
    logger->get()->info("rendering on {}", device.name());
    return device;
}

/**
 * Read a file into the scene, and write its hit view after each frame the file
 * commits, in place of rendering it. A file of several frames leaves the last frame's.
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the file read, then the file written
int showHits(const boost::program_options::variables_map& var_map, const std::string & infile, const std::string & outfile,
    const boost::shared_ptr<v3d::log::Logger> & logger) {
    v3d::moya::scene::Scene scene(v3d::moya::scene::kinds());
    v3d::moya::ri::SceneClient client(scene, logger);
    v3d::moya::device::Devices devices(choosingOf(var_map));
    bool warned = false;
    std::optional<v3d::type::Failure> unwritten;
    client.frame([&]() {
        scene.apply();
        const std::expected<v3d::moya::film::Snapshot, v3d::type::Failure> traced = v3d::moya::view::hits(chosen(var_map, devices, scene, logger, &warned), scene, logger);
        if (!traced) {
            unwritten = traced.error();
            return;
        }
        if (const std::expected<void, v3d::type::Failure> written = v3d::moya::view::writeHits(outfile, *traced); !written) {
            unwritten = written.error();
        }
    });
    v3d::rib::Reader reader(logger);
    if (const std::expected<void, v3d::type::Failure> read = reader.read(infile, &client); !read) {
        std::cout << "error reading rib file - " << read.error().describe() << "\n";
        return EXIT_FAILURE;
    }
    if (unwritten) {
        std::cout << "error writing the hit view - " << unwritten->describe() << "\n";
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}

/** A file's name without its directory or last extension. `scenes/spheres.rib` is `spheres`. **/
std::string stemOf(const std::string & file) {
    const std::size_t slash = file.find_last_of("/\\");
    const std::string name = slash == std::string::npos ? file : file.substr(slash + 1);
    const std::size_t dot = name.find_last_of('.');
    return dot == std::string::npos || dot == 0 ? name : name.substr(0, dot);
}

/** The checkpoints --checkpoint, --checkpoint-interval and --resume name. **/
v3d::moya::integrate::Checkpoints checkpointsOf(const boost::program_options::variables_map& var_map) {
    v3d::moya::integrate::Checkpoints out;
    if (var_map.count("checkpoint") != 0) {
        out.path = var_map["checkpoint"].as<std::string>();
    }
    if (var_map.count("checkpoint-interval") != 0) {
        out.interval = var_map["checkpoint-interval"].as<double>();
    }
    out.resume = var_map.count("resume") != 0;
    return out;
}

/**
 * Read a file into the scene, and write the outputs it names from the picture the path tracer
 * renders after each frame the file commits. When denoising, each frame's options ask for the
 * beauty denoised. A file of several frames leaves the last frame's. A checkpoint holds one
 * frame, so a resume continues the first frame, and each frame after it starts afresh and writes
 * its checkpoint over the one before.
 *
 * A frame that cannot be rendered, and a file that cannot be written, are logged, and the frames
 * after them still render. The last of each is printed once the whole scene is read, and the
 * render fails.
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the file read, then the file written
int render(const boost::program_options::variables_map& var_map, const std::string & infile, const std::string & outfile,
    const boost::shared_ptr<v3d::log::Logger> & logger) {
    v3d::moya::scene::Scene scene(v3d::moya::scene::kinds());
    v3d::moya::ri::SceneClient client(scene, logger);
    if (var_map.count("width") != 0 && !client.resolution(var_map["width"].as<int>(), var_map["height"].as<int>())) {
        std::cout << "--width and --height have to be between 1 and " << v3d::rib::largestResolution << "\n";
        return EXIT_FAILURE;
    }
    notice();
    v3d::moya::device::Devices devices(choosingOf(var_map));
    bool warned = false;
    const v3d::colour::Config config;
    v3d::moya::integrate::Checkpoints kept = checkpointsOf(var_map);
    const bool denoising = var_map.count("denoise") != 0;
    std::string unrendered;
    std::string unwritten;
    client.frame([&]() {
        scene.apply();
        if (denoising) {
            std::vector<v3d::moya::scene::Handle> options = scene.objects("options");
            if (options.empty()) {
                options.push_back(scene.create("options", "options"));
            }
            scene.set(options.front(), "denoise", v3d::moya::scene::Value::integer(1));
            scene.commit();
            scene.apply();
        }
        v3d::moya::device::Device & device = chosen(var_map, devices, scene, logger, &warned);
        const auto started = std::chrono::steady_clock::now();
        const v3d::moya::integrate::Rendered rendered = v3d::moya::integrate::render(device, scene, logger, config, kept);
        kept.resume = false;
        if (!rendered) {
            logger->get()->error("the frame could not be rendered - {}", rendered.error().describe());
            unrendered = rendered.error().describe();
            return;
        }
        const v3d::moya::film::Snapshot & picture = *rendered;
        const std::chrono::duration<double> took = std::chrono::steady_clock::now() - started;
        logger->get()->info("rendered {} by {} pixels in {:.3f} s on {}", picture.resolution.x, picture.resolution.y, took.count(), device.name());
        for (const v3d::moya::output::Output & output : v3d::moya::output::outputsWritten(scene, outfile, stemOf(infile) + ".exr")) {
            if (const std::expected<void, v3d::type::Failure> written = v3d::moya::output::write(output, picture, config, logger); !written) {
                logger->get()->error("the picture could not be written - {}", written.error().describe());
                unwritten = written.error().describe();
            }
        }
    });
    // flushed rather than left to the buffer: the render that follows takes the rest of the
    // run, and the progress line has to appear before it starts
    if (var_map.count("silent") == 0) {
        std::cout << "Rendering scene file: " << infile << "\n" << std::flush;
    }
    v3d::rib::Reader reader(logger);
    if (const std::expected<void, v3d::type::Failure> read = reader.read(infile, &client); !read) {
        std::cout << "error reading rib file - " << read.error().describe() << "\n";
        return EXIT_FAILURE;
    }
    if (!unrendered.empty()) {
        std::cout << "error rendering the scene - " << unrendered << "\n";
        return EXIT_FAILURE;
    }
    if (!unwritten.empty()) {
        std::cout << "error writing the picture - " << unwritten << "\n";
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}

/**
 * Make the texture file --maketexture names from its image, with the wrap modes, filter, widths and
 * colour space the options give. Without them a texture is black beyond its edges, made with a box
 * of width one, and read in the image's own colour space.
 **/
int makeTexture(const boost::program_options::variables_map& var_map) {
    const std::vector<std::string> files = var_map["maketexture"].as<std::vector<std::string>>();
    v3d::moya::texture::Making making;
    for (const auto& [option, wrap] : { std::pair { "swrap", &making.swrap }, std::pair { "twrap", &making.twrap } }) {
        if (var_map.count(option) > 0 && !v3d::moya::texture::wrapNamed(var_map[option].as<std::string>(), wrap)) {
            std::cout << "--" << option << " has to be black, clamp or periodic" << "\n";
            return EXIT_FAILURE;
        }
    }
    if (var_map.count("filter") > 0 && !v3d::rib::filterNamed(var_map["filter"].as<std::string>(), &making.filter)) {
        std::cout << "--filter has to be box, triangle, catmull-rom, gaussian or sinc" << "\n";
        return EXIT_FAILURE;
    }
    if (var_map.count("swidth") > 0) {
        making.width.x = var_map["swidth"].as<float>();
    }
    if (var_map.count("twidth") > 0) {
        making.width.y = var_map["twidth"].as<float>();
    }
    if (!v3d::moya::texture::widthAllowed(making.width)) {
        std::cout << "--swidth and --twidth have to be above zero and at most 64" << "\n";
        return EXIT_FAILURE;
    }
    if (var_map.count("colorspace") > 0) {
        making.colourSpace = var_map["colorspace"].as<std::string>();
    }
    const boost::shared_ptr<v3d::log::Logger> logger = boost::make_shared<v3d::log::Logger>();
    if (const std::expected<void, v3d::type::Failure> made = v3d::moya::texture::make(files[0], files[1], making, v3d::colour::Config(), logger);
        !made) {
        std::cout << "error making the texture - " << made.error().describe() << "\n";
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}

/** The options moya takes, as --help prints them. **/
boost::program_options::options_description optionsOf() {
    boost::program_options::options_description opts_desc("Allowed options");
    opts_desc.add_options()
        ("help", "produce help message")
        ("version", "display version info")
        ("file", boost::program_options::value<std::string>(), "input filename to be rendered: a RIB file, or a USD file ending in .usd, .usda, .usdc or .usdz")
        ("settings", boost::program_options::value<std::string>(),
            "the path of the render settings prim a USD file renders with; default the one the stage's renderSettingsPrimPath names, "
            "or else the first under /Render")
        ("camera", boost::program_options::value<std::string>(),
            "the path of the camera a USD file renders through; default the settings prim's, or else the stage's only camera")
        ("frame", boost::program_options::value<double>(), "the first frame of a USD file rendered; default the stage's start time")
        ("frame-count", boost::program_options::value<int>(),
            "how many frames of a USD file are rendered, each to a file with its frame number before the extension; default 1")
        ("frame-inc", boost::program_options::value<double>(), "the time from one frame of a USD file to the next; default 1")
        ("output", boost::program_options::value<std::string>(),
            "the file to write, which has to end in .exr or .png, in place of the first file the scene names; not with --scene")
        ("width", boost::program_options::value<int>(), "image width, replacing the scene's Format; needs --height; not with --scene or --hits")
        ("height", boost::program_options::value<int>(), "image height, replacing the scene's Format; needs --width; not with --scene or --hits")
        ("silent", "print no progress line")
        ("scene", "print the scene read from the file, in place of rendering it; not with --hits")
        ("hits", "write what the rays hit to --output, which has to end in .exr, or to hits.exr, as an EXR file, "
            "in place of rendering it; not with --scene")
        ("checkpoint", boost::program_options::value<std::string>(),
            "a checkpoint the path tracer writes after each pass, as an EXR file, and reads with --resume; not with --scene or --hits")
        ("checkpoint-interval", boost::program_options::value<double>(),
            "the least seconds between two checkpoints, in place of one after every pass; needs --checkpoint")
        ("resume", "continue the render the --checkpoint file holds, at the pass after its last; needs --checkpoint")
        ("threads", boost::program_options::value<std::string>(),
            "the most threads the render runs on, a whole number above 0; default as many as oneTBB gives; not with --scene")
        ("denoise", "denoise the path tracer's beauty: a PNG holds it in place of the noisy beauty, and an EXR file beside it, as beauty_denoised; "
            "not with --scene or --hits")
        ("device", boost::program_options::value<std::string>(),
            "the device that renders: cpu or gpu, in place of the scene's Option \"moya\" \"device\"; the CPU renders when no GPU opens; "
            "default the scene's, or cpu; not with --scene")
        ("gpu", boost::program_options::value<std::string>(),
            "the GPU that renders what asks for the GPU: cuda or hip, with an optional index among its GPUs after a colon, such as cuda:1, "
            "in place of the environment variable MOYA_GPU; default the first GPU of CUDA, and then of HIP, that opens; not with --scene")
        ("maketexture", boost::program_options::value<std::vector<std::string>>()->multitoken(),
            "make a texture from an image: the image, then the texture, a tiled EXR file; not with --file")
        ("swrap", boost::program_options::value<std::string>(), "the texture's wrap mode along s: black, clamp or periodic; default black; needs --maketexture")
        ("twrap", boost::program_options::value<std::string>(), "the texture's wrap mode along t: black, clamp or periodic; default black; needs --maketexture")
        ("filter", boost::program_options::value<std::string>(),
            "the filter each level is made with: box, triangle, catmull-rom, gaussian or sinc; default box; needs --maketexture")
        ("swidth", boost::program_options::value<float>(), "the filter's width along s, in texels of the level made; default 1; needs --maketexture")
        ("twidth", boost::program_options::value<float>(), "the filter's width along t, in texels of the level made; default 1; needs --maketexture")
        ("colorspace", boost::program_options::value<std::string>(),
            "the colour space the image is read in, such as Raw for data; default the image's own; needs --maketexture");
    return opts_desc;
}

int run(int argc, char *argv[]) {
    const boost::program_options::options_description opts_desc = optionsOf();
    boost::program_options::variables_map var_map;
    boost::program_options::store(boost::program_options::parse_command_line(argc, argv, opts_desc), var_map);
    boost::program_options::notify(var_map);

    if (var_map.count("help") != 0) {
        std::cout << opts_desc << "\n";
        return EXIT_SUCCESS;
    }

    if (var_map.count("version") != 0) {
        std::cout << "moya " << v3d::version::text() << "\n";
        notice();
        return EXIT_SUCCESS;
    }

    std::string infile;
    std::string outfile;

    if (var_map.count("file") != 0) {
        infile = var_map["file"].as<std::string>();
    }
    if (var_map.count("output") != 0) {
        outfile = var_map["output"].as<std::string>();
    }

    const std::string textureRefused = textureConflict(var_map);
    if (!textureRefused.empty()) {
        std::cout << textureRefused << "\n";
        return EXIT_FAILURE;
    }
    if (var_map.count("maketexture") != 0) {
        return makeTexture(var_map);
    }

    if (infile.empty()) {
        std::cout << opts_desc << "\n";
        return EXIT_SUCCESS;
    }

    std::string refused = conflict(var_map);
    if (refused.empty()) {
        refused = stageConflict(var_map, infile);
    }
    if (refused.empty()) {
        refused = deviceConflict(var_map);
    }
    if (!refused.empty()) {
        std::cout << refused << "\n";
        return EXIT_FAILURE;
    }

    const boost::shared_ptr<v3d::log::Logger> logger = boost::make_shared<v3d::log::Logger>();
    // oneTBB runs all of the process's parallel work: the device's launches, the denoiser and
    // OpenUSD. A limit on it therefore limits the whole render, and holds until run() returns.
    // The log gives the limit oneTBB holds, not the count asked for
    std::optional<tbb::global_control> limit;
    if (const std::optional<unsigned int> threads = threadsOf(var_map)) {
        limit.emplace(tbb::global_control::max_allowed_parallelism, *threads);
        const std::size_t held = tbb::global_control::active_value(tbb::global_control::max_allowed_parallelism);
        logger->get()->info("rendering on at most {} {}", held, held == 1 ? "thread" : "threads");
    }
    if (v3d::moya::isStage(infile)) {
        if (var_map.count("scene") == 0 && var_map.count("hits") == 0) {
            notice();
        }
        return v3d::moya::renderStage(stageRenderOf(var_map, infile, outfile), logger);
    }
    if (var_map.count("hits") != 0) {
        return showHits(var_map, infile, outfile.empty() ? std::string("hits.exr") : outfile, logger);
    }
    if (var_map.count("scene") != 0) {
        return describe(infile, logger);
    }
    return render(var_map, infile, outfile, logger);
}

/** Runs the command line, and prints what stops it. Gives the program's exit code. **/
int guarded(int argc, char *argv[]) {
    // the option parser reports an error by throwing, and so does a failed allocation. An
    // exception leaving main aborts with no message. The catch blocks write through stdio,
    // not std::cout, because a last-resort handler must not throw
    try {
        return run(argc, argv);
    } catch (const std::exception& error) {
        std::fputs("error: ", stderr);
        std::fputs(error.what(), stderr);
        std::fputs("\n", stderr);
        return EXIT_FAILURE;
    } catch (...) {
        std::fputs("error: unrecognised failure\n", stderr);
        return EXIT_FAILURE;
    }
}

};  // namespace

int main(int argc, char *argv[]) {
    // everything the run made is destroyed by now, and its files are closed
    v3d::moya::endProcess(guarded(argc, argv));
}
