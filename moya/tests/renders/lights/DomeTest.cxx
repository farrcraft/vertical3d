/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/film/Compare.h>
#include <moya/libmoya/film/Estimate.h>
#include <moya/libmoya/kernel/light/Dome.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Kinds.h>
#include <moya/libmoya/scene/Placement.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/Value.h>
#include <moya/tests/renders/lights/Lighting.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include <boost/test/unit_test.hpp>

#include <glm/ext/matrix_transform.hpp>
#include <glm/geometric.hpp>
#include <glm/mat3x3.hpp>
#include <glm/mat4x4.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::moya::tracing {
namespace {

namespace film = v3d::moya::film;
namespace kernel = v3d::moya::kernel;
namespace scene = v3d::moya::scene;

using lighting::imageFile;
using lighting::kPi;
using lighting::kSide;
using lighting::litPlane;
using lighting::rendered;
using lighting::sky;

/** The texel a bright texel test lights, of an image of kDomeWidth by kDomeHeight. **/
constexpr std::uint32_t kDomeWidth = 64;
constexpr std::uint32_t kDomeHeight = 32;
constexpr std::uint32_t kLitColumn = 6;
constexpr std::uint32_t kLitRow = 12;

/** The image of a dome of a width and a height, black but for one texel. **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the size, then the texel
std::vector<glm::vec3> oneTexel(const glm::uvec2 & size, const glm::uvec2 & lit, float value) {
    std::vector<glm::vec3> out(static_cast<std::size_t>(size.x) * size.y, glm::vec3 { 0.0F });
    out[(static_cast<std::size_t>(lit.y) * size.x) + lit.x] = glm::vec3 { value };
    return out;
}

// a dome's image is laid out as OpenEXR lays out latitude and longitude: its middle faces +z, a
// quarter of the way in from its left +x, and its top +y. A direction and its place in the image
// are each other's
BOOST_AUTO_TEST_CASE(moya_lights_a_domes_image_faces_as_usdlux_lays_it_out_test) {
    BOOST_TEST(glm::distance(kernel::light::domeDirection(glm::vec2 { 0.5F, 0.5F }), glm::vec3 { 0.0F, 0.0F, 1.0F }) < 1.0e-6F);
    BOOST_TEST(glm::distance(kernel::light::domeDirection(glm::vec2 { 0.25F, 0.5F }), glm::vec3 { 1.0F, 0.0F, 0.0F }) < 1.0e-6F);
    BOOST_TEST(glm::distance(kernel::light::domeDirection(glm::vec2 { 0.75F, 0.5F }), glm::vec3 { -1.0F, 0.0F, 0.0F }) < 1.0e-6F);
    BOOST_TEST(glm::distance(kernel::light::domeDirection(glm::vec2 { 0.5F, 0.0F }), glm::vec3 { 0.0F, 1.0F, 0.0F }) < 1.0e-6F);
    for (const glm::vec2 at : { glm::vec2 { 0.1F, 0.4F }, glm::vec2 { 0.7F, 0.9F }, glm::vec2 { 0.45F, 0.2F } }) {
        BOOST_TEST(glm::distance(kernel::light::domePlace(kernel::light::domeDirection(at)), at) < 1.0e-5F);
    }
}

// a white plane under a dome of an image of one everywhere sends back one, by light samples
// alone, by BSDF samples alone and by both
BOOST_AUTO_TEST_CASE(moya_lights_a_dome_of_one_colour_gives_the_furnace_test) {
    const std::string path = imageFile("even", 16, 8, std::vector<glm::vec3>(std::size_t { 128 }, glm::vec3 { 1.0F }));
    for (const char * strategy : { "bsdf", "light", "mis" }) {
        BOOST_TEST_CONTEXT(strategy) {
            scene::Scene scene(scene::kinds());
            litPlane(scene, strategy, 64, 0.25F);
            sky(scene, path);
            BOOST_TEST(film::sigmas(film::mean(rendered(scene), { 0, 0 }, { kSide, kSide }), 1.0F) < 3.0F);
        }
    }
}

/**
 * The radiance a white diffuse plane facing -z sends back under one texel of a dome of a value,
 * turned into the world. It is the value times the integral over the texel of the cosine to the
 * plane's normal, over pi.
 **/
float underTexel(float value, const glm::mat4 & turn) {
    constexpr std::uint32_t kSteps = 64;
    double sum = 0.0;
    const double cell = 1.0 / (static_cast<double>(kDomeWidth) * kSteps * kDomeHeight * kSteps);
    for (std::uint32_t row = 0; row < kSteps; ++row) {
        for (std::uint32_t column = 0; column < kSteps; ++column) {
            const glm::vec2 at { (static_cast<float>(kLitColumn) + ((static_cast<float>(column) + 0.5F) / kSteps)) / kDomeWidth,
                (static_cast<float>(kLitRow) + ((static_cast<float>(row) + 0.5F) / kSteps)) / kDomeHeight };
            const glm::vec3 local = kernel::light::domeDirection(at);
            const glm::vec3 towards = glm::mat3(turn) * local;
            const double across = std::sqrt(1.0 - (static_cast<double>(local.y) * local.y));
            sum += std::fmax(0.0, -static_cast<double>(towards.z)) * kernel::light::kTwicePiSquared * across * cell;
        }
    }
    return static_cast<float>(value * sum / kPi);
}

// a dome of one bright texel lights a plane as its closed form says, by light samples alone and by
// both, and as a distant light from the texel's middle does. Turned a quarter about y, it lights
// the plane as the turned closed form says. Turned half about y, the texel lies behind the plane,
// and lights nothing
BOOST_AUTO_TEST_CASE(moya_lights_a_dome_of_one_bright_texel_lights_as_a_distant_light_test) {
    constexpr float kBright = 500.0F;
    const std::string path = imageFile("texel", kDomeWidth, kDomeHeight, oneTexel({ kDomeWidth, kDomeHeight }, { kLitColumn, kLitRow }, kBright));
    const auto lit = [&](const char * strategy, const glm::mat4 & turn) {
        scene::Scene scene(scene::kinds());
        litPlane(scene, strategy, 64, 0.25F);
        scene.set(sky(scene, path), "transform", scene::Value::matrix(turn));
        return film::mean(rendered(scene), { 0, 0 }, { kSide, kSide });
    };
    const glm::mat4 quarter = glm::rotate(glm::mat4(1.0F), glm::radians(90.0F), glm::vec3 { 0.0F, 1.0F, 0.0F });
    const float expected = underTexel(kBright, glm::mat4(1.0F));
    for (const char * strategy : { "light", "mis" }) {
        BOOST_TEST_CONTEXT(strategy) {
            BOOST_TEST(film::sigmas(lit(strategy, glm::mat4(1.0F)), expected) < 3.0F);
            BOOST_TEST(film::sigmas(lit(strategy, quarter), underTexel(kBright, quarter)) < 3.0F);
        }
    }
    BOOST_TEST(std::fabs(underTexel(kBright, quarter) - expected) > 0.1F * expected);
    BOOST_TEST(lit("light", glm::rotate(glm::mat4(1.0F), glm::radians(180.0F), glm::vec3 { 0.0F, 1.0F, 0.0F })).value == 0.0F);

    // the texel's solid angle and middle, which a distant light of its irradiance shines from
    const float band = std::sin(kPi * (0.5F - (static_cast<float>(kLitRow) / kDomeHeight))) - std::sin(kPi * (0.5F - (static_cast<float>(kLitRow + 1U) / kDomeHeight)));
    const float angle = 2.0F * kPi * band / kDomeWidth;
    const glm::vec3 middle = kernel::light::domeDirection(
        glm::vec2 { (static_cast<float>(kLitColumn) + 0.5F) / kDomeWidth, (static_cast<float>(kLitRow) + 0.5F) / kDomeHeight });
    scene::Scene scene(scene::kinds());
    litPlane(scene, "light", 16, 0.25F);
    const scene::Handle sun = scene.create("distantLight", "sun");
    scene.set(sun, "angle", scene::Value::number(0.0F));
    scene.set(sun, "intensity", scene::Value::number(kBright * angle));
    scene.set(sun, "transform", scene::Value::matrix(scene::aimed(glm::vec3 { 0.0F }, -middle)));
    const float distant = film::mean(rendered(scene), { 0, 0 }, { kSide, kSide }).value;
    BOOST_TEST(std::fabs((distant / expected) - 1.0F) < 0.01F);
}

// light samples, BSDF samples and both give the same picture of a plane under a varied image: a
// gradient from the top down, with a brighter patch facing the plane
BOOST_AUTO_TEST_CASE(moya_lights_each_strategy_gives_one_picture_of_a_varied_dome_test) {
    std::vector<glm::vec3> texels;
    for (std::uint32_t row = 0; row < 16U; ++row) {
        for (std::uint32_t column = 0; column < 32U; ++column) {
            const bool patch = column >= 2U && column < 6U && row >= 5U && row < 9U;
            texels.push_back(glm::vec3 { 0.2F + (0.05F * static_cast<float>(row)), 0.3F, 0.1F } + glm::vec3 { patch ? 20.0F : 0.0F });
        }
    }
    const std::string path = imageFile("varied", 32, 16, texels);
    const auto lit = [&](const char * strategy) {
        scene::Scene scene(scene::kinds());
        litPlane(scene, strategy, 256, 0.25F);
        sky(scene, path);
        return film::mean(rendered(scene), { 0, 0 }, { kSide, kSide });
    };
    const film::Estimate both = lit("mis");
    BOOST_TEST(film::sigmas(lit("light"), both) < 3.0F);
    BOOST_TEST(film::sigmas(lit("bsdf"), both) < 3.0F);
    BOOST_TEST(both.value > 0.5F);
}

// a dome stretched twice as far along y as along x and z draws its directions by their density in
// the world, so light samples and BSDF samples give one picture of it
BOOST_AUTO_TEST_CASE(moya_lights_a_stretched_dome_gives_one_picture_by_each_strategy_test) {
    std::vector<glm::vec3> texels;
    for (std::uint32_t row = 0; row < 16U; ++row) {
        for (std::uint32_t column = 0; column < 32U; ++column) {
            const bool patch = column >= 2U && column < 6U && row >= 5U && row < 9U;
            texels.push_back(glm::vec3 { 0.2F + (0.05F * static_cast<float>(row)), 0.3F, 0.1F } + glm::vec3 { patch ? 20.0F : 0.0F });
        }
    }
    const std::string path = imageFile("stretched", 32, 16, texels);
    const auto lit = [&](const char * strategy) {
        scene::Scene scene(scene::kinds());
        litPlane(scene, strategy, 256, 0.25F);
        scene.set(sky(scene, path), "transform", scene::Value::matrix(glm::scale(glm::mat4(1.0F), glm::vec3 { 1.0F, 2.0F, 1.0F })));
        return film::mean(rendered(scene), { 0, 0 }, { kSide, kSide });
    };
    const film::Estimate bsdf = lit("bsdf");
    BOOST_TEST(film::sigmas(lit("light"), bsdf) < 3.0F);
    BOOST_TEST(film::sigmas(lit("mis"), bsdf) < 3.0F);
}

// a dome reads its image in latitude and longitude. A format of another layout, or a file that
// says it is a cube map, lights nothing, though latitude and longitude light the same image
BOOST_AUTO_TEST_CASE(moya_lights_a_dome_of_another_layout_emits_nothing_test) {
    const std::vector<glm::vec3> even(std::size_t { 128 }, glm::vec3 { 1.0F });
    const auto lit = [](const std::string & path, const char * format) {
        scene::Scene scene(scene::kinds());
        litPlane(scene, "mis", 16, 0.25F);
        scene.set(sky(scene, path), "format", scene::Value::string(format));
        return film::mean(rendered(scene), { 0, 0 }, { kSide, kSide }).value;
    };
    const std::string plain = imageFile("plain", 16, 8, even);
    const std::string cube = imageFile("cube", 16, 8, even, true);
    BOOST_TEST(lit(plain, "latlong") > 0.5F);
    BOOST_TEST(lit(plain, "automatic") > 0.5F);
    BOOST_TEST(lit(plain, "angular") == 0.0F);
    BOOST_TEST(lit(cube, "automatic") == 0.0F);
}

};  // namespace

};  // namespace v3d::moya::tracing
