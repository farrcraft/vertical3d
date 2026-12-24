/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/colour/Config.h>
#include <api/type/Failure.h>
#include <moya/libmoya/colour/RgbTables.h>
#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/film/DeepSample.h>
#include <moya/libmoya/film/Snapshot.h>
#include <moya/libmoya/integrate/Render.h>
#include <moya/libmoya/kernel/bsdf/Bsdf.h>
#include <moya/libmoya/kernel/bsdf/Closure.h>
#include <moya/libmoya/kernel/bsdf/Flattened.h>
#include <moya/libmoya/kernel/bsdf/Model.h>
#include <moya/libmoya/kernel/bsdf/Nodes.h>
#include <moya/libmoya/kernel/bsdf/reflectance/F82.h>
#include <moya/libmoya/kernel/bsdf/reflectance/Fresnel.h>
#include <moya/libmoya/kernel/bsdf/reflectance/GeneralSchlick.h>
#include <moya/libmoya/kernel/bsdf/scattering/Hair.h>
#include <moya/libmoya/kernel/bsdf/scattering/Specular.h>
#include <moya/libmoya/kernel/spectrum/Rgb.h>
#include <moya/libmoya/kernel/spectrum/Spectrum.h>
#include <moya/libmoya/kernel/spectrum/Wavelengths.h>
#include <moya/libmoya/kernel/surface/Frame.h>
#include <moya/libmoya/kernel/surface/Hair.h>
#include <moya/libmoya/kernel/surface/Surfaces.h>
#include <moya/libmoya/material/Albedos.h>
#include <moya/libmoya/material/Compile.h>
#include <moya/libmoya/material/Fold.h>
#include <moya/libmoya/material/Library.h>
#include <moya/libmoya/osl/Description.h>
#include <moya/libmoya/osl/Group.h>
#include <moya/libmoya/osl/Library.h>
#include <moya/libmoya/osl/library/Point.h>
#include <moya/libmoya/osl/Services.h>
#include <moya/libmoya/osl/ShadingSystem.h>
#include <moya/libmoya/scene/Declaration.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Kinds.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/Value.h>
#include <moya/tests/support/Tracing.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include <boost/test/unit_test.hpp>

#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::moya::tracing {
namespace {

namespace bsdf = v3d::moya::kernel::bsdf;
namespace device = v3d::moya::device;
namespace material = v3d::moya::material;
namespace osl = v3d::moya::osl;
namespace scene = v3d::moya::scene;
namespace spectrum = v3d::moya::kernel::spectrum;

/** The parameters closures.osl is given beside its kind. **/
constexpr glm::vec3 kAlbedo { 0.8F, 0.5F, 0.3F };
constexpr glm::vec3 kTint { 0.9F, 0.8F, 0.7F };
constexpr float kRoughness = 0.4F;
constexpr float kIor = 1.5F;

/** The side of the pictures rendered, in pixels. **/
constexpr std::int32_t kSide = 16;

/** The wavelengths every BSDF here is shaded at. **/
spectrum::SampledWavelengths wavelengths() {
    return spectrum::SampledWavelengths::visible(0.5F);
}

/** A colour as a reflectance at the wavelengths. **/
spectrum::SampledSpectrum reflectance(const glm::vec3 & colour) {
    return spectrum::reflectance(colour::acescgTable(), colour, wavelengths());
}

/** A weight as a node's weight becomes a spectrum. **/
spectrum::SampledSpectrum weighed(const glm::vec3 & weight) {
    return spectrum::unbounded(colour::acescgTable(), weight, wavelengths());
}

/** A direction of a polar cosine about z, turned about it. **/
glm::vec3 towards(float cosine, float turn) {
    const float across = std::sqrt(1.0F - (cosine * cosine));
    return glm::vec3 { across * std::cos(turn), across * std::sin(turn), cosine };
}

/** A BSDF shaded about +z with the albedo tables the build integrated, and no closures. **/
bsdf::Bsdf shaded() {
    bsdf::Bsdf out;
    out.frame = kernel::surface::Frame::around(glm::vec3 { 0.0F, 0.0F, 1.0F });
    out.coatFrame = out.frame;
    out.geometric = glm::vec3 { 0.0F, 0.0F, 1.0F };
    out.albedos = v3d::moya::material::ggxAlbedos();
    out.wavelengths = wavelengths();
    return out;
}

/** The group of closures.osl of a kind, made by a shading system that loaded it. **/
osl::Group closuresGroup(osl::ShadingSystem & system, std::int32_t kind) {
    osl::Description description;
    description.layers.push_back(osl::Description::Layer { .shader = "closures",
        .name = "layer",
        .values = { osl::Description::Value { .name = "kind", .type = "int", .length = 0, .floats = {}, .integers = { kind }, .strings = {} } } });
    description.closures = true;
    std::expected<osl::Group, v3d::type::Failure> group = system.group(description);
    BOOST_TEST_REQUIRE(group.has_value(), (group.has_value() ? std::string() : group.error().reason));
    return std::move(*group);
}

/** A shading system of the installed library, which has loaded closures.osl. **/
osl::ShadingSystem shadingSystem() {
    const std::expected<osl::Library, v3d::type::Failure> & library = osl::Library::installed();
    BOOST_TEST_REQUIRE(library.has_value(), (library.has_value() ? std::string() : library.error().reason));
    std::expected<osl::ShadingSystem, v3d::type::Failure> system = osl::ShadingSystem::make(*library);
    BOOST_TEST_REQUIRE(system.has_value(), (system.has_value() ? std::string() : system.error().reason));
    const std::expected<void, v3d::type::Failure> loaded = system->load("closures", V3D_MOYA_OSL_CLOSURES);
    BOOST_TEST_REQUIRE(loaded.has_value(), (loaded.has_value() ? std::string() : loaded.error().reason));
    return std::move(*system);
}

/**
 * The flattened closures of closures.osl of a kind, run at a point facing +z, under the render's
 * labels given.
 **/
std::vector<float> closuresOf(std::int32_t kind, const std::vector<std::string> & labels = {}) {
    osl::ShadingSystem system = shadingSystem();
    const osl::Group group = closuresGroup(system, kind);
    scene::Scene empty(scene::kinds());
    const scene::Handle options = empty.create("options", "options");
    empty.set(options, "camera", scene::Value::handle(empty.create("camera", "camera")));
    empty.commit();
    empty.apply();
    osl::Services services(empty, kernel::surface::Surfaces {}, {}, osl::Tracer());
    services.label(labels);
    const std::expected<std::vector<float>, v3d::type::Failure> ran = group.run(osl::library::Point {}, services.table());
    BOOST_TEST_REQUIRE(ran.has_value(), (ran.has_value() ? std::string() : ran.error().reason));
    BOOST_TEST_REQUIRE(ran->size() == bsdf::kFlattenedFloats);
    return *ran;
}

/** The BSDF a flattened tree makes at a point facing +z, for light leaving along outgoing. **/
bsdf::Bsdf flattened(const std::vector<float> & tree, const glm::vec3 & outgoing) {
    bsdf::Bsdf out = shaded();
    bsdf::Flattened::add(out, tree.data(), colour::acescgTable(), wavelengths(), kernel::surface::Frame::around(glm::vec3 { 0.0F, 0.0F, 1.0F }), outgoing);
    return out;
}

/** A BSDF of closures, shaded about +z. **/
bsdf::Bsdf of(const std::vector<bsdf::Closure> & closures) {
    bsdf::Bsdf out = shaded();
    for (const bsdf::Closure & closure : closures) {
        out.add(closure);
    }
    return out;
}

/** A closure of a model, of the weight a node of white weight gives it. **/
bsdf::Closure closureOf(bsdf::Model model) {
    bsdf::Closure out;
    out.model = model;
    out.weight = weighed(glm::vec3 { 1.0F });
    return out;
}

/** Checks that two BSDFs give one value, reflecting and transmitting, from above and below. **/
void same(const bsdf::Bsdf & made, const bsdf::Bsdf & expected, const glm::vec3 & outgoing) {
    BOOST_TEST_REQUIRE(made.count == expected.count);
    for (const glm::vec3 & incoming : { towards(0.6F, 2.4F), towards(0.95F, 4.0F), towards(-0.5F, 1.0F), towards(-0.9F, 3.5F) }) {
        const spectrum::SampledSpectrum one = made.evaluate(outgoing, incoming);
        const spectrum::SampledSpectrum other = expected.evaluate(outgoing, incoming);
        for (int i = 0; i < spectrum::kSamples; ++i) {
            BOOST_TEST(one[i] == other[i], boost::test_tools::tolerance(1.0e-4F));
        }
    }
}

/** The F82 factor of a complex index at each wavelength, as moya takes a conductor's. **/
bsdf::reflectance::F82 conductor(const glm::vec3 & index, const glm::vec3 & extinction) {
    glm::vec3 normal { 0.0F };
    glm::vec3 tint { 0.0F };
    for (int i = 0; i < 3; ++i) {
        normal[i] = bsdf::reflectance::Fresnel::conductor(1.0F, index[i], extinction[i]);
        tint[i] = bsdf::reflectance::Fresnel::conductor(bsdf::reflectance::kTintCosine, index[i], extinction[i]) /
            bsdf::reflectance::F82::schlick(normal[i], bsdf::reflectance::kTintCosine);
    }
    return bsdf::reflectance::F82 { .normal = reflectance(normal), .tint = reflectance(tint) };
}

/** The closure a kind of closures.osl that is not a tree makes, as moya's own model gives it. **/
bsdf::Closure expectedOf(std::int32_t kind) {
    switch (kind) {
        case 0:
        case 1:
        case 3: {
            constexpr std::array<bsdf::Model, 4> kModels { bsdf::Model::OrenNayar, bsdf::Model::Burley, bsdf::Model::Diffuse, bsdf::Model::Fuzz };
            bsdf::Closure out = closureOf(kModels.at(static_cast<std::size_t>(kind)));
            out.colour = reflectance(kAlbedo);
            out.roughness = kRoughness;
            return out;
        }
        case 2: {
            bsdf::Closure out = closureOf(bsdf::Model::Diffuse);
            out.weight = out.weight * reflectance(kAlbedo);
            out.through = true;
            return out;
        }
        case 4:
        case 5: {
            bsdf::Closure out = closureOf(kind == 4 ? bsdf::Model::Specular : bsdf::Model::Dielectric);
            out.alpha = glm::vec2 { kRoughness };
            out.ior = kIor;
            out.colour = reflectance(kTint);
            out.transmitted = reflectance(kAlbedo);
            return out;
        }
        case 6: {
            bsdf::Closure out = closureOf(bsdf::Model::Conductor);
            out.alpha = glm::vec2 { kRoughness };
            out.fresnel = conductor(glm::vec3 { 0.2F, 0.9F, 1.1F }, glm::vec3 { 3.9F, 2.4F, 2.2F });
            return out;
        }
        case 7: {
            bsdf::Closure out = closureOf(bsdf::Model::Schlick);
            out.alpha = glm::vec2 { kRoughness };
            out.colour = reflectance(kTint);
            out.schlick = bsdf::reflectance::GeneralSchlick { .normal = reflectance(glm::vec3 { 0.04F }), .grazing = reflectance(glm::vec3 { 1.0F }),
                .exponent = 5.0F };
            return out;
        }
        default: {
            bsdf::Closure out = closureOf(bsdf::Model::Diffuse);
            out.weight = weighed(kAlbedo) * reflectance(glm::vec3 { 1.0F });
            return out;
        }
    }
}

// each closure of MaterialX's that moya renders, and OSL's older diffuse, run alone through
// moya_osl, makes the BSDF of moya's own model of the same parameters
BOOST_AUTO_TEST_CASE(moya_osl_each_closure_alone_is_moyas_model_test) {
    const glm::vec3 outgoing = towards(0.7F, 0.3F);
    for (const std::int32_t kind : { 0, 1, 2, 3, 4, 5, 6, 7, 8 }) {
        BOOST_TEST_CONTEXT("kind " << kind) {
            same(flattened(closuresOf(kind), outgoing), of({ expectedOf(kind) }), outgoing);
        }
    }
}

// OSL's older reflection of no index is a mirror, which scatters singularly
BOOST_AUTO_TEST_CASE(moya_osl_a_reflection_is_a_mirror_test) {
    const bsdf::Bsdf made = flattened(closuresOf(9), towards(0.7F, 0.3F));
    BOOST_TEST_REQUIRE(made.count == 1U);
    BOOST_TEST((made.closures[0].model == bsdf::Model::Mirror));
}

// a layer of a dielectric's reflection over an Oren-Nayar base scales the base by one less the
// reflection's albedo, and a sum is weighed by each of its products, an emission adding no closure
BOOST_AUTO_TEST_CASE(moya_osl_a_layered_tree_flattens_into_weighted_closures_test) {
    const spectrum::SampledSpectrum whole = weighed(glm::vec3 { 1.0F });
    for (const float cosine : { 0.9F, 0.4F }) {
        BOOST_TEST_CONTEXT("cosine " << cosine) {
            const glm::vec3 outgoing = towards(cosine, 0.3F);
            bsdf::Closure top = expectedOf(4);
            top.colour = reflectance(glm::vec3 { 1.0F });
            top.weight = whole * whole;
            const float covered = bsdf::scattering::Specular::albedo(v3d::moya::material::ggxAlbedos(), cosine, kRoughness, kIor);
            bsdf::Closure base = expectedOf(0);
            for (int i = 0; i < spectrum::kSamples; ++i) {
                base.weight[i] = whole[i] * whole[i] * (1.0F - std::fmin(whole[i] * covered, 1.0F));
            }
            same(flattened(closuresOf(10), outgoing), of({ top, base }), outgoing);
        }
    }

    const glm::vec3 outgoing = towards(0.7F, 0.3F);
    const std::vector<float> sum = closuresOf(11);
    BOOST_TEST(sum[0] == 3.0F);
    bsdf::Closure quarter = expectedOf(0);
    quarter.weight = weighed(glm::vec3 { 0.25F });
    bsdf::Closure half = expectedOf(1);
    half.colour = reflectance(glm::vec3 { 1.0F });
    half.weight = weighed(0.5F * kTint);
    same(flattened(sum, outgoing), of({ quarter, half }), outgoing);
}

// emission() is an emission node of its weight, a radiance of white, which adds to the BSDF's
// emission, and a group that needs it may emit while one that does not may not
BOOST_AUTO_TEST_CASE(moya_osl_emission_is_an_emission_node_test) {
    const std::vector<float> sum = closuresOf(11);
    BOOST_TEST_REQUIRE(sum[0] == 3.0F);
    const float * last = sum.data() + 1U + (static_cast<std::size_t>(2U) * bsdf::kNodeFloats);
    BOOST_TEST(last[bsdf::kNodeKind] == static_cast<float>(bsdf::Node::Emission));
    for (std::uint32_t i = 0; i < 3U; ++i) {
        BOOST_TEST(last[bsdf::kNodeWeight + i] == 1.0F);
        BOOST_TEST(last[bsdf::kNodeFirst + i] == 1.0F);
    }
    const spectrum::SampledSpectrum emitted = flattened(sum, towards(0.7F, 0.3F)).emission;
    const spectrum::SampledSpectrum white = spectrum::illuminant(colour::acescgTable(), glm::vec3 { 1.0F }, wavelengths());
    for (int i = 0; i < spectrum::kSamples; ++i) {
        BOOST_TEST(emitted[i] == white[i], boost::test_tools::tolerance(1.0e-5F));
    }
    osl::ShadingSystem system = shadingSystem();
    BOOST_TEST(closuresGroup(system, 11).emits());
    BOOST_TEST(!closuresGroup(system, 0).emits());
}

// a sum of more closures than a flattened tree holds, which nest deeper than the walk that
// flattens them holds, keeps the first it meets in the order it meets them
BOOST_AUTO_TEST_CASE(moya_osl_a_deep_sum_keeps_its_first_closures_test) {
    const std::vector<float> sum = closuresOf(18);
    BOOST_TEST_REQUIRE(sum[0] == static_cast<float>(bsdf::kMostNodes));
    for (std::uint32_t i = 0; i < bsdf::kMostNodes; ++i) {
        const float * node = sum.data() + 1U + (static_cast<std::size_t>(i) * bsdf::kNodeFloats);
        BOOST_TEST_CONTEXT("node " << i) {
            BOOST_TEST(node[bsdf::kNodeKind] == static_cast<float>(bsdf::Node::Diffuse));
            BOOST_TEST(node[bsdf::kNodeWeight] == static_cast<float>(i + 1U) / 100.0F, boost::test_tools::tolerance(1.0e-6F));
        }
    }
}

// medium_vdf and anisotropic_vdf are medium nodes of an absorption and a scattering that are their
// extinction times one less their albedo and times their albedo. White light that crosses a
// medium_vdf's depth leaves it its transmission colour, which gives its extinction, and its index
// is its ior. A medium node adds no closure, and a group that needs one may give a medium
BOOST_AUTO_TEST_CASE(moya_osl_a_medium_closure_is_a_medium_node_test) {
    const std::vector<float> layered = closuresOf(15);
    BOOST_TEST_REQUIRE(layered[0] == 3.0F);
    const float * medium = layered.data() + 1U + (static_cast<std::size_t>(2U) * bsdf::kNodeFloats);
    BOOST_TEST(medium[bsdf::kNodeKind] == static_cast<float>(bsdf::Node::Medium));
    for (std::uint32_t i = 0; i < 3U; ++i) {
        const float extinction = -std::log(kTint[static_cast<glm::length_t>(i)]) / 2.0F;
        BOOST_TEST(medium[bsdf::kNodeWeight + i] == 1.0F);
        BOOST_TEST(medium[bsdf::kNodeFirst + i] == 0.5F * extinction, boost::test_tools::tolerance(1.0e-5F));
        BOOST_TEST(medium[bsdf::kNodeSecond + i] == 0.5F * extinction, boost::test_tools::tolerance(1.0e-5F));
    }
    BOOST_TEST(medium[bsdf::kNodeRoughness] == 0.3F, boost::test_tools::tolerance(1.0e-6F));
    BOOST_TEST(medium[bsdf::kNodeIor] == 1.33F, boost::test_tools::tolerance(1.0e-6F));
    BOOST_TEST(flattened(layered, towards(0.7F, 0.3F)).count == 1U);

    const std::vector<float> alone = closuresOf(16);
    BOOST_TEST_REQUIRE(alone[0] == 1.0F);
    const float * fog = alone.data() + 1U;
    const glm::vec3 extinction { 2.0F, 1.0F, 0.5F };
    for (std::uint32_t i = 0; i < 3U; ++i) {
        const auto channel = static_cast<glm::length_t>(i);
        BOOST_TEST(fog[bsdf::kNodeFirst + i] == extinction[channel] * (1.0F - kAlbedo[channel]), boost::test_tools::tolerance(1.0e-5F));
        BOOST_TEST(fog[bsdf::kNodeSecond + i] == extinction[channel] * kAlbedo[channel], boost::test_tools::tolerance(1.0e-5F));
    }
    BOOST_TEST(fog[bsdf::kNodeRoughness] == -0.2F, boost::test_tools::tolerance(1.0e-6F));
    BOOST_TEST(fog[bsdf::kNodeIor] == 0.0F);
    BOOST_TEST(flattened(alone, towards(0.7F, 0.3F)).count == 0U);

    osl::ShadingSystem system = shadingSystem();
    BOOST_TEST(closuresGroup(system, 15).encloses());
    BOOST_TEST(closuresGroup(system, 16).encloses());
    BOOST_TEST(!closuresGroup(system, 0).encloses());
}

// each node's label is one more than the place of its closure's label among the render's labels,
// of a MaterialX closure or of an older one. A label they do not hold, and a closure of none,
// give zero
BOOST_AUTO_TEST_CASE(moya_osl_a_closures_label_is_its_nodes_test) {
    const auto labelsOf = [](const std::vector<float> & tree) {
        const auto count = static_cast<std::uint32_t>(tree[0]);
        std::vector<float> out;
        out.reserve(count);
        for (std::uint32_t i = 0; i < count; ++i) {
            out.push_back(tree[1U + (static_cast<std::size_t>(i) * bsdf::kNodeFloats) + bsdf::kNodeLabel]);
        }
        return out;
    };
    BOOST_TEST((labelsOf(closuresOf(17, { "key", "coat" })) == std::vector<float> { 0.0F, 2.0F, 2.0F, 0.0F }));
    BOOST_TEST((labelsOf(closuresOf(17, { "base", "key", "coat" })) == std::vector<float> { 1.0F, 3.0F, 3.0F, 0.0F }));
    BOOST_TEST((labelsOf(closuresOf(17)) == std::vector<float> { 0.0F, 0.0F, 0.0F, 0.0F }));
}

// chiang_hair_bsdf is a fibre of moya's hair model of the same parameters, each lobe's roughness
// its longitudinal one then its azimuthal one
BOOST_AUTO_TEST_CASE(moya_osl_a_hair_closure_is_moyas_hair_model_test) {
    kernel::surface::Hair hair;
    hair.tintR = kTint;
    hair.tintTT = glm::vec3 { 0.6F, 0.5F, 0.4F };
    hair.tintTRT = glm::vec3 { 0.3F, 0.4F, 0.5F };
    hair.ior = 1.6F;
    hair.roughnessR = glm::vec2 { 0.2F, 0.3F };
    hair.roughnessTT = glm::vec2 { 0.1F, 0.4F };
    hair.roughnessTRT = glm::vec2 { 0.5F, 0.6F };
    hair.cuticleAngle = 0.4F;
    hair.absorption = glm::vec3 { 0.2F, 0.5F, 0.9F };
    bsdf::Bsdf expected = shaded();
    expected.fibre = bsdf::scattering::Hair::fibre(hair, colour::acescgTable(), wavelengths(), 0.0F);
    bsdf::Closure closure = closureOf(bsdf::Model::Hair);
    closure.roughness = std::sqrt(expected.fibre.variance[0]);
    expected.add(closure);
    const glm::vec3 outgoing = towards(0.7F, 0.3F);
    const bsdf::Bsdf made = flattened(closuresOf(12), outgoing);
    BOOST_TEST(made.haired());
    same(made, expected, outgoing);
}

/** A node of a definition, or of an OSL shader where the language is osl, with its inputs. **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the name, then the shader
scene::Handle node(scene::Scene & scene, const std::string & name, const std::string & shader, const std::string & language,
    const std::vector<std::pair<std::string, scene::Value>> & inputs = {}) {
    const scene::Handle out = scene.create("shader", name);
    scene.set(out, "shader", scene::Value::string(shader));
    scene.set(out, "language", scene::Value::string(language));
    for (const auto & [input, value] : inputs) {
        scene.declare(out, scene::Declaration { .name = input, .type = value.type(), .count = static_cast<std::uint32_t>(value.size()), .fallback = value });
        scene.set(out, input, value);
    }
    return out;
}

/** A material whose surface is a node. **/
scene::Handle surfacedBy(scene::Scene & scene, const scene::Handle & surface) {
    const scene::Handle out = scene.create("material", "surfaced");
    scene.set(out, "surface", scene::Value::handle(surface));
    return out;
}

/** How many of the reports hold a text. **/
std::size_t mentioning(const std::vector<std::string> & reports, const std::string & text) {
    return static_cast<std::size_t>(std::ranges::count_if(reports, [&](const std::string & report) {
        return report.find(text) != std::string::npos;
    }));
}

// a surface whose closure is one Cycles names and moya does not register is reported, naming
// the closure, and the material is diffuse
BOOST_AUTO_TEST_CASE(moya_osl_a_cycles_closure_is_reported_test) {
    scene::Scene scene(scene::kinds());
    const scene::Handle held = surfacedBy(scene, node(scene, "principled", V3D_MOYA_OSL_CYCLES, "osl"));
    scene.commit();
    scene.apply();
    std::vector<std::string> primvars { "N", "Cs", "tangent", "st" };
    const material::Compiled compiled = material::compile(material::Library::installed().value(), scene, held, primvars);
    BOOST_TEST(compiled.material.closured == 0U);
    BOOST_TEST(mentioning(compiled.reports, "material surfaced's OSL surface is not run, because ") == 1U, compiled.reports.size());
    BOOST_TEST(mentioning(compiled.reports, "principled_diffuse") == 1U);
}

// a surface whose closures are run is closured, with its group and no report
BOOST_AUTO_TEST_CASE(moya_osl_a_surface_is_closured_test) {
    scene::Scene scene(scene::kinds());
    const scene::Handle held = surfacedBy(scene, node(scene, "layered", V3D_MOYA_OSL_LAYERED, "osl"));
    scene.commit();
    scene.apply();
    std::vector<std::string> primvars { "N", "Cs", "tangent", "st" };
    const material::Compiled compiled = material::compile(material::Library::installed().value(), scene, held, primvars);
    BOOST_TEST(compiled.reports.empty(), (compiled.reports.empty() ? std::string() : compiled.reports.front()));
    BOOST_TEST(compiled.material.closured == 1U);
    BOOST_TEST(compiled.groups.size() == 1U);
}

/** The BSDF a surface node over a MaterialX BSDF node makes, its program folded on the host. **/
bsdf::Bsdf documented(const std::string & definition, const std::vector<std::pair<std::string, scene::Value>> & inputs, const glm::vec3 & outgoing) {
    scene::Scene scene(scene::kinds());
    const scene::Handle surface = node(scene, "surface", "ND_surface", "materialx");
    const scene::Handle leaf = node(scene, "leaf", definition, "materialx", inputs);
    const scene::Handle scaled = node(scene, "scaled", "ND_multiply_bsdfF", "materialx");
    for (const auto & [from, to, input] : { std::tuple { leaf, scaled, "in1" }, std::tuple { scaled, surface, "bsdf" } }) {
        const scene::Handle connection = scene.create("connection", input);
        scene.set(connection, "from", scene::Value::handle(from));
        scene.set(connection, "output", scene::Value::string("out"));
        scene.set(connection, "to", scene::Value::handle(to));
        scene.set(connection, "input", scene::Value::string(input));
    }
    const scene::Handle held = surfacedBy(scene, surface);
    scene.commit();
    scene.apply();
    std::vector<std::string> primvars { "N", "Cs", "tangent", "st" };
    const material::Compiled compiled = material::compile(material::Library::installed().value(), scene, held, primvars);
    BOOST_TEST_REQUIRE(compiled.material.flattened == 1U);
    const std::vector<float> tree = material::fold(compiled.instructions, compiled.values).values;
    bsdf::Bsdf out = shaded();
    const kernel::surface::Frame frame = kernel::surface::Frame::around(glm::vec3 { 0.0F, 0.0F, 1.0F });
    bsdf::Flattened::add(out, tree.data(), static_cast<std::uint32_t>(tree.size()), colour::acescgTable(), wavelengths(),
        bsdf::Flattened::Place { .tangents = frame, .fibre = frame, .offset = 0.0F, .outgoing = outgoing });
    return out;
}

// a MaterialX document's BSDF node makes the BSDF OSL's closure of the same name makes, called as
// MaterialX's own OSL calls it
BOOST_AUTO_TEST_CASE(moya_osl_a_documents_bsdf_nodes_are_osls_closures_test) {
    using Inputs = std::vector<std::pair<std::string, scene::Value>>;
    const scene::Value rough = scene::Value::floats({ kRoughness, kRoughness });
    const std::vector<std::tuple<std::int32_t, std::string, Inputs>> twins {
        { 1, "ND_burley_diffuse_bsdf", { { "color", scene::Value::colour(kAlbedo) }, { "roughness", scene::Value::number(kRoughness) } } },
        { 2, "ND_translucent_bsdf", { { "color", scene::Value::colour(kAlbedo) } } },
        { 13, "ND_generalized_schlick_bsdf",
            { { "color0", scene::Value::colour(kTint) }, { "color90", scene::Value::colour(kAlbedo) }, { "exponent", scene::Value::number(4.0F) },
                { "roughness", rough } } },
        { 14, "ND_generalized_schlick_bsdf",
            { { "color0", scene::Value::colour(glm::vec3 { 0.03F, 0.05F, 0.1F }) }, { "roughness", rough }, { "scatter_mode", scene::Value::string("RT") } } },
        { 12, "ND_chiang_hair_bsdf",
            { { "tint_R", scene::Value::colour(kTint) }, { "tint_TT", scene::Value::colour(glm::vec3 { 0.6F, 0.5F, 0.4F }) },
                { "tint_TRT", scene::Value::colour(glm::vec3 { 0.3F, 0.4F, 0.5F }) }, { "ior", scene::Value::number(1.6F) },
                { "roughness_R", scene::Value::floats({ 0.2F, 0.3F }) }, { "roughness_TT", scene::Value::floats({ 0.1F, 0.4F }) },
                { "roughness_TRT", scene::Value::floats({ 0.5F, 0.6F }) }, { "cuticle_angle", scene::Value::number(0.4F) },
                { "absorption_coefficient", scene::Value::floats({ 0.2F, 0.5F, 0.9F }) } } },
    };
    const glm::vec3 outgoing = towards(0.7F, 0.3F);
    for (const auto & [kind, definition, inputs] : twins) {
        BOOST_TEST_CONTEXT(definition << " as kind " << kind) {
            same(documented(definition, inputs, outgoing), flattened(closuresOf(kind), outgoing), outgoing);
        }
    }
}

/**
 * A scene of a square that fills the picture, lit by a dome, under the material given, seen by a
 * camera along -z whose screen runs from -1 to 1.
 **/
void stage(scene::Scene & scene, const scene::Handle & held) {
    const scene::Handle options = scene.create("options", "options");
    const scene::Handle camera = scene.create("camera", "camera");
    scene.set(options, "camera", scene::Value::handle(camera));
    scene.set(options, "resolution", scene::Value::integers({ kSide, kSide }));
    scene.set(options, "samples", scene::Value::integer(64));
    scene.set(options, "maxDepth", scene::Value::integer(2));
    scene.set(options, "rouletteDepth", scene::Value::integer(3));
    scene.set(camera, "transform", scene::Value::matrix(moved(0.0F, 0.0F, -5.0F)));
    scene.create("domeLight", "sky");
    const scene::Handle square = scene.create("mesh", "square");
    scene.set(square, "P", scene::Value::points({ { -1.0F, -1.0F, 0.0F }, { 1.0F, -1.0F, 0.0F }, { 1.0F, 1.0F, 0.0F }, { -1.0F, 1.0F, 0.0F } }));
    scene.set(square, "vertices", scene::Value::integers({ 3, 3 }));
    scene.set(square, "indices", scene::Value::integers({ 0, 2, 1, 0, 3, 2 }));
    scene.set(instanced(scene, "placed", square, {}, glm::mat4(1.0F)), "material", scene::Value::handle(held));
    scene.commit();
    scene.apply();
}

/** The mean of each channel of a staged scene's picture, rendered on the CPU. **/
glm::vec3 meanOf(const scene::Scene & scene) {
    device::CpuDevice device(0);
    const integrate::Rendered picture = integrate::render(device, scene, {}, v3d::colour::Config());
    BOOST_TEST_REQUIRE(picture.has_value(), (picture.has_value() ? std::string() : picture.error().reason));
    const std::size_t channels = picture->values.size() / static_cast<std::size_t>(kSide * kSide);
    BOOST_TEST_REQUIRE(channels >= 3U);
    glm::vec3 out { 0.0F };
    for (std::size_t i = 0; i < picture->values.size(); i += channels) {
        out += glm::vec3 { picture->values[i], picture->values[i + 1U], picture->values[i + 2U] };
    }
    return out / static_cast<float>(kSide * kSide);
}

// a surface written in OSL of a dielectric's reflection over an Oren-Nayar base renders as its
// twin in MaterialX, OpenPBR's opaque base of the same parameters, does
BOOST_AUTO_TEST_CASE(moya_osl_a_layered_surface_renders_as_its_openpbr_twin_test) {
    const std::vector<std::pair<std::string, scene::Value>> inputs { { "base_color", scene::Value::colour(glm::vec3 { 0.8F, 0.4F, 0.2F }) },
        { "base_diffuse_roughness", scene::Value::number(0.0F) }, { "specular_roughness", scene::Value::number(0.3F) },
        { "specular_ior", scene::Value::number(1.5F) } };
    scene::Scene written(scene::kinds());
    stage(written, surfacedBy(written, node(written, "layered", V3D_MOYA_OSL_LAYERED, "osl", inputs)));
    scene::Scene twin(scene::kinds());
    stage(twin, surfacedBy(twin, node(twin, "plastic", "ND_open_pbr_surface_surfaceshader", "materialx", inputs)));

    const glm::vec3 one = meanOf(written);
    const glm::vec3 other = meanOf(twin);
    BOOST_TEST(one.x > 0.1F);
    for (int i = 0; i < 3; ++i) {
        BOOST_TEST(one[i] == other[i], boost::test_tools::tolerance(0.02F));
    }
}

/** The mean of each channel of a staged scene's beauty and of its alpha, rendered on the CPU. **/
glm::vec4 coveredOf(const scene::Scene & scene) {
    device::CpuDevice device(0);
    const integrate::Rendered picture = integrate::render(device, scene, {}, v3d::colour::Config());
    BOOST_TEST_REQUIRE(picture.has_value(), (picture.has_value() ? std::string() : picture.error().reason));
    const std::size_t channels = picture->values.size() / static_cast<std::size_t>(kSide * kSide);
    BOOST_TEST_REQUIRE(channels >= 4U);
    glm::vec4 out { 0.0F };
    for (std::size_t i = 0; i < picture->values.size(); i += channels) {
        out += glm::vec4 { picture->values[i], picture->values[i + 1U], picture->values[i + 2U], picture->values[i + 3U] };
    }
    return out / static_cast<float>(kSide * kSide);
}

/** The beauty and alpha of the square under a holdout of a share, the rest diffuse. **/
glm::vec4 heldOut(float share) {
    scene::Scene scene(scene::kinds());
    stage(scene, surfacedBy(scene, node(scene, "matte", V3D_MOYA_OSL_HOLDOUT, "osl", { { "share", scene::Value::number(share) } })));
    return coveredOf(scene);
}

// a holdout cuts its share from the pixel's alpha, and its weight from the colour, and a whole
// holdout leaves only the sky the square's edges let through
BOOST_AUTO_TEST_CASE(moya_osl_a_holdout_cuts_its_share_from_colour_and_alpha_test) {
    const glm::vec4 solid = heldOut(0.0F);
    const glm::vec4 half = heldOut(0.5F);
    const glm::vec4 whole = heldOut(1.0F);
    BOOST_TEST(solid.w > 0.9F);
    BOOST_TEST(half.w == solid.w * 0.5F, boost::test_tools::tolerance(1.0e-4F));
    BOOST_TEST(whole.w == 0.0F);
    BOOST_TEST(solid.x > 0.1F);
    for (int i = 0; i < 3; ++i) {
        BOOST_TEST(half[i] - whole[i] == (solid[i] - whole[i]) * 0.5F, boost::test_tools::tolerance(1.0e-3F));
    }
}

// a holdout's deep samples, composited front to back, give the beauty's alpha at each pixel
BOOST_AUTO_TEST_CASE(moya_osl_a_holdouts_deep_samples_give_the_beautys_alpha_test) {
    scene::Scene scene(scene::kinds());
    const scene::Handle deep = scene.create("output", "deep");
    scene.set(deep, "file", scene::Value::string("holdout.exr"));
    scene.set(deep, "format", scene::Value::string("deepexr"));
    stage(scene, surfacedBy(scene, node(scene, "matte", V3D_MOYA_OSL_HOLDOUT, "osl", { { "share", scene::Value::number(0.5F) } })));
    device::CpuDevice device(0);
    const integrate::Rendered picture = integrate::render(device, scene, {}, v3d::colour::Config());
    BOOST_TEST_REQUIRE(picture.has_value(), (picture.has_value() ? std::string() : picture.error().reason));
    BOOST_TEST_REQUIRE(picture->deep.size() == static_cast<std::size_t>(kSide * kSide));
    for (std::uint32_t y = 0; y < static_cast<std::uint32_t>(kSide); ++y) {
        for (std::uint32_t x = 0; x < static_cast<std::uint32_t>(kSide); ++x) {
            float alpha = 0.0F;
            for (const film::DeepSample & sample : picture->deep[(static_cast<std::size_t>(y) * kSide) + x]) {
                alpha += sample.alpha * (1.0F - alpha);
            }
            BOOST_TEST(alpha == picture->at(x, y, 3U), boost::test_tools::tolerance(1.0e-4F));
        }
    }
}

/**
 * The mean of a white plane's picture, lit by a square of a half side at a height above it whose
 * material is given, by a strategy. The camera looks along +z at the plane through the square,
 * which it does not see. A square of no width in x below zero is its half at x above zero.
 **/
float underEmitter(const std::string & strategy, bool half, const std::function<scene::Handle(scene::Scene &)> & material) {
    scene::Scene scene(scene::kinds());
    const scene::Handle options = scene.create("options", "options");
    const scene::Handle camera = scene.create("camera", "camera");
    scene.set(options, "camera", scene::Value::handle(camera));
    scene.set(options, "resolution", scene::Value::integers({ kSide, kSide }));
    scene.set(options, "samples", scene::Value::integer(256));
    scene.set(options, "lightSampling", scene::Value::string(strategy));
    scene.set(camera, "screen", scene::Value::floats({ -0.25F, 0.25F, -0.25F, 0.25F }));
    scene.set(camera, "transform", scene::Value::matrix(moved(0.0F, 0.0F, -5.0F)));
    const scene::Handle floor = scene.create("mesh", "floor");
    scene.set(floor, "P", scene::Value::points({ { -50.0F, -50.0F, 0.0F }, { 50.0F, -50.0F, 0.0F }, { 50.0F, 50.0F, 0.0F }, { -50.0F, 50.0F, 0.0F } }));
    scene.set(floor, "vertices", scene::Value::integers({ 3, 3 }));
    scene.set(floor, "indices", scene::Value::integers({ 0, 2, 1, 0, 3, 2 }));
    const scene::Handle white = scene.create("material", "white");
    scene.set(white, "surface",
        scene::Value::handle(node(scene, "white", "ND_open_pbr_surface_surfaceshader", "materialx",
            { { "base_color", scene::Value::colour(glm::vec3 { 1.0F }) }, { "specular_weight", scene::Value::number(0.0F) } })));
    scene.set(instanced(scene, "floor", floor, {}, glm::mat4(1.0F)), "material", scene::Value::handle(white));
    const float left = half ? 0.0F : -0.5F;
    const scene::Handle square = scene.create("mesh", "square");
    scene.set(square, "P", scene::Value::points({ { left, -0.5F, 0.0F }, { 0.5F, -0.5F, 0.0F }, { 0.5F, 0.5F, 0.0F }, { left, 0.5F, 0.0F } }));
    scene.set(square, "vertices", scene::Value::integers({ 3, 3 }));
    scene.set(square, "indices", scene::Value::integers({ 0, 1, 2, 0, 2, 3 }));
    const scene::Handle placed = instanced(scene, "square", square, {}, moved(0.0F, 0.0F, -0.5F));
    scene.set(placed, "camera", scene::Value::integer(0));
    scene.set(placed, "material", scene::Value::handle(material(scene)));
    scene.commit();
    scene.apply();
    device::CpuDevice device(0);
    const integrate::Rendered picture = integrate::render(device, scene, {}, v3d::colour::Config());
    BOOST_TEST_REQUIRE(picture.has_value(), (picture.has_value() ? std::string() : picture.error().reason));
    const std::size_t channels = picture->values.size() / static_cast<std::size_t>(kSide * kSide);
    float out = 0.0F;
    for (std::size_t i = 0; i < picture->values.size(); i += channels) {
        out += picture->values[i];
    }
    return out / static_cast<float>(kSide * kSide);
}

/** A material of glowing.osl of a kind, emitting a colour over an albedo. **/
scene::Handle emitterOf(scene::Scene & scene, std::int32_t kind, const glm::vec3 & emitted, const glm::vec3 & albedo) {
    return surfacedBy(scene, node(scene, "emitter", V3D_MOYA_OSL_GLOWING, "osl",
        { { "kind", scene::Value::integer(kind) }, { "Ce", scene::Value::colour(emitted, "ACEScg") }, { "albedo", scene::Value::colour(albedo, "ACEScg") } }));
}

/** A material of an OpenPBR surface that reflects nothing and emits a constant colour. **/
scene::Handle constantOf(scene::Scene & scene, const glm::vec3 & emitted) {
    return surfacedBy(scene, node(scene, "constant", "ND_open_pbr_surface_surfaceshader", "materialx",
        { { "base_weight", scene::Value::number(0.0F) }, { "specular_weight", scene::Value::number(0.0F) },
            { "emission_color", scene::Value::colour(emitted, "ACEScg") }, { "emission_luminance", scene::Value::number(1.0F) } }));
}

// a surface written in OSL that emits, by uniform_edf or by emission(), lights a plane as the same
// light from a constant emission in MaterialX does
BOOST_AUTO_TEST_CASE(moya_osl_an_emitting_surface_lights_as_a_constant_emission_test) {
    const glm::vec3 emitted { 1.0F, 0.5F, 0.25F };
    const float expected = underEmitter("mis", false, [&](scene::Scene & scene) { return constantOf(scene, emitted); });
    BOOST_TEST(expected > 0.05F);
    for (const std::int32_t kind : { 0, 1 }) {
        BOOST_TEST_CONTEXT("kind " << kind) {
            const float lit = underEmitter("mis", false, [&](scene::Scene & scene) { return emitterOf(scene, kind, emitted, glm::vec3 { 0.0F }); });
            BOOST_TEST(lit == expected, boost::test_tools::tolerance(0.03F));
        }
    }
}

// a group that emits only where the point lies at x above zero lights a plane as a half square of
// the same constant emission does. It does so met by BSDF samples alone, by light samples alone
// and by both, and a light sample shades the point it draws
BOOST_AUTO_TEST_CASE(moya_osl_a_group_emitting_in_part_lights_as_its_part_test) {
    const glm::vec3 emitted { 1.0F, 0.5F, 0.25F };
    for (const char * strategy : { "bsdf", "light", "mis" }) {
        BOOST_TEST_CONTEXT(strategy) {
            const float expected = underEmitter(strategy, true, [&](scene::Scene & scene) { return constantOf(scene, emitted); });
            const float lit = underEmitter(strategy, false, [&](scene::Scene & scene) { return emitterOf(scene, 2, emitted, glm::vec3 { 0.0F }); });
            BOOST_TEST(expected > 0.02F);
            BOOST_TEST(lit == expected, boost::test_tools::tolerance(0.05F));
        }
    }
}

/**
 * The mean of a picture through a cube of a half side of one at the origin, of the material given,
 * under a white dome. The camera looks along +z through a screen a tenth of a unit across, so each
 * ray enters by the cube's face towards -z and leaves by the one towards +z. That face is painted
 * one colour, and every other face another, by a uniform Cs.
 **/
glm::vec3 throughCube(const glm::vec3 & front, const glm::vec3 & rest, const std::function<scene::Handle(scene::Scene &)> & material) {
    scene::Scene scene(scene::kinds());
    const scene::Handle options = scene.create("options", "options");
    const scene::Handle camera = scene.create("camera", "camera");
    scene.set(options, "camera", scene::Value::handle(camera));
    scene.set(options, "resolution", scene::Value::integers({ kSide, kSide }));
    scene.set(options, "samples", scene::Value::integer(64));
    scene.set(camera, "screen", scene::Value::floats({ -0.05F, 0.05F, -0.05F, 0.05F }));
    scene.set(camera, "transform", scene::Value::matrix(moved(0.0F, 0.0F, -5.0F)));
    scene.create("domeLight", "sky");
    const scene::Handle cube = scene.create("mesh", "cube");
    scene.set(cube, "P",
        scene::Value::points({ { -1.0F, -1.0F, -1.0F }, { -1.0F, 1.0F, -1.0F }, { 1.0F, 1.0F, -1.0F }, { 1.0F, -1.0F, -1.0F }, { -1.0F, -1.0F, 1.0F },
            { 1.0F, -1.0F, 1.0F }, { 1.0F, 1.0F, 1.0F }, { -1.0F, 1.0F, 1.0F } }));
    scene.set(cube, "vertices", scene::Value::integers({ 4, 4, 4, 4, 4, 4 }));
    // -z, +z, -x, +x, -y, +y, each wound so its normal faces out
    scene.set(cube, "indices", scene::Value::integers({ 0, 1, 2, 3, 4, 5, 6, 7, 0, 4, 7, 1, 3, 2, 6, 5, 0, 3, 5, 4, 1, 7, 6, 2 }));
    scene.declare(cube, scene::Declaration { .name = "Cs",
        .type = scene::Type::Colour,
        .count = scene::Declaration::kAny,
        .fallback = scene::Value::colours({}),
        .interpolation = scene::Interpolation::Uniform });
    scene.set(cube, "Cs", scene::Value::colours({ front, rest, rest, rest, rest, rest }));
    scene.set(instanced(scene, "cube", cube, {}, glm::mat4(1.0F)), "material", scene::Value::handle(material(scene)));
    scene.commit();
    scene.apply();
    return meanOf(scene);
}

// a surface written in OSL encloses the medium its medium_vdf or its anisotropic_vdf gives where a
// path crosses in. A cube's medium lets through the Cs of each face, and the cube is painted one
// colour where the camera looks in and another where it looks out. It renders as a deep glass of
// MaterialX that lets through the first colour
BOOST_AUTO_TEST_CASE(moya_osl_a_medium_is_taken_where_the_path_enters_test) {
    const glm::vec3 entered { 0.8F, 0.5F, 0.2F };
    const glm::vec3 left { 0.1F, 0.9F, 0.9F };
    constexpr float kDepth = 1.5F;
    const glm::vec3 expected = throughCube(entered, left, [&](scene::Scene & scene) {
        return surfacedBy(scene, node(scene, "deep", "ND_open_pbr_surface_surfaceshader", "materialx",
            { { "transmission_weight", scene::Value::number(1.0F) }, { "specular_ior", scene::Value::number(1.0F) },
                { "transmission_color", scene::Value::colour(entered, "ACEScg") }, { "transmission_depth", scene::Value::number(kDepth) } }));
    });
    BOOST_TEST(expected.x > 0.2F);
    BOOST_TEST(expected.z < 0.2F);
    for (const std::int32_t kind : { 0, 1 }) {
        BOOST_TEST_CONTEXT("kind " << kind) {
            const glm::vec3 through = throughCube(entered, left, [&](scene::Scene & scene) {
                return surfacedBy(scene, node(scene, "murky", V3D_MOYA_OSL_MURKY, "osl", { { "kind", scene::Value::integer(kind) }, { "depth", scene::Value::number(kDepth) } }));
            });
            for (int i = 0; i < 3; ++i) {
                BOOST_TEST(through[i] == expected[i], boost::test_tools::tolerance(0.02F));
            }
        }
    }
}

/**
 * The picture of the square of stage() under kind 17 of closures.osl, with a channel of each light
 * path expression, named split and its place.
 **/
film::Snapshot splitBy(const std::vector<std::string> & expressions) {
    scene::Scene scene(scene::kinds());
    std::vector<scene::Handle> channels;
    for (std::size_t i = 0; i < expressions.size(); ++i) {
        const scene::Handle channel = scene.create("channel", "split" + std::to_string(i));
        scene.set(channel, "sourceType", scene::Value::string("lpe"));
        scene.set(channel, "sourceName", scene::Value::string(expressions[i]));
        scene.set(channel, "components", scene::Value::integer(3));
        channels.push_back(channel);
    }
    const scene::Handle output = scene.create("output", "picture");
    scene.set(output, "file", scene::Value::string("picture.exr"));
    scene.set(output, "channels", scene::Value::handles(channels));
    stage(scene, surfacedBy(scene, node(scene, "labelled", V3D_MOYA_OSL_CLOSURES, "osl", { { "kind", scene::Value::integer(17) } })));
    device::CpuDevice device(0);
    integrate::Rendered picture = integrate::render(device, scene, {}, v3d::colour::Config());
    BOOST_TEST_REQUIRE(picture.has_value(), (picture.has_value() ? std::string() : picture.error().reason));
    return std::move(*picture);
}

// light path expressions of the closures' labels split the beauty. The light whose first bounce is
// by a closure labelled coat, by one labelled base and by one of no label sum to it at each pixel,
// with the light the camera sees. A label no closure carries matches no light
BOOST_AUTO_TEST_CASE(moya_osl_closure_labels_split_the_beauty_test) {
    const std::vector<std::string> splits { "C<R.'coat'>.*", "C<R.'base'>.*", "C<R.[^'coat''base']>.*", "C[LO]", "C.*'nowhere'.*" };
    const film::Snapshot picture = splitBy(splits);
    constexpr std::size_t kSummed = 4;
    std::vector<double> held(splits.size(), 0.0);
    for (std::uint32_t y = 0; y < static_cast<std::uint32_t>(kSide); ++y) {
        for (std::uint32_t x = 0; x < static_cast<std::uint32_t>(kSide); ++x) {
            for (std::uint32_t component = 0; component < 3U; ++component) {
                float sum = 0.0F;
                for (std::size_t i = 0; i < splits.size(); ++i) {
                    const float part = picture.at(x, y, picture.offset("split" + std::to_string(i)) + component);
                    sum += i < kSummed ? part : 0.0F;
                    held[i] += part;
                }
                const float beauty = picture.at(x, y, component);
                BOOST_TEST_CONTEXT("pixel " << x << ", " << y << ", component " << component) {
                    BOOST_TEST(std::fabs(sum - beauty) <= 1.0e-4F * std::fmax(beauty, 1.0F));
                }
            }
        }
    }
    for (std::size_t i = 0; i < 3U; ++i) {
        BOOST_TEST(held[i] > 0.0, splits[i]);
    }
    BOOST_TEST(held[kSummed] == 0.0);
}

};  // namespace
};  // namespace v3d::moya::tracing
