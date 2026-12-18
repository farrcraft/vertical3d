/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/log/Logger.h>
#include <api/rib/Reader.h>
#include <moya/libmoya/colour/Config.h>
#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/integrate/Render.h>
#include <moya/libmoya/ri/SceneClient.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Kinds.h>
#include <moya/libmoya/scene/Scene.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <sstream>
#include <string>
#include <vector>

#include <boost/filesystem/path.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>

#include <glm/vec3.hpp>

namespace {

namespace device = v3d::moya::device;
namespace integrate = v3d::moya::integrate;
namespace scene = v3d::moya::scene;

/** The picture's side, in pixels. **/
constexpr std::size_t kSide = 16;

/**
 * A RIB file of a square that fills the picture, lit by a dome, under the shading requests given,
 * with the suite's compiled shaders on the shader search path.
 **/
std::string staged(const std::string & shading) {
    const std::string shaders = boost::filesystem::path(V3D_MOYA_OSL_RAMP).parent_path().generic_string();
    return "Option \"searchpath\" \"string shader\" [\"" + shaders + "\"]\n"
           "Format 16 16 1\nPixelSamples 2 2\nProjection \"orthographic\"\nScreenWindow -1 1 -1 1\nTranslate 0 0 5\n"
           "WorldBegin\n"
           "Light \"PxrDomeLight\" \"sky\"\n" +
           shading + "Polygon \"P\" [-1 -1 0  1 -1 0  1 1 0  -1 1 0]\nWorldEnd\n";
}

/** The scene a RIB file makes through moya's client, with every request recognised. **/
void read(scene::Scene & made, const std::string & requests) {
    const boost::shared_ptr<v3d::log::Logger> logger = boost::make_shared<v3d::log::Logger>();
    v3d::moya::ri::SceneClient client(made, logger);
    client.frame([&made]() {
        made.apply();
    });
    std::istringstream stream(requests);
    v3d::rib::Reader reader(logger);
    BOOST_TEST_REQUIRE(reader.read(stream, &client).has_value());
    BOOST_TEST(reader.unrecognised().empty());
}

/** The floats of the picture a RIB file renders on the CPU. **/
std::vector<float> rendered(const std::string & requests) {
    scene::Scene made(scene::kinds());
    read(made, requests);
    device::CpuDevice device(0);
    const integrate::Rendered picture = integrate::render(device, made, {}, v3d::moya::colour::Config());
    BOOST_TEST_REQUIRE(picture.has_value(), (picture.has_value() ? std::string() : picture.error().reason));
    return picture->values;
}

/** The largest difference between two pictures of one size, or infinity for two sizes. **/
float apart(const std::vector<float> & one, const std::vector<float> & other) {
    if (one.size() != other.size() || one.empty()) {
        return INFINITY;
    }
    float out = 0.0F;
    for (std::size_t i = 0; i < one.size(); ++i) {
        out = std::fmax(out, std::fabs(one[i] - other[i]));
    }
    return out;
}

/** The mean of each of a picture's first three channels. **/
glm::vec3 meanOf(const std::vector<float> & picture) {
    const std::size_t channels = picture.size() / (kSide * kSide);
    BOOST_TEST_REQUIRE(channels >= 3U);
    glm::vec3 out { 0.0F };
    for (std::size_t i = 0; i < picture.size(); i += channels) {
        out += glm::vec3 { picture[i], picture[i + 1U], picture[i + 2U] };
    }
    return out / static_cast<float>(kSide * kSide);
}

// a RIB Pattern that names the OSL shader ramp on the shader search path feeds OpenPBR's base
// colour, and renders the picture its twin in MaterialX renders
BOOST_AUTO_TEST_CASE(moya_osl_rib_pattern_renders_as_its_twin_in_materialx_test) {
    const std::string ramped = staged("Pattern \"ramp\" \"r\" \"float gain\" [0.5]\n"
                                      "Bxdf \"ND_open_pbr_surface_surfaceshader\" \"plastic\" \"reference color base_color\" [\"r:Cout\"]\n");
    scene::Scene described(scene::kinds());
    read(described, ramped);
    std::size_t osl = 0;
    for (const scene::Handle & shader : described.objects("shader")) {
        if (described.value(shader, "language").stringArray().front() == "osl") {
            ++osl;
            BOOST_TEST(described.value(shader, "shader").stringArray().front() == "ramp");
        }
    }
    BOOST_TEST(osl == 1U);

    const std::vector<float> picture = rendered(ramped);
    const std::vector<float> twin = rendered(staged("Pattern \"ND_position_vector3\" \"position\"\n"
                                                    "Pattern \"ND_multiply_vector3FA\" \"times\" \"reference vector in1\" [\"position\"] \"float in2\" [0.5]\n"
                                                    "Pattern \"ND_add_vector3FA\" \"plus\" \"reference vector in1\" [\"times\"] \"float in2\" [0.5]\n"
                                                    "Bxdf \"ND_open_pbr_surface_surfaceshader\" \"plastic\" \"reference color base_color\" [\"plus\"]\n"));
    BOOST_TEST(std::ranges::minmax(picture).min != std::ranges::minmax(picture).max);
    BOOST_TEST(apart(picture, twin) < 1.0e-4F);
}

// a RIB Bxdf that names an OSL surface is the material's surface, whose closures render as its
// twin, OpenPBR's opaque base of the same parameters, does
BOOST_AUTO_TEST_CASE(moya_osl_rib_bxdf_renders_as_its_openpbr_twin_test) {
    const std::string inputs = "\"color base_color\" [0.8 0.4 0.2] \"float base_diffuse_roughness\" [0] \"float specular_roughness\" [0.3] "
                               "\"float specular_ior\" [1.5]\n";
    const glm::vec3 one = meanOf(rendered(staged("Bxdf \"layered\" \"layered\" " + inputs)));
    const glm::vec3 other = meanOf(rendered(staged("Bxdf \"ND_open_pbr_surface_surfaceshader\" \"plastic\" " + inputs)));
    BOOST_TEST(one.x > 0.1F);
    for (int i = 0; i < 3; ++i) {
        BOOST_TEST(one[i] == other[i], boost::test_tools::tolerance(0.02F));
    }
}

};  // namespace
