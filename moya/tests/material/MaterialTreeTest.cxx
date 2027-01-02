/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/colour/Config.h>
#include <moya/libmoya/colour/RgbTables.h>
#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/integrate/Render.h>
#include <moya/libmoya/kernel/bsdf/Bsdf.h>
#include <moya/libmoya/kernel/bsdf/Closure.h>
#include <moya/libmoya/kernel/bsdf/Flattened.h>
#include <moya/libmoya/kernel/bsdf/Model.h>
#include <moya/libmoya/kernel/bsdf/Nodes.h>
#include <moya/libmoya/kernel/bsdf/reflectance/GeneralSchlick.h>
#include <moya/libmoya/kernel/program/Program.h>
#include <moya/libmoya/kernel/spectrum/Rgb.h>
#include <moya/libmoya/kernel/spectrum/Spectrum.h>
#include <moya/libmoya/kernel/spectrum/Wavelengths.h>
#include <moya/libmoya/kernel/surface/Frame.h>
#include <moya/libmoya/kernel/volume/Medium.h>
#include <moya/libmoya/kernel/volume/openpbr/Subsurface.h>
#include <moya/libmoya/material/Albedos.h>
#include <moya/libmoya/material/Compile.h>
#include <moya/libmoya/material/Fold.h>
#include <moya/libmoya/material/Library.h>
#include <moya/libmoya/scene/Declaration.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Kinds.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/Value.h>
#include <moya/tests/support/Tracing.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include <boost/test/unit_test.hpp>

#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::moya::tracing {
namespace {

namespace bsdf = v3d::moya::kernel::bsdf;
namespace spectrum = v3d::moya::kernel::spectrum;

using Inputs = std::vector<std::pair<std::string, scene::Value>>;

/** The side of the pictures rendered, in pixels. **/
constexpr std::int32_t kSide = 16;

/** A MaterialX node of a definition, with its inputs. **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the name, then the definition
scene::Handle node(scene::Scene & scene, const std::string & name, const std::string & definition, const Inputs & inputs = {}) {
    const scene::Handle out = scene.create("shader", name);
    scene.set(out, "shader", scene::Value::string(definition));
    for (const auto & [input, value] : inputs) {
        scene.declare(out, scene::Declaration { .name = input, .type = value.type(), .count = static_cast<std::uint32_t>(value.size()), .fallback = value });
        scene.set(out, input, value);
    }
    return out;
}

/** Connects the output of one node to an input of another. **/
void connect(scene::Scene & scene, const scene::Handle & from, const scene::Handle & to, const std::string & input) {
    const scene::Handle out = scene.create("connection", input + " " + std::to_string(to.index));
    scene.set(out, "from", scene::Value::handle(from));
    scene.set(out, "output", scene::Value::string("out"));
    scene.set(out, "to", scene::Value::handle(to));
    scene.set(out, "input", scene::Value::string(input));
}

/** A material whose surface is a surface node. **/
scene::Handle surfacedBy(scene::Scene & scene, const scene::Handle & surface) {
    const scene::Handle out = scene.create("material", "tree");
    scene.set(out, "surface", scene::Value::handle(surface));
    return out;
}

/** A material whose surface is a surface node over a BSDF node, with the surface node's inputs. **/
scene::Handle surfaceOver(scene::Scene & scene, const scene::Handle & over, const Inputs & inputs = {}) {
    const scene::Handle surface = node(scene, "surface", "ND_surface", inputs);
    connect(scene, over, surface, "bsdf");
    return surfacedBy(scene, surface);
}

material::Compiled compileOf(scene::Scene & scene, const scene::Handle & held) {
    scene.commit();
    scene.apply();
    std::vector<std::string> primvars { "N", "Cs", "tangent", "st" };
    return material::compile(material::Library::installed().value(), scene, held, primvars);
}

/** The registers a flattened material's program gives, folded on the host. **/
std::vector<float> treeOf(const material::Compiled & compiled) {
    BOOST_TEST_REQUIRE(compiled.material.flattened == 1U);
    return material::fold(compiled.instructions, compiled.values).values;
}

/** How many of the reports hold a text. **/
std::size_t mentioning(const std::vector<std::string> & reports, const std::string & text) {
    return static_cast<std::size_t>(std::ranges::count_if(reports, [&](const std::string & report) {
        return report.find(text) != std::string::npos;
    }));
}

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

/** The BSDF a material's flattened tree makes at a point facing +z. **/
bsdf::Bsdf flattened(const std::vector<float> & tree, const glm::vec3 & outgoing) {
    bsdf::Bsdf out = shaded();
    const kernel::surface::Frame frame = kernel::surface::Frame::around(glm::vec3 { 0.0F, 0.0F, 1.0F });
    bsdf::Flattened::add(out, tree.data(), static_cast<std::uint32_t>(tree.size()), colour::acescgTable(), wavelengths(),
        bsdf::Flattened::Place { .tangents = frame, .fibre = frame, .offset = 0.0F, .outgoing = outgoing });
    return out;
}

/** A BSDF of one closure, shaded about +z. **/
bsdf::Bsdf alone(const bsdf::Closure & closure) {
    bsdf::Bsdf out = shaded();
    out.add(closure);
    return out;
}

/** Checks that two BSDFs give one value, reflecting and transmitting. **/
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

/** The first register of a flattened tree's node. **/
std::size_t nodeAt(std::uint32_t index) {
    return 1U + (static_cast<std::size_t>(index) * bsdf::kNodeFloats);
}

// a surface node over burley_diffuse_bsdf, translucent_bsdf or a generalized_schlick_bsdf that
// reflects is flattened into the node of moya's model of the same parameters
BOOST_AUTO_TEST_CASE(moya_material_tree_each_node_is_its_model_test) {
    const glm::vec3 colour { 0.8F, 0.5F, 0.3F };
    const glm::vec3 outgoing = towards(0.7F, 0.3F);
    {
        scene::Scene scene(scene::kinds());
        const scene::Handle held = surfaceOver(scene,
            node(scene, "burley", "ND_burley_diffuse_bsdf",
                { { "weight", scene::Value::number(0.5F) }, { "color", scene::Value::colour(colour) }, { "roughness", scene::Value::number(0.4F) } }));
        const material::Compiled compiled = compileOf(scene, held);
        BOOST_TEST(compiled.reports.empty(), (compiled.reports.empty() ? std::string() : compiled.reports.front()));
        bsdf::Closure expected;
        expected.model = bsdf::Model::Burley;
        expected.weight = weighed(glm::vec3 { 0.5F });
        expected.colour = reflectance(colour);
        expected.roughness = 0.4F;
        BOOST_TEST_CONTEXT("burley_diffuse_bsdf") {
            same(flattened(treeOf(compiled), outgoing), alone(expected), outgoing);
        }
    }
    {
        scene::Scene scene(scene::kinds());
        const scene::Handle held = surfaceOver(scene, node(scene, "translucent", "ND_translucent_bsdf", { { "color", scene::Value::colour(colour) } }));
        bsdf::Closure expected;
        expected.model = bsdf::Model::Diffuse;
        expected.weight = weighed(glm::vec3 { 1.0F }) * reflectance(colour);
        expected.through = true;
        BOOST_TEST_CONTEXT("translucent_bsdf") {
            same(flattened(treeOf(compileOf(scene, held)), outgoing), alone(expected), outgoing);
        }
    }
    {
        scene::Scene scene(scene::kinds());
        const scene::Handle held = surfaceOver(scene,
            node(scene, "schlick", "ND_generalized_schlick_bsdf",
                { { "color0", scene::Value::colour(glm::vec3 { 0.9F, 0.6F, 0.2F }) }, { "color90", scene::Value::colour(glm::vec3 { 1.0F, 0.9F, 0.8F }) },
                    { "exponent", scene::Value::number(4.0F) }, { "roughness", scene::Value::floats({ 0.2F, 0.2F }) } }));
        bsdf::Closure expected;
        expected.model = bsdf::Model::Schlick;
        expected.weight = weighed(glm::vec3 { 1.0F });
        expected.alpha = glm::vec2 { 0.2F };
        expected.colour = reflectance(glm::vec3 { 1.0F });
        expected.schlick = bsdf::reflectance::GeneralSchlick { .normal = reflectance(glm::vec3 { 0.9F, 0.6F, 0.2F }),
            .grazing = reflectance(glm::vec3 { 1.0F, 0.9F, 0.8F }),
            .exponent = 4.0F };
        BOOST_TEST_CONTEXT("generalized_schlick_bsdf") {
            same(flattened(treeOf(compileOf(scene, held)), outgoing), alone(expected), outgoing);
        }
    }
}

// a surface node over subsurface_bsdf is flattened into a subsurface node of its colour, radius and
// anisotropy, and the material subsurfaces and encloses the medium below it, which the tree gives
BOOST_AUTO_TEST_CASE(moya_material_tree_a_subsurface_is_a_subsurface_node_test) {
    const glm::vec3 colour { 0.9F, 0.6F, 0.4F };
    const glm::vec3 radius { 0.5F, 0.25F, 0.125F };
    scene::Scene scene(scene::kinds());
    const scene::Handle held = surfaceOver(scene,
        node(scene, "subsurface", "ND_subsurface_bsdf",
            { { "color", scene::Value::colour(colour, "ACEScg") }, { "radius", scene::Value::colour(radius, "ACEScg") },
                { "anisotropy", scene::Value::number(0.3F) } }));
    const material::Compiled compiled = compileOf(scene, held);
    BOOST_TEST(compiled.reports.empty(), (compiled.reports.empty() ? std::string() : compiled.reports.front()));
    BOOST_TEST(compiled.material.subsurfaces == 1U);
    BOOST_TEST(compiled.material.encloses());
    const std::vector<float> tree = treeOf(compiled);
    BOOST_TEST(tree[nodeAt(0) + bsdf::kNodeKind] == static_cast<float>(bsdf::Node::Subsurface));
    const v3d::moya::kernel::volume::Medium below = bsdf::Flattened::walked(tree.data(), static_cast<std::uint32_t>(tree.size()));
    const v3d::moya::kernel::volume::Medium expected = v3d::moya::kernel::volume::openpbr::walkedOf(colour, radius, 0.3F);
    for (glm::length_t i = 0; i < 3; ++i) {
        BOOST_TEST(below.absorption[i] == expected.absorption[i], boost::test_tools::tolerance(1.0e-5F));
        BOOST_TEST(below.lobes[0].scattering[i] == expected.lobes[0].scattering[i], boost::test_tools::tolerance(1.0e-5F));
    }
    BOOST_TEST(below.lobes[0].anisotropy == 0.3F);
    const bsdf::Bsdf made = flattened(tree, towards(0.7F, 0.3F));
    BOOST_TEST_REQUIRE(made.count == 1U);
    BOOST_TEST(made.closures[0].walks);
}

// a generalized_schlick_bsdf that transmits is a dielectric whose index is the one whose
// reflectance at normal incidence is its color0's mean, reflecting and transmitting white
BOOST_AUTO_TEST_CASE(moya_material_tree_a_transmitting_schlick_is_a_dielectric_test) {
    scene::Scene scene(scene::kinds());
    const scene::Handle held = surfaceOver(scene,
        node(scene, "schlick", "ND_generalized_schlick_bsdf",
            { { "color0", scene::Value::colour(glm::vec3 { 0.03F, 0.05F, 0.1F }) }, { "roughness", scene::Value::floats({ 0.3F, 0.3F }) },
                { "scatter_mode", scene::Value::string("RT") } }));
    const std::vector<float> tree = treeOf(compileOf(scene, held));
    const float root = std::sqrt(0.06F);
    const float index = (1.0F + root) / (1.0F - root);
    BOOST_TEST(tree[nodeAt(0) + bsdf::kNodeKind] == static_cast<float>(bsdf::Node::Dielectric));
    BOOST_TEST(tree[nodeAt(0) + bsdf::kNodeIor] == index, boost::test_tools::tolerance(1.0e-5F));
    bsdf::Closure expected;
    expected.model = bsdf::Model::Dielectric;
    expected.weight = weighed(glm::vec3 { 1.0F });
    expected.alpha = glm::vec2 { 0.3F };
    expected.ior = tree[nodeAt(0) + bsdf::kNodeIor];
    expected.colour = reflectance(glm::vec3 { 1.0F });
    expected.transmitted = reflectance(glm::vec3 { 1.0F });
    const glm::vec3 outgoing = towards(0.7F, 0.3F);
    same(flattened(tree, outgoing), alone(expected), outgoing);
}

// a layer makes the groups of its top and its base, and a mix weighs its fg by its mix and its bg
// by one less. A multiply weighs what it scales, each weight a product a program computes
BOOST_AUTO_TEST_CASE(moya_material_tree_combinations_weigh_their_nodes_test) {
    scene::Scene scene(scene::kinds());
    const scene::Handle top = node(scene, "top", "ND_dielectric_bsdf", { { "ior", scene::Value::number(1.4F) } });
    const scene::Handle fg = node(scene, "fg", "ND_burley_diffuse_bsdf");
    const scene::Handle bg = node(scene, "bg", "ND_translucent_bsdf", { { "weight", scene::Value::number(0.5F) } });
    const scene::Handle amount = node(scene, "amount", "ND_constant_float", { { "value", scene::Value::number(0.25F) } });
    const scene::Handle mixed = node(scene, "mixed", "ND_mix_bsdf");
    connect(scene, fg, mixed, "fg");
    connect(scene, bg, mixed, "bg");
    connect(scene, amount, mixed, "mix");
    const scene::Handle scaled = node(scene, "scaled", "ND_multiply_bsdfC", { { "in2", scene::Value::colour(glm::vec3 { 0.5F, 1.0F, 1.0F }) } });
    connect(scene, mixed, scaled, "in1");
    const scene::Handle layer = node(scene, "layer", "ND_layer_bsdf");
    connect(scene, top, layer, "top");
    connect(scene, scaled, layer, "base");
    const material::Compiled compiled = compileOf(scene, surfaceOver(scene, layer));
    BOOST_TEST(compiled.reports.empty(), (compiled.reports.empty() ? std::string() : compiled.reports.front()));
    BOOST_TEST(!compiled.instructions.empty());
    const std::vector<float> tree = treeOf(compiled);

    BOOST_TEST(tree[0] == 4.0F);
    const bsdf::Node kinds[] { bsdf::Node::Layer, bsdf::Node::Specular, bsdf::Node::Burley, bsdf::Node::Translucent };
    const float groups[] { 0.0F, 1.0F, 2.0F, 2.0F };
    const glm::vec3 weights[] { glm::vec3 { 1.0F }, glm::vec3 { 1.0F }, glm::vec3 { 0.125F, 0.25F, 0.25F }, glm::vec3 { 0.1875F, 0.375F, 0.375F } };
    for (std::uint32_t i = 0; i < 4U; ++i) {
        BOOST_TEST_CONTEXT("node " << i) {
            BOOST_TEST(tree[nodeAt(i) + bsdf::kNodeKind] == static_cast<float>(kinds[i]));
            BOOST_TEST(tree[nodeAt(i) + bsdf::kNodeGroup] == groups[i]);
            for (std::uint32_t channel = 0; channel < 3U; ++channel) {
                BOOST_TEST(tree[nodeAt(i) + bsdf::kNodeWeight + channel] == weights[i][static_cast<int>(channel)], boost::test_tools::tolerance(1.0e-6F));
            }
        }
    }
    BOOST_TEST(tree[nodeAt(0) + bsdf::kNodeTop] == 1.0F);
    BOOST_TEST(tree[nodeAt(1) + bsdf::kNodeIor] == 1.4F);
}

// a mix of a constant weighs its fg and its bg with every digit their floats hold
BOOST_AUTO_TEST_CASE(moya_material_tree_a_constant_weight_keeps_every_digit_test) {
    const float mix = 0.123456789F;
    const float below = 0.7654321F;
    scene::Scene scene(scene::kinds());
    const scene::Handle fg = node(scene, "fg", "ND_burley_diffuse_bsdf");
    const scene::Handle bg = node(scene, "bg", "ND_translucent_bsdf", { { "weight", scene::Value::number(below) } });
    const scene::Handle mixed = node(scene, "mixed", "ND_mix_bsdf", { { "mix", scene::Value::number(mix) } });
    connect(scene, fg, mixed, "fg");
    connect(scene, bg, mixed, "bg");
    const std::vector<float> tree = treeOf(compileOf(scene, surfaceOver(scene, mixed)));
    BOOST_TEST_REQUIRE(tree[0] == 2.0F);
    BOOST_TEST(tree[nodeAt(0) + bsdf::kNodeWeight] == mix);
    BOOST_TEST(tree[nodeAt(1) + bsdf::kNodeWeight] == (1.0F - mix) * below);
}

// a chiang_hair_bsdf under a multiply is a hair's node of its parameters
BOOST_AUTO_TEST_CASE(moya_material_tree_a_hair_in_a_tree_is_a_hair_node_test) {
    scene::Scene scene(scene::kinds());
    const scene::Handle hair = node(scene, "hair", "ND_chiang_hair_bsdf",
        { { "tint_TT", scene::Value::colour(glm::vec3 { 0.9F, 0.7F, 0.5F }) }, { "ior", scene::Value::number(1.6F) },
            { "roughness_TRT", scene::Value::floats({ 0.3F, 0.4F }) }, { "cuticle_angle", scene::Value::number(0.45F) },
            { "absorption_coefficient", scene::Value::floats({ 0.2F, 0.3F, 0.4F }) } });
    const scene::Handle scaled = node(scene, "scaled", "ND_multiply_bsdfF", { { "in2", scene::Value::number(0.5F) } });
    connect(scene, hair, scaled, "in1");
    const std::vector<float> tree = treeOf(compileOf(scene, surfaceOver(scene, scaled)));
    const std::size_t at = nodeAt(0);
    BOOST_TEST(tree[0] == 1.0F);
    BOOST_TEST(tree[at + bsdf::kNodeKind] == static_cast<float>(bsdf::Node::Hair));
    BOOST_TEST(tree[at + bsdf::kNodeWeight] == 0.5F);
    BOOST_TEST(tree[at + bsdf::kNodeFirst] == 1.0F);
    BOOST_TEST(tree[at + bsdf::kNodeSecond + 1U] == 0.7F);
    BOOST_TEST(tree[at + bsdf::kNodeIor] == 1.6F);
    BOOST_TEST(tree[at + bsdf::kNodeRoughness] == 0.1F);
    BOOST_TEST(tree[at + bsdf::kNodeHairRoughnessTT + 1U] == 0.05F);
    BOOST_TEST(tree[at + bsdf::kNodeHairRoughnessTRT + 1U] == 0.4F);
    BOOST_TEST(tree[at + bsdf::kNodeHairCuticle] == 0.45F);
    BOOST_TEST(tree[at + bsdf::kNodeHairAbsorption + 2U] == 0.4F);
}

// a tree of more nodes than a program's registers hold keeps the first, and reports the rest
BOOST_AUTO_TEST_CASE(moya_material_tree_more_nodes_than_registers_hold_are_reported_test) {
    scene::Scene scene(scene::kinds());
    scene::Handle sum = node(scene, "leaf 0", "ND_oren_nayar_diffuse_bsdf");
    for (int i = 1; i < 12; ++i) {
        const scene::Handle added = node(scene, "sum " + std::to_string(i), "ND_add_bsdf");
        connect(scene, sum, added, "in1");
        connect(scene, node(scene, "leaf " + std::to_string(i), "ND_burley_diffuse_bsdf"), added, "in2");
        sum = added;
    }
    const scene::Handle surface = node(scene, "surface", "ND_surface");
    connect(scene, sum, surface, "bsdf");
    const material::Compiled compiled = compileOf(scene, surfacedBy(scene, surface));
    BOOST_TEST(mentioning(compiled.reports, "material tree's BSDF holds more than ") == 1U);
    const std::vector<float> tree = treeOf(compiled);
    const std::uint32_t held = (kernel::program::kRegisters - 1U) / bsdf::kNodeFloats;
    BOOST_TEST(tree[0] == static_cast<float>(held));
}

// a surface node's emission of a uniform EDF, the same at every point, is the material's light,
// and one that varies is kept and shaded where it is met
BOOST_AUTO_TEST_CASE(moya_material_tree_a_surface_node_emits_test) {
    {
        scene::Scene scene(scene::kinds());
        const scene::Handle surface = node(scene, "surface", "ND_surface");
        connect(scene, node(scene, "base", "ND_oren_nayar_diffuse_bsdf"), surface, "bsdf");
        connect(scene, node(scene, "light", "ND_uniform_edf", { { "color", scene::Value::colour({ 2.0F, 1.0F, 0.5F }) } }), surface, "edf");
        const material::Compiled compiled = compileOf(scene, surfacedBy(scene, surface));
        BOOST_TEST_REQUIRE(compiled.material.flattened == 1U);
        BOOST_TEST(compiled.material.treeEmission != 0U);
        BOOST_TEST(compiled.material.surface.emissionLuminance == 1.0F);
        BOOST_TEST(compiled.material.surface.emissionColour.x == 2.0F);
        BOOST_TEST(compiled.material.surface.emissionColour.y == 1.0F);
        BOOST_TEST(compiled.material.surface.emissionColour.z == 0.5F);
        BOOST_TEST(compiled.material.emissive == 0U);
        BOOST_TEST(compiled.reports.empty());
    }
    {
        scene::Scene scene(scene::kinds());
        const scene::Handle surface = node(scene, "surface", "ND_surface");
        connect(scene, node(scene, "base", "ND_oren_nayar_diffuse_bsdf"), surface, "bsdf");
        const scene::Handle light = node(scene, "light", "ND_uniform_edf");
        connect(scene, node(scene, "colour", "ND_geomcolor_color3"), light, "color");
        connect(scene, light, surface, "edf");
        const material::Compiled compiled = compileOf(scene, surfacedBy(scene, surface));
        BOOST_TEST(compiled.reports.empty());
        BOOST_TEST(compiled.material.treeEmission != 0U);
        BOOST_TEST(compiled.material.emissive == 1U);
    }
}

// a surface node's opacity cuts the material out, held when it is the same at every point and
// given by the program at its register when it varies
BOOST_AUTO_TEST_CASE(moya_material_tree_a_surface_node_is_cut_out_test) {
    {
        scene::Scene scene(scene::kinds());
        const material::Compiled compiled =
            compileOf(scene, surfaceOver(scene, node(scene, "base", "ND_oren_nayar_diffuse_bsdf"), { { "opacity", scene::Value::number(0.25F) } }));
        BOOST_TEST(compiled.material.surface.geometryOpacity == 0.25F);
        BOOST_TEST(compiled.material.programmedOpacity == 0U);
        BOOST_TEST(compiled.material.cutOut());
    }
    {
        scene::Scene scene(scene::kinds());
        const scene::Handle surface = node(scene, "surface", "ND_surface");
        connect(scene, node(scene, "base", "ND_oren_nayar_diffuse_bsdf"), surface, "bsdf");
        const scene::Handle read = node(scene, "read", "ND_geompropvalue_float", { { "geomprop", scene::Value::string("alpha") } });
        connect(scene, read, surface, "opacity");
        const material::Compiled compiled = compileOf(scene, surfacedBy(scene, surface));
        BOOST_TEST(compiled.material.programmedOpacity == 1U);
        BOOST_TEST(compiled.material.treeOpacity != 0U);
        BOOST_TEST(compiled.material.cutOut());
    }
    {
        scene::Scene scene(scene::kinds());
        const material::Compiled compiled = compileOf(scene, surfaceOver(scene, node(scene, "base", "ND_oren_nayar_diffuse_bsdf")));
        BOOST_TEST(!compiled.material.cutOut());
    }
}

// a dielectric that transmits makes the material enclose a medium, at the dielectric's index, of
// the VDF a layer lays it over, and a thin wall encloses none
BOOST_AUTO_TEST_CASE(moya_material_tree_a_dielectric_bounds_its_medium_test) {
    const auto glass = [](scene::Scene & scene, const Inputs & surface) {
        const scene::Handle top = node(scene, "glass", "ND_dielectric_bsdf",
            { { "ior", scene::Value::number(1.33F) }, { "scatter_mode", scene::Value::string("RT") } });
        const scene::Handle inside = node(scene, "inside", "ND_anisotropic_vdf",
            { { "absorption", scene::Value::floats({ 0.5F, 1.0F, 2.0F }) }, { "scattering", scene::Value::floats({ 0.25F, 0.25F, 0.25F }) },
                { "anisotropy", scene::Value::number(0.3F) } });
        const scene::Handle layer = node(scene, "layer", "ND_layer_vdf");
        connect(scene, top, layer, "top");
        connect(scene, inside, layer, "base");
        return surfaceOver(scene, layer, surface);
    };
    {
        scene::Scene scene(scene::kinds());
        const material::Compiled compiled = compileOf(scene, glass(scene, {}));
        BOOST_TEST_REQUIRE(compiled.material.flattened == 1U);
        BOOST_TEST(compiled.material.encloses());
        BOOST_TEST(compiled.material.surface.specularIor == 1.33F);
        BOOST_TEST(compiled.material.medium.absorption.x == 0.5F);
        BOOST_TEST(compiled.material.medium.absorption.y == 1.0F);
        BOOST_TEST(compiled.material.medium.absorption.z == 2.0F);
        BOOST_TEST(compiled.material.medium.lobes[0].scattering.x == 0.25F);
        BOOST_TEST(compiled.material.medium.lobes[0].anisotropy == 0.3F);
        BOOST_TEST(compiled.reports.empty());
    }
    {
        scene::Scene scene(scene::kinds());
        const material::Compiled compiled = compileOf(scene, glass(scene, { { "thin_walled", scene::Value::integer(1) } }));
        BOOST_TEST(compiled.material.surface.thinWalled == 1U);
        BOOST_TEST(!compiled.material.encloses());
    }
    {
        scene::Scene scene(scene::kinds());
        const material::Compiled compiled = compileOf(scene, surfaceOver(scene, node(scene, "base", "ND_oren_nayar_diffuse_bsdf")));
        BOOST_TEST(!compiled.material.encloses());
    }
}

// a medium that varies over the surface is kept and shaded where a path crosses in, so the
// material encloses it with no report and holds no folded medium
BOOST_AUTO_TEST_CASE(moya_material_tree_a_varying_medium_is_shaded_test) {
    scene::Scene scene(scene::kinds());
    const scene::Handle top = node(scene, "glass", "ND_dielectric_bsdf", { { "scatter_mode", scene::Value::string("RT") } });
    const scene::Handle inside = node(scene, "inside", "ND_anisotropic_vdf");
    const scene::Handle converted = node(scene, "converted", "ND_convert_color3_vector3");
    connect(scene, node(scene, "colour", "ND_geomcolor_color3"), converted, "in");
    connect(scene, converted, inside, "absorption");
    const scene::Handle layer = node(scene, "layer", "ND_layer_vdf");
    connect(scene, top, layer, "top");
    connect(scene, inside, layer, "base");
    const material::Compiled compiled = compileOf(scene, surfaceOver(scene, layer));
    BOOST_TEST_REQUIRE(compiled.material.flattened == 1U);
    BOOST_TEST(compiled.reports.empty());
    BOOST_TEST(compiled.material.shadedMedium == 1U);
    BOOST_TEST(compiled.material.treeMedium != 0U);
    BOOST_TEST(compiled.material.encloses());
    BOOST_TEST(v3d::moya::kernel::volume::empty(compiled.material.medium));
}

/**
 * A scene of a square that fills the picture, lit by a dome, under the material given, seen by a
 * camera along -z whose screen runs from -1 to 1.
 **/
void stage(scene::Scene & scene, const scene::Handle & held, const glm::vec3 * painted = nullptr) {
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
    if (painted != nullptr) {
        scene.declare(square, scene::Declaration { .name = "Cs",
            .type = scene::Type::Colour,
            .count = scene::Declaration::kAny,
            .fallback = scene::Value::colours({}),
            .interpolation = scene::Interpolation::Constant });
        scene.set(square, "Cs", scene::Value::colours({ *painted }));
    }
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

// a surface node over a dielectric's reflection layered over an Oren-Nayar base renders as its
// twin, OpenPBR's opaque base of the same parameters, does
BOOST_AUTO_TEST_CASE(moya_material_tree_a_layered_tree_renders_as_its_openpbr_twin_test) {
    const glm::vec3 colour { 0.8F, 0.4F, 0.2F };
    scene::Scene written(scene::kinds());
    const scene::Handle top = node(written, "top", "ND_dielectric_bsdf", { { "roughness", scene::Value::floats({ 0.09F, 0.09F }) } });
    const scene::Handle base = node(written, "base", "ND_oren_nayar_diffuse_bsdf", { { "color", scene::Value::colour(colour) } });
    const scene::Handle layer = node(written, "layer", "ND_layer_bsdf");
    connect(written, top, layer, "top");
    connect(written, base, layer, "base");
    stage(written, surfaceOver(written, layer));
    scene::Scene twin(scene::kinds());
    const scene::Handle plastic = node(twin, "plastic", "ND_open_pbr_surface_surfaceshader",
        { { "base_color", scene::Value::colour(colour) }, { "specular_roughness", scene::Value::number(0.3F) } });
    stage(twin, surfacedBy(twin, plastic));

    const glm::vec3 one = meanOf(written);
    const glm::vec3 other = meanOf(twin);
    BOOST_TEST(one.x > 0.1F);
    for (int i = 0; i < 3; ++i) {
        BOOST_TEST(one[i] == other[i], boost::test_tools::tolerance(0.02F));
    }
}

// a surface node's emission lights the picture as OpenPBR's emission of the same colour does
BOOST_AUTO_TEST_CASE(moya_material_tree_an_emitting_tree_renders_as_its_openpbr_twin_test) {
    const glm::vec3 colour { 0.6F, 0.3F, 0.15F };
    scene::Scene written(scene::kinds());
    const scene::Handle surface = node(written, "surface", "ND_surface");
    connect(written, node(written, "base", "ND_oren_nayar_diffuse_bsdf", { { "color", scene::Value::colour(glm::vec3 { 0.5F }) } }), surface, "bsdf");
    connect(written, node(written, "light", "ND_uniform_edf", { { "color", scene::Value::colour(colour) } }), surface, "edf");
    stage(written, surfacedBy(written, surface));
    scene::Scene twin(scene::kinds());
    const scene::Handle glowing = node(twin, "glowing", "ND_open_pbr_surface_surfaceshader",
        { { "base_color", scene::Value::colour(glm::vec3 { 0.5F }) }, { "specular_weight", scene::Value::number(0.0F) },
            { "emission_color", scene::Value::colour(colour) }, { "emission_luminance", scene::Value::number(1.0F) } });
    stage(twin, surfacedBy(twin, glowing));

    const glm::vec3 one = meanOf(written);
    const glm::vec3 other = meanOf(twin);
    BOOST_TEST(one.x > colour.x);
    for (int i = 0; i < 3; ++i) {
        BOOST_TEST(one[i] == other[i], boost::test_tools::tolerance(0.02F));
    }
}

// an emission that varies, read from the geometry's Cs, is shaded where it is met. A surface
// node's and an OpenPBR surface's each light the picture as a constant emission of the same
// colour does
BOOST_AUTO_TEST_CASE(moya_material_tree_a_varying_emission_renders_as_its_constant_twin_test) {
    const glm::vec3 colour { 0.6F, 0.3F, 0.15F };
    const auto staged = [&colour](bool tree, bool varies) {
        scene::Scene out(scene::kinds());
        const scene::Handle light = tree ? node(out, "light", "ND_uniform_edf", { { "color", scene::Value::colour(colour, "ACEScg") } })
                                         : node(out, "glowing", "ND_open_pbr_surface_surfaceshader",
                                               { { "base_color", scene::Value::colour(glm::vec3 { 0.5F }) }, { "specular_weight", scene::Value::number(0.0F) },
                                                   { "emission_color", scene::Value::colour(colour, "ACEScg") }, { "emission_luminance", scene::Value::number(1.0F) } });
        if (varies) {
            connect(out, node(out, "painted", "ND_geomcolor_color3"), light, tree ? "color" : "emission_color");
        }
        scene::Handle material = light;
        if (tree) {
            const scene::Handle surface = node(out, "surface", "ND_surface");
            connect(out, node(out, "base", "ND_oren_nayar_diffuse_bsdf", { { "color", scene::Value::colour(glm::vec3 { 0.5F }) } }), surface, "bsdf");
            connect(out, light, surface, "edf");
            material = surface;
        }
        // the geometry is painted in both, since its Cs paints an OpenPBR surface's base
        stage(out, surfacedBy(out, material), &colour);
        return meanOf(out);
    };
    for (const bool tree : { true, false }) {
        BOOST_TEST_CONTEXT(tree) {
            const glm::vec3 shaded = staged(tree, true);
            const glm::vec3 folded = staged(tree, false);
            BOOST_TEST(shaded.x > colour.x);
            for (int i = 0; i < 3; ++i) {
                BOOST_TEST(shaded[i] == folded[i], boost::test_tools::tolerance(0.02F));
            }
        }
    }
}

/**
 * A scene of a unit sphere under a dome, of a material, which fills most of the picture of a camera
 * along +z.
 **/
void sphered(scene::Scene & scene, const scene::Handle & held) {
    const scene::Handle options = scene.create("options", "options");
    const scene::Handle camera = scene.create("camera", "camera");
    scene.set(options, "camera", scene::Value::handle(camera));
    scene.set(options, "resolution", scene::Value::integers({ kSide, kSide }));
    scene.set(options, "samples", scene::Value::integer(256));
    scene.set(camera, "screen", scene::Value::floats({ -1.1F, 1.1F, -1.1F, 1.1F }));
    scene.set(camera, "transform", scene::Value::matrix(moved(0.0F, 0.0F, -5.0F)));
    scene.create("domeLight", "sky");
    scene.set(instanced(scene, "placed", mesh(scene, "ball", sphere()), {}, glm::mat4(1.0F)), "material", scene::Value::handle(held));
    scene.commit();
    scene.apply();
}

// a sphere of a dielectric's reflection layered over subsurface_bsdf renders as its twin, OpenPBR's
// subsurface of the same parameters, does, each channel's mean within 5%. The walk below the tree's
// subsurface enters by a diffuse lobe, and below OpenPBR's by its rough dielectric, whose
// refraction sends light deeper, where more of it is absorbed
BOOST_AUTO_TEST_CASE(moya_material_tree_a_subsurface_renders_as_its_openpbr_twin_test) {
    const glm::vec3 colour { 0.9F, 0.6F, 0.4F };
    scene::Scene written(scene::kinds());
    const scene::Handle top = node(written, "top", "ND_dielectric_bsdf", { { "roughness", scene::Value::floats({ 0.09F, 0.09F }) } });
    const scene::Handle base = node(written, "base", "ND_subsurface_bsdf",
        { { "color", scene::Value::colour(colour) }, { "radius", scene::Value::colour(glm::vec3 { 1.0F, 0.5F, 0.25F }, "ACEScg") } });
    const scene::Handle layer = node(written, "layer", "ND_layer_bsdf");
    connect(written, top, layer, "top");
    connect(written, base, layer, "base");
    sphered(written, surfaceOver(written, layer));
    scene::Scene twin(scene::kinds());
    sphered(twin, surfacedBy(twin, node(twin, "skin", "ND_open_pbr_surface_surfaceshader",
                                        { { "subsurface_weight", scene::Value::number(1.0F) }, { "subsurface_color", scene::Value::colour(colour) },
                                            { "specular_roughness", scene::Value::number(0.3F) } })));

    const glm::vec3 one = meanOf(written);
    const glm::vec3 other = meanOf(twin);
    BOOST_TEST(other.x > 0.1F);
    for (int i = 0; i < 3; ++i) {
        BOOST_TEST(one[i] == other[i], boost::test_tools::tolerance(0.05F));
    }
}

};  // namespace
};  // namespace v3d::moya::tracing
