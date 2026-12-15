/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/bench/Sampled.h>

#include <api/log/Logger.h>
#include <moya/bench/Scenes.h>
#include <moya/bench/Timed.h>
#include <moya/bench/Twin.h>
#include <moya/libmoya/colour/Config.h>
#include <moya/libmoya/device/cpu/Isa.h>
#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/device/CpuLibrary.h>
#include <moya/libmoya/device/Device.h>
#include <moya/libmoya/film/Compare.h>
#include <moya/libmoya/film/Snapshot.h>
#include <moya/libmoya/integrate/Profile.h>
#include <moya/libmoya/integrate/Render.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Kinds.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/Value.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>

#include <glm/ext/matrix_transform.hpp>
#include <glm/mat4x4.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec3.hpp>

namespace v3d::moya::bench {

namespace {

/**
 * The pixels to a side of each scene and its samples a pixel, in a full run and in a short pass.
 * A full run's samples run past the guiding field's default limit of 128, so the field freezes and
 * the last half of the samples draw from it.
 **/
constexpr std::uint32_t kSide = 128;
constexpr std::uint32_t kSamples = 256;
constexpr std::uint32_t kQuickSide = 8;
constexpr std::uint32_t kQuickSamples = 32;

/** How many times a render's samples a converged picture takes, and the frame it draws from. **/
constexpr std::uint32_t kConverged = 16;
constexpr std::int32_t kConvergedFrame = 1;

/**
 * What a relative error adds to the square of the converged luminance it divides by, so that a
 * pixel that is nearly black does not make the error.
 **/
constexpr double kRelativeFloor = 0.01;

/** A million, the samples a rate is given in, and the milliseconds in a second. **/
constexpr double kMillion = 1.0e6;
constexpr double kMilliseconds = 1000.0;

/**
 * The guided room: its half width, the height of its ceiling, the half width of the square gap in
 * the ceiling, and the grey of every surface.
 **/
constexpr float kRoomHalf = 2.0F;
constexpr float kRoomHeight = 3.0F;
constexpr float kGapHalf = 0.4F;
constexpr glm::vec3 kGrey { 0.6F };

/**
 * The guided room's camera: where it stands, its field of view, and its turn about x from looking
 * down, which has it look along +y and a little down.
 **/
constexpr glm::vec3 kRoomEye { 0.0F, -1.8F, 1.2F };
constexpr float kRoomFov = 60.0F;
constexpr float kRoomTurn = -105.0F;

/** The sun: its turn about x from shining straight down, and its radiance over its disc. **/
constexpr float kSunTurn = 20.0F;
constexpr float kSunIntensity = 160000.0F;

/**
 * The caustic ball: the floor's half width, the ball's radius and index of refraction, the sphere
 * light's radius, where it hangs and its intensity.
 **/
constexpr float kFloorHalf = 3.0F;
constexpr float kBallRadius = 0.5F;
constexpr float kGlassIor = 1.5F;
constexpr float kLampRadius = 0.1F;
constexpr glm::vec3 kLampAt { 1.2F, -0.6F, 2.2F };
constexpr float kLampIntensity = 400.0F;

/** The caustic ball's camera: where it stands, its field of view, and its turn about x. **/
constexpr glm::vec3 kBallEye { 0.0F, -3.0F, 2.5F };
constexpr float kBallFov = 40.0F;
constexpr float kBallTurn = -130.0F;

/** A number written to a count of decimal places. **/
std::string fixed(double value, int places) {
    std::ostringstream out;
    out << std::fixed << std::setprecision(places) << value;
    return out.str();
}

/** A number written in scientific notation to a count of significant places after the first. **/
std::string scientific(double value, int places) {
    std::ostringstream out;
    out << std::scientific << std::setprecision(places) << value;
    return out.str();
}

/**
 * A scene's options and camera. The options give side by side pixels, the samples a pixel, and
 * the frame its numbers are drawn from. The camera has a field of view, stands at an eye, and is
 * turned about x from looking down. It looks along its +z.
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the side, then the samples
scene::Handle framed(scene::Scene & made, std::uint32_t side, std::uint32_t samples, std::int32_t frame, const glm::vec3 & eye, float fov, float turn) {
    const scene::Handle options = made.create("options", "options");
    const scene::Handle camera = made.create("camera", "camera");
    made.set(options, "camera", scene::Value::handle(camera));
    made.set(options, "resolution", scene::Value::integers({ static_cast<std::int32_t>(side), static_cast<std::int32_t>(side) }));
    made.set(options, "samples", scene::Value::integer(static_cast<std::int32_t>(samples)));
    made.set(options, "frame", scene::Value::integer(frame));
    made.set(camera, "fov", scene::Value::number(fov));
    made.set(camera, "transform", scene::Value::matrix(glm::rotate(glm::translate(glm::mat4(1.0F), eye), glm::radians(turn), glm::vec3 { 1.0F, 0.0F, 0.0F })));
    return options;
}

/** A grey diffuse material, OpenPBR's base with no specular. **/
scene::Handle grey(scene::Scene & made) {
    const scene::Handle surface = node(made, "grey", "ND_open_pbr_surface_surfaceshader",
        { { "base_color", scene::Value::colour(kGrey) }, { "specular_weight", scene::Value::number(0.0F) } });
    const scene::Handle out = made.create("material", "grey");
    made.set(out, "surface", scene::Value::handle(surface));
    return out;
}

/** A mesh of quads, each of four corners, placed once where it lies, with a material. **/
void quads(scene::Scene & made, const std::string & name, const std::vector<glm::vec3> & corners, const scene::Handle & material) {
    const scene::Handle mesh = made.create("mesh", name);
    std::vector<std::int32_t> indices(corners.size());
    for (std::size_t i = 0; i < corners.size(); ++i) {
        indices[i] = static_cast<std::int32_t>(i);
    }
    made.set(mesh, "P", scene::Value::points(corners));
    made.set(mesh, "vertices", scene::Value::integers(std::vector<std::int32_t>(corners.size() / 4U, 4)));
    made.set(mesh, "indices", scene::Value::integers(indices));
    const scene::Handle instance = made.create("instance", name);
    made.set(instance, "prototype", scene::Value::handle(mesh));
    made.set(instance, "material", scene::Value::handle(material));
}

/**
 * The guided room: a closed grey room, its floor at z = 0 and its ceiling at kRoomHeight, lit only
 * by a sun through a square gap in the middle of its ceiling. The camera stands inside and looks
 * across the room at the patch the sun lights on the floor. The scene is committed and applied.
 **/
boost::shared_ptr<scene::Scene> guidedRoom(bool on, std::uint32_t side, std::uint32_t samples, std::int32_t frame) {
    const boost::shared_ptr<scene::Scene> out = boost::make_shared<scene::Scene>(scene::kinds());
    scene::Scene & made = *out;
    const scene::Handle options = framed(made, side, samples, frame, kRoomEye, kRoomFov, kRoomTurn);
    made.set(options, "guiding", scene::Value::integer(on ? 1 : 0));
    const float wall = kRoomHalf;
    const float gap = kGapHalf;
    const float top = kRoomHeight;
    // the floor, the four walls, and the ceiling in four pieces about the gap
    quads(made, "room", {
        { -wall, -wall, 0.0F }, { wall, -wall, 0.0F }, { wall, wall, 0.0F }, { -wall, wall, 0.0F },
        { -wall, -wall, 0.0F }, { -wall, -wall, top }, { wall, -wall, top }, { wall, -wall, 0.0F },
        { wall, -wall, 0.0F }, { wall, -wall, top }, { wall, wall, top }, { wall, wall, 0.0F },
        { wall, wall, 0.0F }, { wall, wall, top }, { -wall, wall, top }, { -wall, wall, 0.0F },
        { -wall, wall, 0.0F }, { -wall, wall, top }, { -wall, -wall, top }, { -wall, -wall, 0.0F },
        { -wall, -wall, top }, { -gap, -wall, top }, { -gap, wall, top }, { -wall, wall, top },
        { gap, -wall, top }, { wall, -wall, top }, { wall, wall, top }, { gap, wall, top },
        { -gap, -wall, top }, { gap, -wall, top }, { gap, -gap, top }, { -gap, -gap, top },
        { -gap, gap, top }, { gap, gap, top }, { gap, wall, top }, { -gap, wall, top } }, grey(made));
    // the sun shines down its -z, turned so its patch falls on the floor in front of the camera
    const scene::Handle sun = made.create("distantLight", "sun");
    made.set(sun, "intensity", scene::Value::number(kSunIntensity));
    made.set(sun, "transform", scene::Value::matrix(glm::rotate(glm::mat4(1.0F), glm::radians(kSunTurn), glm::vec3 { 1.0F, 0.0F, 0.0F })));
    made.commit();
    made.apply();
    return out;
}

/**
 * The caustic ball: a smooth glass ball resting on a grey floor at z = 0, marked as a caster, under
 * a small sphere light to one side. A camera above and in front looks down at the ball and its
 * caustic. The scene is committed and applied.
 **/
boost::shared_ptr<scene::Scene> causticBall(bool on, std::uint32_t side, std::uint32_t samples, std::int32_t frame) {
    const boost::shared_ptr<scene::Scene> out = boost::make_shared<scene::Scene>(scene::kinds());
    scene::Scene & made = *out;
    const scene::Handle options = framed(made, side, samples, frame, kBallEye, kBallFov, kBallTurn);
    made.set(options, "mnee", scene::Value::integer(on ? 1 : 0));
    const float edge = kFloorHalf;
    quads(made, "floor", { { -edge, -edge, 0.0F }, { edge, -edge, 0.0F }, { edge, edge, 0.0F }, { -edge, edge, 0.0F } }, grey(made));
    const scene::Handle glass = node(made, "glass", "ND_open_pbr_surface_surfaceshader",
        { { "transmission_weight", scene::Value::number(1.0F) }, { "specular_ior", scene::Value::number(kGlassIor) },
            { "specular_roughness", scene::Value::number(0.0F) } });
    const scene::Handle material = made.create("material", "glass");
    made.set(material, "surface", scene::Value::handle(glass));
    const scene::Handle placed = ball(made, "ball", kBallRadius, glm::vec3 { 0.0F, 0.0F, kBallRadius }, material);
    made.set(placed, "caster", scene::Value::integer(1));
    const scene::Handle lamp = made.create("sphereLight", "lamp");
    made.set(lamp, "radius", scene::Value::number(kLampRadius));
    made.set(lamp, "intensity", scene::Value::number(kLampIntensity));
    made.set(lamp, "transform", scene::Value::matrix(glm::translate(glm::mat4(1.0F), kLampAt)));
    made.commit();
    made.apply();
    return out;
}

/** The scenes the table times, each beside its twin. **/
std::vector<Twin> twins() {
    return { Twin { .name = "guided room", .off = "unguided", .on = "guided", .make = guidedRoom },
        Twin { .name = "caustic ball", .off = "unwalked", .on = "walked", .make = causticBall } };
}

/**
 * A render's picture.
 *
 * @throws std::runtime_error with why the render stopped
 **/
film::Snapshot pictureOf(const integrate::Rendered & rendered) {
    if (!rendered) {
        throw std::runtime_error(rendered.error().describe());
    }
    return *rendered;
}

/** Renders a scene some times on a device, and keeps its picture and the fastest time. **/
Timed timed(device::Device & device, const scene::Scene & scene, std::uint32_t repeats) {
    const boost::shared_ptr<log::Logger> logger = boost::make_shared<log::Logger>();
    Timed out;
    for (std::uint32_t repeat = 0; repeat < repeats; ++repeat) {
        integrate::Profile once;
        out.picture = pictureOf(integrate::render(device, scene, logger, colour::Config(), {}, &once));
        out.seconds = std::min(out.seconds, once.seconds);
    }
    return out;
}

/**
 * The relative mean squared error of a picture's luminance against a converged picture's: each
 * pixel's squared difference over the square of the converged luminance plus kRelativeFloor,
 * averaged over the pixels.
 *
 * @throws std::invalid_argument when their resolutions differ
 **/
double relativeError(const film::Snapshot & picture, const film::Snapshot & converged) {
    if (picture.resolution != converged.resolution) {
        throw std::invalid_argument("a picture and its converged picture differ in resolution");
    }
    double sum = 0.0;
    for (std::uint32_t y = 0; y < picture.resolution.y; ++y) {
        for (std::uint32_t x = 0; x < picture.resolution.x; ++x) {
            const double expected = film::luminance(converged, x, y).value;
            const double difference = film::luminance(picture, x, y).value - expected;
            sum += (difference * difference) / ((expected * expected) + kRelativeFloor);
        }
    }
    return sum / (static_cast<double>(picture.resolution.x) * static_cast<double>(picture.resolution.y));
}

/**
 * A scene's converged picture: the scene with its sampling on, at kConverged times the samples,
 * from another frame.
 **/
film::Snapshot converged(device::Device & device, const Twin & twin, std::uint32_t side, std::uint32_t samples) {
    return timed(device, *twin.make(true, side, samples * kConverged, kConvergedFrame), 1).picture;
}

/**
 * Times a scene and its twin on a device, and prints a row of the table for each, named by the
 * label: the twin with its sampling off, then the scene with it on.
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the side, the samples, then the repeats
void rows(device::Device & device, const std::string & label, const Twin & twin, const film::Snapshot & reference, std::uint32_t side, std::uint32_t samples,
    std::uint32_t repeats) {
    const Timed off = timed(device, *twin.make(false, side, samples, 0), repeats);
    const Timed on = timed(device, *twin.make(true, side, samples, 0), repeats);
    const double taken = static_cast<double>(side) * side * samples;
    const auto row = [&](const char * sampling, const Timed & got) {
        const double error = relativeError(got.picture, reference);
        std::cout << "| " << twin.name << " | " << label << " | " << sampling << " | " << (side * side) << " | " << samples << " | "
                  << fixed(got.seconds * kMilliseconds, 1) << " | " << fixed(taken / got.seconds / kMillion, 3) << " | " << scientific(error, 3) << " | "
                  << scientific(error * got.seconds / off.seconds, 3) << " |\n";
    };
    row(twin.off, off);
    row(twin.on, on);
}

/** Prints the table's header, its device column named by the kind of device. **/
void header(const char * kind) {
    std::cout << "\n| sampled scene | " << kind
              << " | sampling | pixels | samples per pixel | ms | Msamples/s | relative error | relative error at the twin's time |\n";
    std::cout << "|---|---|---|---:|---:|---:|---:|---:|---:|\n";
}

};  // namespace

void sampled(const std::vector<device::cpu::Isa> & isas, bool quick, std::uint32_t repeats) {
    const std::uint32_t side = quick ? kQuickSide : kSide;
    const std::uint32_t samples = quick ? kQuickSamples : kSamples;
    header("isa");
    for (const Twin & twin : twins()) {
        device::CpuDevice newest(0, isas.back());
        const film::Snapshot reference = converged(newest, twin, side, samples);
        for (const device::cpu::Isa isa : isas) {
            device::CpuDevice device(0, isa);
            rows(device, device::isaName(isa), twin, reference, side, samples, repeats);
        }
    }
}

void sampled(device::Device & gpu, bool quick, std::uint32_t repeats) {
    const std::uint32_t side = quick ? kQuickSide : kSide;
    const std::uint32_t samples = quick ? kQuickSamples : kSamples;
    header("gpu");
    for (const Twin & twin : twins()) {
        rows(gpu, gpu.name(), twin, converged(gpu, twin, side, samples), side, samples, repeats);
    }
}

};  // namespace v3d::moya::bench
