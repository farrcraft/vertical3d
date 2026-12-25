/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "References.h"

#include <api/colour/Config.h>
#include <api/log/Logger.h>
#include <api/rib/Reader.h>
#include <api/type/Failure.h>
#include <moya/libmoya/device/CpuDevice.h>  // IWYU pragma: keep
#include <moya/libmoya/device/Device.h>
#include <moya/libmoya/film/Channel.h>
#include <moya/libmoya/film/Compare.h>
#include <moya/libmoya/film/DeepSample.h>
#include <moya/libmoya/film/Snapshot.h>
#include <moya/libmoya/film/State.h>
#include <moya/libmoya/integrate/Render.h>
#include <moya/libmoya/integrate/Trails.h>
#include <moya/libmoya/output/Checkpoint.h>
#include <moya/libmoya/output/Png.h>
#include <moya/libmoya/ri/SceneClient.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Kinds.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/Value.h>
#include <Imath/ImathBox.h>
#include <OpenEXR/ImfChannelList.h>
#include <OpenEXR/ImfCompression.h>
#include <OpenEXR/ImfFrameBuffer.h>
#include <OpenEXR/ImfHeader.h>
#include <OpenEXR/ImfInputFile.h>
#include <OpenEXR/ImfOutputFile.h>
#include <OpenEXR/ImfPixelType.h>
#include <OpenEXR/ImfStringAttribute.h>

#include <algorithm>
#include <bit>
#include <cctype>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <tuple>
#include <vector>

#include <boost/filesystem/directory.hpp>
#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>

#include <glm/geometric.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::moya::tracing::references {

#ifndef MOYA_RGB

namespace {

/** The channels of a path scene's committed render: the beauty, and its luminance's error. **/
constexpr const char * kChannels[] = { "R", "G", "B", "error" };

/** The share of a float, or of one, that rounding between compilers may move it by. **/
constexpr float kRounding = 1.0e-4F;

/** How far a Cryptomatte coverage may lie from its committed render, by rounding alone. **/
constexpr float kCoverage = 1.0e-3F;

/** The floats of a deep pixel flattened, RGBA, and the count of its samples. **/
constexpr std::size_t kDeepFloats = 5;

/**
 * What a compositing render is compared by: each pixel's floats, the beauty's standard errors, each
 * pixel's deep samples flattened with their count, and each Cryptomatte layer's manifest.
 **/
struct Picture {
    film::Snapshot snapshot;
    std::vector<float> deep;
    std::map<std::string, std::string> manifests;
};

/** A pixel's deep samples composited front to back: red, green, blue, alpha, then their count. **/
void flattened(const std::vector<film::DeepSample> & samples, float * out) {
    float clear = 1.0F;
    for (std::size_t i = 0; i < 4U; ++i) {
        out[i] = 0.0F;
    }
    for (const film::DeepSample & sample : samples) {
        out[0] += clear * sample.red;
        out[1] += clear * sample.green;
        out[2] += clear * sample.blue;
        out[3] += clear * sample.alpha;
        clear *= 1.0F - sample.alpha;
    }
    out[4] = static_cast<float>(samples.size());
}

/** A compositing render as it is compared. **/
Picture picture(const film::Snapshot & snapshot) {
    Picture out;
    out.snapshot = snapshot;
    out.manifests = snapshot.manifests;
    if (!snapshot.deep.empty()) {
        out.deep.assign(snapshot.deep.size() * kDeepFloats, 0.0F);
        for (std::size_t pixel = 0; pixel < snapshot.deep.size(); ++pixel) {
            flattened(snapshot.deep[pixel], &out.deep[pixel * kDeepFloats]);
        }
    }
    return out;
}

/** Writes a path scene's render as its committed EXR: the beauty, and each pixel's error. **/
void writePaths(const std::string & path, const film::Snapshot & snapshot) {
    const auto width = static_cast<int>(snapshot.resolution.x);
    Imf::Header header(width, static_cast<int>(snapshot.resolution.y));
    header.compression() = Imf::ZIP_COMPRESSION;
    Imf::FrameBuffer frame;
    // OpenEXR reads through a pointer that is not const, and writing a file reads nothing back
    char * const values = const_cast<char *>(reinterpret_cast<const char *>(snapshot.values.data()));
    for (std::size_t i = 0; i < 3; ++i) {
        header.channels().insert(kChannels[i], Imf::Channel(Imf::FLOAT));
        frame.insert(kChannels[i], Imf::Slice(Imf::FLOAT, values + (i * sizeof(float)), sizeof(float) * snapshot.stride,
                                      sizeof(float) * snapshot.stride * snapshot.resolution.x));
    }
    header.channels().insert(kChannels[3], Imf::Channel(Imf::FLOAT));
    char * const errors = const_cast<char *>(reinterpret_cast<const char *>(snapshot.errors.data()));
    frame.insert(kChannels[3], Imf::Slice(Imf::FLOAT, errors, sizeof(float), sizeof(float) * snapshot.resolution.x));
    Imf::OutputFile file(path.c_str(), header);
    file.setFrameBuffer(frame);
    file.writePixels(static_cast<int>(snapshot.resolution.y));
}

/** The name in a compositing scene's committed render of a float of each pixel. **/
std::string slotName(std::size_t slot) {
    return "v" + std::to_string(slot);
}

/** Writes a compositing scene's render as its committed EXR. **/
void writeCompositing(const std::string & path, const Picture & picture) {
    const film::Snapshot & snapshot = picture.snapshot;
    const std::size_t width = snapshot.resolution.x;
    Imf::Header header(static_cast<int>(snapshot.resolution.x), static_cast<int>(snapshot.resolution.y));
    header.compression() = Imf::ZIP_COMPRESSION;
    Imf::FrameBuffer frame;
    // OpenEXR reads through a pointer that is not const, and writing a file reads nothing back
    char * const values = const_cast<char *>(reinterpret_cast<const char *>(snapshot.values.data()));
    for (std::size_t slot = 0; slot < snapshot.stride; ++slot) {
        header.channels().insert(slotName(slot), Imf::Channel(Imf::FLOAT));
        frame.insert(slotName(slot), Imf::Slice(Imf::FLOAT, values + (slot * sizeof(float)), sizeof(float) * snapshot.stride, sizeof(float) * snapshot.stride * width));
    }
    header.channels().insert("error", Imf::Channel(Imf::FLOAT));
    frame.insert("error", Imf::Slice(Imf::FLOAT, const_cast<char *>(reinterpret_cast<const char *>(snapshot.errors.data())), sizeof(float), sizeof(float) * width));
    char * const deep = const_cast<char *>(reinterpret_cast<const char *>(picture.deep.data()));
    for (std::size_t i = 0; !picture.deep.empty() && i < kDeepFloats; ++i) {
        header.channels().insert("deep" + std::to_string(i), Imf::Channel(Imf::FLOAT));
        frame.insert("deep" + std::to_string(i), Imf::Slice(Imf::FLOAT, deep + (i * sizeof(float)), sizeof(float) * kDeepFloats, sizeof(float) * kDeepFloats * width));
    }
    for (const auto & [layer, manifest] : picture.manifests) {
        header.insert("manifest/" + layer, Imf::StringAttribute(manifest));
    }
    Imf::OutputFile file(path.c_str(), header);
    file.setFrameBuffer(frame);
    file.writePixels(static_cast<int>(snapshot.resolution.y));
}

/** A compositing scene's committed render, laid out as the render it is compared with. **/
Picture readCompositing(const std::string & path, const Picture & like) {
    Imf::InputFile file(path.c_str());
    const Imath::Box2i & window = file.header().dataWindow();
    Picture out;
    out.snapshot = like.snapshot;
    film::Snapshot & snapshot = out.snapshot;
    const int across = window.max.x - window.min.x + 1;
    const int down = window.max.y - window.min.y + 1;
    const auto width = static_cast<std::size_t>(across);
    const std::size_t pixels = width * static_cast<std::size_t>(down);
    snapshot.values.assign(pixels * snapshot.stride, -1.0F);
    snapshot.errors.assign(pixels, 0.0F);
    out.deep.assign(like.deep.size(), -1.0F);
    Imf::FrameBuffer frame;
    char * const values = reinterpret_cast<char *>(snapshot.values.data());
    for (std::size_t slot = 0; slot < snapshot.stride; ++slot) {
        frame.insert(slotName(slot), Imf::Slice(Imf::FLOAT, values + (slot * sizeof(float)), sizeof(float) * snapshot.stride, sizeof(float) * snapshot.stride * width));
    }
    frame.insert("error", Imf::Slice(Imf::FLOAT, reinterpret_cast<char *>(snapshot.errors.data()), sizeof(float), sizeof(float) * width));
    for (std::size_t i = 0; !out.deep.empty() && i < kDeepFloats; ++i) {
        frame.insert("deep" + std::to_string(i), Imf::Slice(Imf::FLOAT, reinterpret_cast<char *>(out.deep.data()) + (i * sizeof(float)), sizeof(float) * kDeepFloats,
                                                     sizeof(float) * kDeepFloats * width));
    }
    file.setFrameBuffer(frame);
    file.readPixels(window.min.y, window.max.y);
    for (const auto & [layer, manifest] : like.manifests) {
        const auto * attribute = file.header().findTypedAttribute<Imf::StringAttribute>("manifest/" + layer);
        out.manifests[layer] = attribute == nullptr ? std::string() : attribute->value();
    }
    return out;
}

/** Whether a film channel is a Cryptomatte layer's ranks: the layer's name and two digits. **/
bool ranked(const std::string & channel, const std::map<std::string, std::string> & manifests) {
    return std::ranges::any_of(manifests, [&](const auto & held) {
        const std::string & layer = held.first;
        return channel.size() == layer.size() + 2U && channel.starts_with(layer) && std::isdigit(static_cast<unsigned char>(channel[layer.size()])) != 0 &&
            std::isdigit(static_cast<unsigned char>(channel[layer.size() + 1U])) != 0;
    });
}

/**
 * Whether a float lies within kAllowed beauty errors, and rounding, of its committed one. A float
 * equal to it matches though both are infinite, as the depth of a ray that met nothing is.
 **/
bool near(float got, float want, float error) {
    return got == want || std::fabs(got - want) <= (kAllowed * error) + (kRounding * std::fmax(1.0F, std::fabs(want)));
}

/** Whether a Cryptomatte rank's float matches its committed one: an ID exactly, coverage near. **/
bool sameRank(float got, float want, bool id) {
    if (id) {
        return std::bit_cast<std::uint32_t>(got) == std::bit_cast<std::uint32_t>(want);
    }
    return std::fabs(got - want) <= kCoverage;
}

/** Where a render's film channels first differ from their committed ones, or empty. **/
std::string channelsDiffer(const Picture & got, const Picture & want) {
    const film::Snapshot & snapshot = got.snapshot;
    const std::size_t pixels = snapshot.errors.size();
    for (std::size_t index = 0; index < snapshot.channels.size(); ++index) {
        const film::Channel & channel = snapshot.channels[index];
        const bool ids = ranked(channel.name, got.manifests);
        for (std::size_t pixel = 0; pixel < pixels; ++pixel) {
            for (std::uint32_t i = 0; i < channel.components; ++i) {
                const std::size_t at = (pixel * snapshot.stride) + snapshot.offsets[index] + i;
                const float left = snapshot.values[at];
                const float right = want.snapshot.values[at];
                const bool same = ids ? sameRank(left, right, i % 2U == 0U) : near(left, right, want.snapshot.errors[pixel]);
                if (!same) {
                    return channel.name + " at pixel " + std::to_string(pixel) + ", float " + std::to_string(i) + ": " + std::to_string(left) + " against " +
                        std::to_string(right);
                }
            }
        }
    }
    return {};
}

/** Where a render's deep samples first differ from their committed ones, or empty. **/
std::string deepDiffers(const Picture & got, const Picture & want) {
    for (std::size_t pixel = 0; pixel * kDeepFloats < got.deep.size(); ++pixel) {
        for (std::size_t i = 0; i < kDeepFloats; ++i) {
            const float left = got.deep[(pixel * kDeepFloats) + i];
            const float right = want.deep[(pixel * kDeepFloats) + i];
            const bool same = i + 1U == kDeepFloats ? left == right : near(left, right, want.snapshot.errors[pixel]);
            if (!same) {
                return "the deep samples at pixel " + std::to_string(pixel) + ", float " + std::to_string(i) + ": " + std::to_string(left) + " against " +
                    std::to_string(right);
            }
        }
    }
    return {};
}

/** Where a compositing render first differs from its committed render, or empty. **/
std::string differs(const Picture & got, const Picture & want) {
    const film::Furthest furthest = film::furthest(got.snapshot, want.snapshot);
    if (!(furthest.sigmas < kAllowed) || furthest.unmeasured != 0U) {
        return "the beauty at pixel " + std::to_string(furthest.pixel.x) + ", " + std::to_string(furthest.pixel.y) + ", " + std::to_string(furthest.sigmas) + " errors away";
    }
    if (got.manifests != want.manifests) {
        return "a manifest";
    }
    const std::string channels = channelsDiffer(got, want);
    return channels.empty() ? deepDiffers(got, want) : channels;
}

/** A scene's name in data_out/: its own on the CPU, and with -gpu after it on a GPU. **/
std::string keptName(device::Device & device, const std::string & name) {
    return &device == &device.host() ? name : name + "-gpu";
}

/** Writes a render's beauty to data_out/ as a PNG to look at. **/
void keepPng(const std::string & name, const film::Snapshot & snapshot) {
    const v3d::colour::Config config;
    const std::string display = config.defaultDisplay();
    BOOST_TEST_REQUIRE(output::writePng("data_out/" + name + ".png", snapshot, config.display(display, config.defaultView(display)).value()).has_value());
}

/**
 * Checks each scene's render on a device, by where it differs from its committed render. A scene
 * the device is known to render otherwise must still differ, and its reason is logged.
 **/
void eachScene(device::Device & device, const std::vector<std::string> & scenes, const Known & known, const std::function<std::string(const std::string &)> & check) {
    for (const auto & [name, reason] : known) {
        const bool held = std::ranges::find(scenes, name) != scenes.end();
        BOOST_TEST(held, name << " is listed as differing but is not a scene of the case");
    }
    for (const std::string & name : scenes) {
        BOOST_TEST_CONTEXT(name) {
            const std::string where = check(name);
            const auto listed = known.find(name);
            if (listed == known.end()) {
                BOOST_TEST(where.empty(), where);
                continue;
            }
            BOOST_TEST_MESSAGE(name << " is known to differ on " << device.name() << ": " << listed->second);
            BOOST_TEST(!where.empty(), "listed as differing on " << device.name() << ", but renders as committed");
        }
    }
}

};  // namespace

#endif

std::string directoryOf(const std::string & name) {
    return "data/" + name.substr(0, name.find('-'));
}

std::string fileOf(const std::string & name, const std::string & extension) {
    return directoryOf(name) + "/" + name + extension;
}

std::vector<boost::filesystem::path> scenesWith(const std::string & extension) {
    std::vector<boost::filesystem::path> out;
    for (const boost::filesystem::directory_entry & group : boost::filesystem::directory_iterator("data")) {
        if (!boost::filesystem::is_directory(group.path())) {
            continue;
        }
        for (const boost::filesystem::directory_entry & entry : boost::filesystem::directory_iterator(group.path())) {
            const boost::filesystem::path & file = entry.path();
            if (file.extension() == extension && boost::filesystem::path(directoryOf(file.stem().string())).filename() == group.path().filename()) {
                out.push_back(file);
            }
        }
    }
    std::ranges::sort(out);
    return out;
}

film::Snapshot rendered(device::Device & on, const std::string & name, const std::function<void(scene::Scene &)> & change, integrate::Trails * trails) {
    const boost::shared_ptr<v3d::log::Logger> logger = boost::make_shared<v3d::log::Logger>();
    scene::Scene scene(scene::kinds());
    ri::SceneClient client(scene, logger);
    film::Snapshot out;
    client.frame([&]() {
        scene.apply();
        if (change) {
            change(scene);
            scene.commit();
            scene.apply();
        }
        out = integrate::render(on, scene, logger, v3d::colour::Config(), {}, nullptr, trails).value();
    });
    v3d::rib::Reader reader(logger);
    const std::expected<void, v3d::type::Failure> read = reader.read(fileOf(name, ".rib"), &client);
    BOOST_REQUIRE_MESSAGE(read.has_value(), (read ? std::string() : read.error().describe()));
    return out;
}

film::State checkpointed(device::Device & on, const std::string & name, const integrate::Checkpoints & checkpoints,
    const std::function<void(scene::Scene &)> & change) {
    const boost::shared_ptr<v3d::log::Logger> logger = boost::make_shared<v3d::log::Logger>();
    scene::Scene scene(scene::kinds());
    ri::SceneClient client(scene, logger);
    film::State out;
    client.frame([&]() {
        scene.apply();
        if (change) {
            change(scene);
            scene.commit();
            scene.apply();
        }
        std::ignore = integrate::render(on, scene, logger, v3d::colour::Config(), checkpoints).value();
        const std::expected<film::State, v3d::type::Failure> held = output::readCheckpoint(checkpoints.path, {}, integrate::fingerprint(scene, {}));
        BOOST_REQUIRE_MESSAGE(held.has_value(), (held ? std::string() : held.error().describe()));
        out = *held;
    });
    v3d::rib::Reader reader(logger);
    const std::expected<void, v3d::type::Failure> read = reader.read(fileOf(name, ".rib"), &client);
    BOOST_REQUIRE_MESSAGE(read.has_value(), (read ? std::string() : read.error().describe()));
    return out;
}

std::function<void(scene::Scene &)> option(const std::string & name, const scene::Value & value) {
    return [name, value](scene::Scene & scene) { scene.set(scene.objects("options").front(), name, value); };
}

#ifndef MOYA_RGB

std::function<void(scene::Scene &)> glassFromBeside(bool walks) {
    return [walks](scene::Scene & scene) {
        for (const char * name : { "glass", "liquid" }) {
            const std::optional<scene::Handle> found = scene.find("instance", name);
            BOOST_TEST_REQUIRE(found.has_value());
            scene.set(*found, "caster", scene::Value::integer(1));
        }
        scene.set(scene.objects("options").front(), "mnee", scene::Value::integer(walks ? 1 : 0));
        const glm::vec3 eye { 1.9F, -0.55F, 2.4F };
        const glm::vec3 forward = glm::normalize(glm::vec3 { 0.43F, -1.0F, 0.6F } - eye);
        const glm::vec3 right = glm::normalize(glm::cross(glm::vec3 { 0.0F, 1.0F, 0.0F }, forward));
        const glm::vec3 up = glm::cross(forward, right);
        const std::optional<scene::Handle> camera = scene.find("camera", "camera");
        BOOST_TEST_REQUIRE(camera.has_value());
        scene.set(*camera, "transform", scene::Value::matrix(glm::mat4(glm::vec4(right, 0.0F), glm::vec4(up, 0.0F), glm::vec4(forward, 0.0F), glm::vec4(eye, 1.0F))));
    };
}

const std::vector<std::string> & pathScenes() {
    static const std::vector<std::string> scenes {
        "paths-furnace",
        "paths-room",
        "paths-shapes",
        "paths-standard",
        "paths-mesh",
        "paths-linked",
        "paths-ies",
        "paths-figure",
        "paths-blend",
        "paths-lightless",
        "guiding-room",
        "caustics-ball",
        "caustics-pool",
        "caustics-prism",
        "materials-furnace",
        "materials-lobes",
        "materials-surfaces",
        "materials-displaced",
        "materials-faces",
        "volumes-fog",
        "volumes-chromatic",
        "volumes-glass",
        "volumes-smoke",
        "volumes-fire",
        "volumes-marble",
        "volumes-skin",
        "volumes-hair",
        "raytrace-lit-quad",
        "raytrace-spheres",
        "raytrace-triangle",
        "reference-area",
        "reference-bump",
        "reference-displaced",
        "reference-focus",
        "reference-glass",
        "reference-motion",
        "reference-polygon",
        "reference-shaded",
        "reference-shadow",
        "spec-cube",
        "textured",
    };
    return scenes;
}

const std::vector<std::string> & compositingScenes() {
    static const std::vector<std::string> scenes {
        "compositing-hits",
        "compositing-lpe",
        "compositing-groups",
        "compositing-crypto",
        "compositing-deep",
        "compositing-denoise",
    };
    return scenes;
}

film::Snapshot committed(const std::string & name) {
    return pictureIn(fileOf(name, ".exr"));
}

film::Snapshot pictureIn(const std::string & path) {
    Imf::InputFile file(path.c_str());
    const Imath::Box2i & window = file.header().dataWindow();
    film::Snapshot out;
    out.resolution = glm::uvec2 { static_cast<std::uint32_t>(window.max.x - window.min.x + 1), static_cast<std::uint32_t>(window.max.y - window.min.y + 1) };
    out.stride = 4;
    const std::size_t pixels = static_cast<std::size_t>(out.resolution.x) * out.resolution.y;
    out.values.assign(pixels * 4U, 1.0F);
    out.errors.assign(pixels, 0.0F);
    Imf::FrameBuffer frame;
    for (std::size_t i = 0; i < 3; ++i) {
        frame.insert(kChannels[i], Imf::Slice(Imf::FLOAT, reinterpret_cast<char *>(out.values.data()) + (i * sizeof(float)), sizeof(float) * 4U,
                                      sizeof(float) * 4U * out.resolution.x));
    }
    frame.insert(kChannels[3], Imf::Slice(Imf::FLOAT, reinterpret_cast<char *>(out.errors.data()), sizeof(float), sizeof(float) * out.resolution.x));
    file.setFrameBuffer(frame);
    file.readPixels(window.min.y, window.max.y);
    return out;
}

float apart(const film::Snapshot & picture, const film::Snapshot & reference) {
    const glm::uvec2 whole = picture.resolution;
    const float pixel = film::furthest(picture, reference).sigmas;
    return std::fmax(pixel, film::sigmas(film::mean(picture, { 0, 0 }, whole), film::mean(reference, { 0, 0 }, whole)));
}

std::string compositingDiffers(const std::string & name, const film::Snapshot & snapshot) {
    const Picture got = picture(snapshot);
    return differs(got, readCompositing(fileOf(name, ".exr"), got));
}

std::string compositingDiffers(const film::Snapshot & snapshot, const film::Snapshot & reference) {
    if (snapshot.deep.size() != reference.deep.size()) {
        return "the deep samples, held for " + std::to_string(snapshot.deep.size()) + " pixels against " + std::to_string(reference.deep.size());
    }
    return differs(picture(snapshot), picture(reference));
}

std::string pathDiffers(const film::Snapshot & picture, const film::Snapshot & reference) {
    const film::Furthest furthest = film::furthest(picture, reference);
    if (!(furthest.sigmas < kAllowed) || furthest.unmeasured != 0U) {
        return "pixel " + std::to_string(furthest.pixel.x) + ", " + std::to_string(furthest.pixel.y) + " lies " + std::to_string(furthest.sigmas) + " errors away";
    }
    if (!(apart(picture, reference) < kAllowed)) {
        return "the mean lies " + std::to_string(apart(picture, reference)) + " errors away";
    }
    return {};
}

void keepPaths(const std::string & name, const film::Snapshot & picture) {
    boost::filesystem::create_directories("data_out");
    writePaths("data_out/" + name + ".exr", picture);
    keepPng(name, picture);
}

void pathsAsCommitted(device::Device & device, const std::vector<std::string> & scenes, const Known & known) {
    eachScene(device, scenes, known, [&](const std::string & name) -> std::string {
        const film::Snapshot picture = rendered(device, name);
        const std::string where = boost::filesystem::exists(fileOf(name, ".exr")) ? pathDiffers(picture, committed(name)) : "no committed render; data_out/ holds this one";
        if (!where.empty()) {
            keepPaths(keptName(device, name), picture);
        }
        return where;
    });
}

void pathsAsCommitted(device::Device & device, const Known & known) {
    pathsAsCommitted(device, pathScenes(), known);
}

void compositingAsCommitted(device::Device & device, const Known & known) {
    eachScene(device, compositingScenes(), known, [&](const std::string & name) -> std::string {
        const Picture got = picture(rendered(device, name));
        const std::string reference = fileOf(name, ".exr");
        const std::string where = boost::filesystem::exists(reference) ? differs(got, readCompositing(reference, got)) : "no committed render; data_out/ holds this one";
        if (!where.empty()) {
            boost::filesystem::create_directories("data_out");
            writeCompositing("data_out/" + keptName(device, name) + ".exr", got);
            keepPng(keptName(device, name), got.snapshot);
        }
        return where;
    });
}

#endif

};  // namespace v3d::moya::tracing::references
