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
#include <moya/tests/support/References.h>
#include <moya/tests/support/Tracing.h>

#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

#include <boost/test/unit_test.hpp>

#include <glm/ext/matrix_transform.hpp>
#include <glm/trigonometric.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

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

/** The light path expressions the ball's channels hold: light the floor gathers from a light at
 * once, light it gathers through singular transmissions, and the lamp's light group. **/
const char * const kExpressions[] = { "C<R.>L", "C<R.><TS>+L", "C.*<L.'lamp'>" };

/** The most a channel strays from what it should equal, as a share of it, by float rounding. **/
constexpr float kRounding = 1.0e-4F;

/** The OpenPBR surface's shader. **/
constexpr const char * kOpenPbr = "ND_open_pbr_surface_surfaceshader";

/**
 * How the glass ball is lit and rendered. radius is its sphere light's, which is a point when
 * point is true. sampling is how lights are found, and mnee whether manifold walks run. caster
 * marks the ball as a caster, and roughness and ior are its own. samples are each pixel's.
 * expressions puts the lamp in the group lamp and writes a channel of each of kExpressions.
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
    bool expressions { false };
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
    if (ball.expressions) {
        scene.set(lamp, "lightGroup", scene::Value::string("lamp"));
        std::vector<scene::Handle> channels;
        for (std::size_t i = 0; i < std::size(kExpressions); ++i) {
            const scene::Handle channel = scene.create("channel", "channel" + std::to_string(i));
            scene.set(channel, "sourceType", scene::Value::string("lpe"));
            scene.set(channel, "sourceName", scene::Value::string(kExpressions[i]));
            scene.set(channel, "components", scene::Value::integer(3));
            channels.push_back(channel);
        }
        const scene::Handle output = scene.create("output", "picture");
        scene.set(output, "file", scene::Value::string("picture.exr"));
        scene.set(output, "channels", scene::Value::handles(channels));
    }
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

/** Whether two snapshots hold the same floats, bit for bit, and the same counts of samples. **/
bool sameBytes(const film::Snapshot & one, const film::Snapshot & other) {
    return one.values.size() == other.values.size() && one.samples == other.samples &&
        std::memcmp(one.values.data(), other.values.data(), one.values.size() * sizeof(float)) == 0;
}

/**
 * The sum of the first component of a channel of kExpressions over the region the ball's caustic
 * lies in, or of the beauty's when channel is negative.
 **/
double inCaustic(const film::Snapshot & picture, std::int32_t channel) {
    const std::uint32_t offset = channel < 0 ? 0U : picture.offset("channel" + std::to_string(channel));
    double out = 0.0;
    for (std::uint32_t y = kCausticFrom.y; y < kCausticTo.y; ++y) {
        for (std::uint32_t x = kCausticFrom.x; x < kCausticTo.x; ++x) {
            out += picture.at(x, y, offset);
        }
    }
    return out;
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

// a point light's caustic that a walk finds reaches the channel of light gathered through the
// ball's singular transmissions, and the lamp's light group. It does not reach the channel of
// light the floor gathers at once, which holds the bytes it holds without walks. The caustic
// channel holds most of what the walks add, and the group, the whole scene's light, holds the
// beauty.
BOOST_AUTO_TEST_CASE(moya_caustics_a_walked_caustic_reaches_a_caustic_expression_test) {
    const Ball ball { .radius = 0.02F, .point = true, .ior = 1.1F, .samples = 16, .expressions = true };
    const film::Snapshot walked = ballOf(ball);
    Ball unwalked = ball;
    unwalked.mnee = false;
    const film::Snapshot plain = ballOf(unwalked);
    const double added = inCaustic(walked, -1) - inCaustic(plain, -1);
    BOOST_TEST(added > 0.0);
    BOOST_TEST(inCaustic(walked, 1) > 0.9 * added, "caustic " << inCaustic(walked, 1) << " of " << added << " added");
    BOOST_TEST(inCaustic(plain, 1) == 0.0);
    const std::uint32_t direct = walked.offset("channel0");
    const std::uint32_t group = walked.offset("channel2");
    for (std::uint32_t y = 0; y < static_cast<std::uint32_t>(kSide); ++y) {
        for (std::uint32_t x = 0; x < static_cast<std::uint32_t>(kSide); ++x) {
            BOOST_TEST_CONTEXT("pixel " << x << ", " << y) {
                for (std::uint32_t component = 0; component < 3U; ++component) {
                    BOOST_TEST(std::bit_cast<std::uint32_t>(walked.at(x, y, direct + component)) == std::bit_cast<std::uint32_t>(plain.at(x, y, direct + component)));
                    const float beauty = walked.at(x, y, component);
                    BOOST_TEST(std::fabs(walked.at(x, y, group + component) - beauty) <= kRounding * std::fmax(beauty, 1.0F));
                }
            }
        }
    }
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

/** The mean luminance of a whole picture, with its standard error. **/
film::Estimate whole(const film::Snapshot & picture) {
    return film::mean(picture, glm::uvec2 { 0U }, glm::uvec2 { static_cast<std::uint32_t>(picture.resolution.x), static_cast<std::uint32_t>(picture.resolution.y) });
}

// the zero-angle distant light of volumes-glass.rib casts a caustic through its glass and the
// liquid inside it, which only walks find, so the floor under the ball is brighter with them
BOOST_AUTO_TEST_CASE(moya_caustics_a_distant_light_casts_a_caustic_through_the_glass_test) {
    CpuDevice device;
    const film::Snapshot plain = references::rendered(device, "volumes-glass", references::glassFromBeside(false));
    const film::Snapshot walked = references::rendered(device, "volumes-glass", references::glassFromBeside(true));
    BOOST_TEST(whole(walked).value > whole(plain).value);
    BOOST_TEST(film::sigmas(whole(walked), whole(plain)) > 8.0F);
}

#endif

};  // namespace
};  // namespace v3d::moya::tracing
