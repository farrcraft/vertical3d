/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/colour/Config.h>
#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/device/cpu/Isa.h>
#include <moya/libmoya/film/Compare.h>
#include <moya/libmoya/film/Estimate.h>
#include <moya/libmoya/film/Snapshot.h>
#include <moya/libmoya/integrate/Render.h>
#include <moya/libmoya/scene/Declaration.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Kinds.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/Value.h>

#include <cstdint>
#include <cstring>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <boost/test/unit_test.hpp>

#include <glm/ext/matrix_transform.hpp>
#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include "References.h"
#include "Tracing.h"

namespace v3d::moya::tracing {
namespace {

namespace colour = v3d::moya::colour;
namespace cpu = v3d::moya::device::cpu;
namespace film = v3d::moya::film;
namespace integrate = v3d::moya::integrate;
namespace scene = v3d::moya::scene;
typedef v3d::moya::device::CpuDevice CpuDevice;

/** The side of each picture, in pixels. **/
constexpr std::int32_t kSide = 32;

/** The corners of the region of the picture the ball's caustic lies in, the second past it. **/
constexpr glm::uvec2 kCausticFrom { 8U, 16U };
constexpr glm::uvec2 kCausticTo { 25U, 29U };

/** The OpenPBR surface's shader. **/
constexpr const char * kOpenPbr = "ND_open_pbr_surface_surfaceshader";

/**
 * How the glass ball is lit and rendered. radius is its sphere light's, which is a point when
 * point is true. sampling is how lights are found, and mnee whether manifold walks run. caster
 * marks the ball as a caster, and roughness and ior are its own. samples are each pixel's.
 **/
struct Ball {
    float radius { 0.5F };
    bool point { false };
    std::string sampling { "mis" };
    bool mnee { true };
    bool caster { true };
    float roughness { 0.0F };
    float ior { 1.5F };
    std::uint32_t samples { 256 };
};

/** A shader node of a definition with inputs. **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the node's name, then its definition
scene::Handle node(scene::Scene & scene, const std::string & name, const std::string & definition, const std::vector<std::pair<std::string, scene::Value>> & inputs) {
    const scene::Handle out = scene.create("shader", name);
    scene.set(out, "shader", scene::Value::string(definition));
    for (const auto & [input, value] : inputs) {
        scene.declare(out, scene::Declaration { .name = input, .type = value.type(), .count = static_cast<std::uint32_t>(value.size()), .fallback = value });
        scene.set(out, input, value);
    }
    return out;
}

/** A material of an OpenPBR surface of inputs. **/
scene::Handle surface(scene::Scene & scene, const std::string & name, const std::vector<std::pair<std::string, scene::Value>> & inputs) {
    const scene::Handle out = scene.create("material", name);
    scene.set(out, "surface", scene::Value::handle(node(scene, name, kOpenPbr, inputs)));
    return out;
}

/**
 * A glass ball of radius a half at the origin, over a grey floor a unit below it, under a sphere
 * light three units above it. The camera looks down at the floor from above and behind. The
 * scene is committed and applied.
 **/
void build(scene::Scene & scene, const Ball & ball) {
    const scene::Handle options = scene.create("options", "options");
    const scene::Handle camera = scene.create("camera", "camera");
    scene.set(options, "camera", scene::Value::handle(camera));
    scene.set(options, "resolution", scene::Value::integers({ kSide, kSide }));
    scene.set(options, "samples", scene::Value::integer(static_cast<std::int32_t>(ball.samples)));
    scene.set(options, "lightSampling", scene::Value::string(ball.sampling));
    scene.set(options, "mnee", scene::Value::integer(ball.mnee ? 1 : 0));
    scene.set(camera, "fov", scene::Value::number(40.0F));
    // the camera looks along its +z, so it is turned about x to look down at the floor
    scene.set(camera, "transform", scene::Value::matrix(glm::rotate(moved(0.0F, 1.5F, -3.5F), glm::radians(32.0F), glm::vec3 { 1.0F, 0.0F, 0.0F })));
    const scene::Handle lamp = scene.create("sphereLight", "lamp");
    scene.set(lamp, "radius", scene::Value::number(ball.radius));
    scene.set(lamp, "treatAsPoint", scene::Value::integer(ball.point ? 1 : 0));
    scene.set(lamp, "normalize", scene::Value::integer(1));
    scene.set(lamp, "intensity", scene::Value::number(150.0F));
    scene.set(lamp, "transform", scene::Value::matrix(moved(0.0F, 3.0F, 0.0F)));
    const scene::Handle sphere = scene.create("sphere", "ball");
    scene.set(sphere, "radius", scene::Value::number(0.5F));
    scene.set(sphere, "zmin", scene::Value::number(-0.5F));
    scene.set(sphere, "zmax", scene::Value::number(0.5F));
    const scene::Handle glass = instanced(scene, "ball", sphere, {}, glm::mat4(1.0F));
    scene.set(glass, "material",
        scene::Value::handle(surface(scene, "glass",
            { { "transmission_weight", scene::Value::number(1.0F) }, { "specular_ior", scene::Value::number(ball.ior) },
                { "specular_roughness", scene::Value::number(ball.roughness) } })));
    scene.set(glass, "caster", scene::Value::integer(ball.caster ? 1 : 0));
    const scene::Handle floor = scene.create("disk", "floor");
    scene.set(floor, "radius", scene::Value::number(20.0F));
    // the disk faces +z in its own space, so it is turned to lie under the ball
    const scene::Handle ground = instanced(scene, "floor", floor, {}, glm::rotate(moved(0.0F, -1.0F, 0.0F), glm::radians(90.0F), glm::vec3 { 1.0F, 0.0F, 0.0F }));
    scene.set(ground, "material", scene::Value::handle(surface(scene, "grey", { { "base_color", scene::Value::colour(glm::vec3 { 0.8F }) } })));
    scene.commit();
    scene.apply();
}

/** The glass ball's picture, on a number of threads and an instruction set at most. **/
film::Snapshot ballOf(const Ball & ball, unsigned int threads = 0, cpu::Isa newest = cpu::Isa::Avx512) {
    scene::Scene scene(scene::kinds());
    build(scene, ball);
    CpuDevice device(threads, newest);
    return integrate::render(device, scene, {}, colour::Config()).value();
}

/** The mean luminance of the region the ball's caustic lies in, with its standard error. **/
film::Estimate caustic(const film::Snapshot & picture) {
    return film::mean(picture, kCausticFrom, kCausticTo);
}

/** The mean luminance of a whole picture, with its standard error. **/
film::Estimate whole(const film::Snapshot & picture) {
    return film::mean(picture, glm::uvec2 { 0U }, glm::uvec2 { static_cast<std::uint32_t>(picture.resolution.x), static_cast<std::uint32_t>(picture.resolution.y) });
}

/** Whether two snapshots hold the same floats, bit for bit, and the same counts of samples. **/
bool sameBytes(const film::Snapshot & one, const film::Snapshot & other) {
    return one.values.size() == other.values.size() && one.samples == other.samples &&
        std::memcmp(one.values.data(), other.values.data(), one.values.size() * sizeof(float)) == 0;
}

/**
 * The glass ball's caustic, from its sphere light, as the BSDF finds it with many samples. Its
 * caustic is found where light samples are found, so the BSDF's samples are weighed against them
 * by multiple importance sampling, but no walk runs.
 **/
const film::Snapshot & foundByBsdf() {
    static const film::Snapshot out = ballOf({ .mnee = false, .samples = 1024 });
    return out;
}

// a glass ball's caustic on the floor from a sphere light, found by manifold walks alone, agrees
// with the caustic the BSDF finds. A light sample whose walk finds a path's chain takes all of its
// light, and the BSDF keeps the light of a chain no walk finds.
BOOST_AUTO_TEST_CASE(moya_caustics_a_walk_finds_the_caustic_the_bsdf_finds_test) {
    const film::Snapshot walked = ballOf({ .sampling = "light" });
    BOOST_TEST(film::sigmas(caustic(walked), caustic(foundByBsdf())) < 4.0F);
}

// with multiple importance sampling, the walk's caustic is weighed against the BSDF's: the two
// together agree with the caustic the BSDF finds, with less error than the BSDF's alone
BOOST_AUTO_TEST_CASE(moya_caustics_a_walk_and_the_bsdf_are_weighed_together_test) {
    const film::Snapshot walked = ballOf({});
    BOOST_TEST(film::sigmas(caustic(walked), caustic(foundByBsdf())) < 4.0F);
    const film::Snapshot plain = ballOf({ .mnee = false });
    BOOST_TEST(caustic(walked).error < 0.9F * caustic(plain).error, "walked " << caustic(walked).error << " against " << caustic(plain).error);
}

// a point light's caustic, which no path can meet, agrees with the caustic of a small sphere light
// of the same power. The sphere converges to the point as it shrinks. A ball that bends light a
// little brings each point of its caustic one chain, and the walk finds all of either's caustic.
BOOST_AUTO_TEST_CASE(moya_caustics_a_points_caustic_is_a_small_spheres_test) {
    const film::Snapshot pointed = ballOf({ .radius = 0.02F, .point = true, .ior = 1.1F });
    const film::Snapshot small = ballOf({ .radius = 0.02F, .ior = 1.1F });
    BOOST_TEST(film::sigmas(caustic(pointed), caustic(small)) < 4.0F);
    const film::Snapshot shadowed = ballOf({ .radius = 0.02F, .point = true, .mnee = false, .ior = 1.1F });
    BOOST_TEST(film::sigmas(caustic(pointed), caustic(shadowed)) > 10.0F);
}

// a rough ball, walked as a smooth one and weighed by its BSDF, casts the point light's caustic
// that light samples through its rough surface find, with less error, and counts it once
BOOST_AUTO_TEST_CASE(moya_caustics_a_rough_caster_casts_a_points_caustic_once_test) {
    const film::Snapshot rough = ballOf({ .radius = 0.02F, .point = true, .roughness = 0.2F });
    const film::Snapshot plain = ballOf({ .radius = 0.02F, .point = true, .mnee = false, .roughness = 0.2F, .samples = 1024 });
    BOOST_TEST(film::sigmas(caustic(rough), caustic(plain)) < 4.0F);
    const film::Snapshot same = ballOf({ .radius = 0.02F, .point = true, .mnee = false, .roughness = 0.2F });
    BOOST_TEST(caustic(rough).error < 0.75F * caustic(same).error, "walked " << caustic(rough).error << " against " << caustic(same).error);
}

// a scene that marks no caster renders the bytes it renders without walks
BOOST_AUTO_TEST_CASE(moya_caustics_no_caster_keeps_the_bytes_test) {
    BOOST_TEST(sameBytes(ballOf({ .caster = false, .samples = 16 }), ballOf({ .mnee = false, .caster = false, .samples = 16 })));
}

// a render with walks gives the same bytes on one thread and on every thread, and on every
// instruction set
BOOST_AUTO_TEST_CASE(moya_caustics_a_walked_render_is_the_same_on_every_run_test) {
    const Ball ball { .radius = 0.02F, .point = true, .samples = 16 };
    const film::Snapshot every = ballOf(ball);
    BOOST_TEST(sameBytes(ballOf(ball, 1), every));
    for (const cpu::Isa isa : { cpu::Isa::Sse42, cpu::Isa::Avx2 }) {
        BOOST_TEST(sameBytes(ballOf(ball, 0, isa), every));
    }
}

#ifndef MOYA_RGB

/**
 * A change to volumes-glass.rib that marks its glass and its liquid, turns walks on, and moves the
 * camera low beside the ball, looking back at the floor under it, where the distant light's
 * caustic falls.
 **/
void walkedFromBeside(scene::Scene & scene, bool walks) {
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
}

// the zero-angle distant light of volumes-glass.rib casts a caustic through its glass and the
// liquid inside it, which only walks find, so the floor under the ball is brighter with them
BOOST_AUTO_TEST_CASE(moya_caustics_a_distant_light_casts_a_caustic_through_the_glass_test) {
    CpuDevice device;
    const film::Snapshot plain = references::rendered(device, "volumes-glass", [](scene::Scene & scene) { walkedFromBeside(scene, false); });
    const film::Snapshot walked = references::rendered(device, "volumes-glass", [](scene::Scene & scene) { walkedFromBeside(scene, true); });
    BOOST_TEST(whole(walked).value > whole(plain).value);
    BOOST_TEST(film::sigmas(whole(walked), whole(plain)) > 8.0F);
}

#endif

};  // namespace
};  // namespace v3d::moya::tracing
