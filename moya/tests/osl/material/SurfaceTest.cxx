/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/colour/Config.h>
#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/integrate/Render.h>
#include <moya/libmoya/material/Compile.h>
#include <moya/libmoya/material/Library.h>
#include <moya/libmoya/scene/Declaration.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Kinds.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/Value.h>
#include <moya/tests/osl/support/Generated.h>
#include <moya/tests/support/Tracing.h>

#include <MaterialXCore/Definition.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include <boost/test/unit_test.hpp>

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

namespace v3d::moya::tracing {
namespace {

namespace device = v3d::moya::device;
namespace material = v3d::moya::material;
namespace scene = v3d::moya::scene;

using Inputs = std::vector<std::pair<std::string, scene::Value>>;

constexpr const char * kOpenPbr = "ND_open_pbr_surface_surfaceshader";

/** The side of the pictures rendered, in pixels. **/
constexpr std::int32_t kSide = 32;

/**
 * How far each channel's mean of OpenPBR written in OSL may lie from its document's, as a share of
 * the document's. The two draw the same samples where their closures are the same, and the
 * comparison runs at the points they share.
 **/
constexpr float kAgree = 0.005F;

/**
 * How far apart the two lie, at least, where MaterialX's OSL of OpenPBR is known to differ from
 * moya's OpenPBR, as a share of the document's mean.
 **/
constexpr float kDiffer = 0.05F;

/** A set of OpenPBR's inputs, how near its two renders lie, and why, when nearer than kAgree. **/
struct Case {
    const char * name;
    Inputs inputs;
    float bound { kAgree };
    const char * why { nullptr };
};

/**
 * A node of an OSL shader of a file, or of a MaterialX definition, by its language, with its
 * inputs.
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the name, then the shader
scene::Handle node(scene::Scene & scene, const std::string & name, const std::string & shader, const std::string & language, const Inputs & inputs) {
    const scene::Handle out = scene.create("shader", name);
    scene.set(out, "shader", scene::Value::string(shader));
    scene.set(out, "language", scene::Value::string(language));
    for (const auto & [input, value] : inputs) {
        scene.declare(out, scene::Declaration { .name = input, .type = value.type(), .count = static_cast<std::uint32_t>(value.size()), .fallback = value });
        scene.set(out, input, value);
    }
    return out;
}

/**
 * A scene of a unit sphere of a surface under a dome, which fills most of the picture of a camera
 * along +z.
 **/
void stage(scene::Scene & scene, const scene::Handle & surface) {
    const scene::Handle options = scene.create("options", "options");
    const scene::Handle camera = scene.create("camera", "camera");
    scene.set(options, "camera", scene::Value::handle(camera));
    scene.set(options, "resolution", scene::Value::integers({ kSide, kSide }));
    scene.set(options, "samples", scene::Value::integer(256));
    scene.set(camera, "screen", scene::Value::floats({ -1.1F, 1.1F, -1.1F, 1.1F }));
    scene.set(camera, "transform", scene::Value::matrix(moved(0.0F, 0.0F, -5.0F)));
    scene.create("domeLight", "sky");
    // a mesh, so that the sphere's emission makes a light
    const scene::Handle ball = mesh(scene, "ball", sphere());
    const scene::Handle held = scene.create("material", "held");
    scene.set(held, "surface", scene::Value::handle(surface));
    scene.set(instanced(scene, "placed", ball, {}, glm::mat4(1.0F)), "material", scene::Value::handle(held));
    scene.commit();
    scene.apply();
}

/** The mean of each channel of a staged scene's picture, rendered on the CPU. **/
glm::vec3 meanOf(const scene::Scene & scene) {
    device::CpuDevice device(0);
    const integrate::Rendered picture = integrate::render(device, scene, {}, colour::Config());
    BOOST_TEST_REQUIRE(picture.has_value(), (picture.has_value() ? std::string() : picture.error().reason));
    const std::size_t channels = picture->values.size() / static_cast<std::size_t>(kSide * kSide);
    BOOST_TEST_REQUIRE(channels >= 3U);
    glm::vec3 out { 0.0F };
    for (std::size_t i = 0; i < picture->values.size(); i += channels) {
        out += glm::vec3 { picture->values[i], picture->values[i + 1U], picture->values[i + 2U] };
    }
    return out / static_cast<float>(kSide * kSide);
}

/** The largest difference of two means' channels, as a share of the second's. **/
float apart(const glm::vec3 & one, const glm::vec3 & other) {
    float out = 0.0F;
    for (int i = 0; i < 3; ++i) {
        out = std::fmax(out, std::fabs(one[i] - other[i]) / std::fmax(other[i], 1.0e-6F));
    }
    return out;
}

/** The means of a case's sphere as OSL of a shader file writes it, and as its document does. **/
std::pair<glm::vec3, glm::vec3> rendered(const osl::Generated & source, const Inputs & inputs) {
    Inputs written;
    for (const auto & [name, value] : inputs) {
        written.emplace_back(source.parameters.at(name), value);
    }
    scene::Scene osl(scene::kinds());
    stage(osl, node(osl, "written", source.file.string(), "osl", written));
    std::vector<std::string> primvars { "N", "Cs", "tangent", "st" };
    const material::Compiled compiled = material::compile(material::Library::installed().value(), osl, osl.objects("material").front(), primvars);
    BOOST_TEST(compiled.reports.empty(), (compiled.reports.empty() ? std::string() : compiled.reports.front()));
    BOOST_TEST(compiled.material.closured == 1U);
    scene::Scene twin(scene::kinds());
    stage(twin, node(twin, "document", kOpenPbr, "materialx", inputs));
    return { meanOf(osl), meanOf(twin) };
}

/** The cases whose OSL renders as their document does. **/
std::vector<Case> agreeing() {
    const char * darkening = "MaterialX's OpenPBR darkens the base under a coat by an albedo it estimates from the base colour, and moya's by the base's own";
    return {
        { .name = "the defaults", .inputs = {} },
        { .name = "a coloured base", .inputs = { { "base_color", scene::Value::colour(glm::vec3 { 0.8F, 0.4F, 0.2F }) }, { "specular_roughness", scene::Value::number(0.3F) } } },
        { .name = "a rough diffuse base", .inputs = { { "base_diffuse_roughness", scene::Value::number(1.0F) } } },
        { .name = "a metal", .inputs = { { "base_metalness", scene::Value::number(1.0F) }, { "specular_roughness", scene::Value::number(0.2F) } } },
        { .name = "an anisotropic specular", .inputs = { { "specular_roughness_anisotropy", scene::Value::number(0.7F) } } },
        { .name = "a transmission that reflects nothing",
            .inputs = { { "transmission_weight", scene::Value::number(1.0F) }, { "specular_weight", scene::Value::number(0.0F) } } },
        { .name = "a subsurface",
            .inputs = { { "subsurface_weight", scene::Value::number(1.0F) }, { "subsurface_color", scene::Value::colour(glm::vec3 { 0.9F, 0.6F, 0.4F }) } },
            .bound = 0.05F,
            .why = "a walk below MaterialX's subsurface, which has no surface of its own, enters by a diffuse lobe, and below moya's by OpenPBR's rough "
                   "dielectric, whose refraction sends light deeper, where more of it is absorbed" },
        { .name = "fuzz", .inputs = { { "fuzz_weight", scene::Value::number(1.0F) } } },
        { .name = "a thin film", .inputs = { { "thin_film_weight", scene::Value::number(1.0F) } } },
        { .name = "a coat that does not darken", .inputs = { { "coat_weight", scene::Value::number(1.0F) }, { "coat_darkening", scene::Value::number(0.0F) } } },
        { .name = "a coat", .inputs = { { "coat_weight", scene::Value::number(1.0F) } }, .bound = 0.02F, .why = darkening },
        { .name = "a rough tinted coat",
            .inputs = { { "coat_weight", scene::Value::number(1.0F) }, { "coat_roughness", scene::Value::number(0.4F) },
                { "coat_color", scene::Value::colour(glm::vec3 { 0.9F, 0.6F, 0.3F }) } },
            .bound = 0.02F,
            .why = darkening },
        { .name = "emission",
            .inputs = { { "emission_luminance", scene::Value::number(0.5F) }, { "emission_color", scene::Value::colour(glm::vec3 { 1.0F, 0.5F, 0.2F }) } } },
        { .name = "half opacity", .inputs = { { "geometry_opacity", scene::Value::number(0.5F) } } },
    };
}

/**
 * The cases whose OSL renders darker than their document, since MaterialX's OSL of OpenPBR
 * takes light's reflection from its transmission twice. MaterialX's specification weighs what a
 * dielectric_bsdf that transmits alone transmits by one less its Fresnel factor, as OSL's BSDL
 * does. OpenPBR lays a dielectric that reflects alone over it, which takes its albedo too. moya's
 * OpenPBR takes it once.
 **/
std::vector<Case> differing() {
    return {
        { .name = "a glass", .inputs = { { "transmission_weight", scene::Value::number(1.0F) } } },
        { .name = "a tinted glass of a depth",
            .inputs = { { "transmission_weight", scene::Value::number(1.0F) }, { "transmission_color", scene::Value::colour(glm::vec3 { 0.9F, 0.5F, 0.3F }) },
                { "transmission_depth", scene::Value::number(1.0F) } } },
        { .name = "a thin-walled glass", .inputs = { { "transmission_weight", scene::Value::number(1.0F) }, { "geometry_thin_walled", scene::Value::integer(1) } } },
    };
}

// OpenPBR as MaterialX's OSL generator writes it, a whole surface of closures its own OSL computes,
// renders a sphere under a dome as OpenPBR's document does in moya. Each channel's mean is within
// kAgree of the document's, or within a bound a case states. Where MaterialX's OSL of
// OpenPBR transmits, it renders darker than kDiffer, as differing() says why, and the case checks
// that it still does
BOOST_AUTO_TEST_CASE(moya_osl_openpbr_written_in_osl_renders_as_its_document_test) {
    const osl::Generated source = osl::generated(osl::libraries()->getNodeDef(kOpenPbr), true);
    for (const Case & each : agreeing()) {
        BOOST_TEST_CONTEXT(each.name) {
            const auto [written, document] = rendered(source, each.inputs);
            BOOST_TEST(document.x > 0.1F);
            BOOST_TEST(apart(written, document) <= each.bound,
                "OSL gives " << written.x << ", " << written.y << ", " << written.z << " and the document " << document.x << ", " << document.y << ", "
                             << document.z << (each.why != nullptr ? std::string(", within a bound because ") + each.why : std::string()));
        }
    }
    for (const Case & each : differing()) {
        BOOST_TEST_CONTEXT(each.name) {
            const auto [written, document] = rendered(source, each.inputs);
            BOOST_TEST(written.x < document.x * (1.0F - kDiffer), "no longer darker: OSL gives " << written.x << " and the document " << document.x);
        }
    }
}

};  // namespace
};  // namespace v3d::moya::tracing
