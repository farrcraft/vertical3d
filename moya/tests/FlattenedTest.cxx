/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/colour/RgbTables.h>
#include <moya/libmoya/kernel/bsdf/Bsdf.h>
#include <moya/libmoya/kernel/bsdf/Closure.h>
#include <moya/libmoya/kernel/bsdf/Flattened.h>
#include <moya/libmoya/kernel/bsdf/Model.h>
#include <moya/libmoya/kernel/bsdf/Nodes.h>
#include <moya/libmoya/kernel/bsdf/scattering/Specular.h>
#include <moya/libmoya/kernel/spectrum/Rgb.h>
#include <moya/libmoya/kernel/spectrum/Spectrum.h>
#include <moya/libmoya/kernel/spectrum/Wavelengths.h>
#include <moya/libmoya/kernel/surface/Frame.h>
#include <moya/libmoya/material/Albedos.h>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

#include <boost/test/unit_test.hpp>

#include <glm/geometric.hpp>
#include <glm/vec3.hpp>

#include "Scattering.h"

namespace v3d::moya::tracing {
namespace {

namespace bsdf = v3d::moya::kernel::bsdf;
namespace spectrum = v3d::moya::kernel::spectrum;

using Tree = std::array<float, bsdf::kFlattenedFloats>;

/** A direction of a polar cosine about z, turned about it. **/
glm::vec3 towards(float cosine, float turn) {
    const float across = std::sqrt(1.0F - (cosine * cosine));
    return glm::vec3 { across * std::cos(turn), across * std::sin(turn), cosine };
}

/** The wavelengths every BSDF here is shaded at. **/
spectrum::SampledWavelengths wavelengths() {
    return spectrum::SampledWavelengths::visible(0.5F);
}

/** A BSDF shaded about +z with the albedo tables the build integrated, and no closures. **/
bsdf::Bsdf shaded() {
    bsdf::Bsdf out;
    out.frame = kernel::surface::Frame::around(glm::vec3 { 0.0F, 0.0F, 1.0F });
    out.geometric = glm::vec3 { 0.0F, 0.0F, 1.0F };
    out.albedos = v3d::moya::material::ggxAlbedos();
    return out;
}

/** A BSDF of one closure, shaded about +z. **/
bsdf::Bsdf alone(const bsdf::Closure & closure) {
    bsdf::Bsdf out = shaded();
    out.wavelengths = wavelengths();
    out.add(closure);
    return out;
}

/** A colour as a reflectance at the wavelengths. **/
spectrum::SampledSpectrum reflectance(const glm::vec3 & colour) {
    return spectrum::reflectance(colour::acescgTable(), colour, wavelengths());
}

/** A grey weight as a node's weight becomes a spectrum. **/
spectrum::SampledSpectrum weighed(float weight) {
    return spectrum::unbounded(colour::acescgTable(), glm::vec3 { weight }, wavelengths());
}

/** Writes a node of a kind in a group, of a grey weight, facing +z, and gives it. **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the group, then the weight
float * added(Tree & tree, bsdf::Node kind, std::uint32_t group, float weight) {
    const auto at = static_cast<std::uint32_t>(tree[0]);
    tree[0] += 1.0F;
    float * node = tree.data() + 1U + (static_cast<std::size_t>(at) * bsdf::kNodeFloats);
    node[bsdf::kNodeKind] = static_cast<float>(kind);
    node[bsdf::kNodeGroup] = static_cast<float>(group);
    for (std::uint32_t i = 0; i < 3U; ++i) {
        node[bsdf::kNodeWeight + i] = weight;
        node[bsdf::kNodeFirst + i] = 1.0F;
    }
    node[bsdf::kNodeNormal + 2U] = 1.0F;
    return node;
}

/** The BSDF a flattened tree makes, shaded about +z, for light leaving along outgoing. **/
bsdf::Bsdf flattened(const Tree & tree, const glm::vec3 & outgoing) {
    bsdf::Bsdf out = shaded();
    bsdf::Flattened::add(out, tree.data(), colour::acescgTable(), wavelengths(), kernel::surface::Frame::around(glm::vec3 { 0.0F, 0.0F, 1.0F }), outgoing);
    return out;
}

// a translucent node sends light through the surface by Lambert's law: its samples follow its
// density from either side, and a white one sends all a furnace's light through and none back
BOOST_AUTO_TEST_CASE(moya_flattened_translucent_node_is_lambert_through_the_surface_test) {
    Tree tree {};
    added(tree, bsdf::Node::Translucent, 0, 1.0F);
    std::uint32_t seed = 831;
    for (const float cosine : { 0.8F, -0.5F }) {
        BOOST_TEST_CONTEXT("cosine " << cosine) {
            const glm::vec3 outgoing = towards(cosine, 0.6F);
            const bsdf::Bsdf lobe = flattened(tree, outgoing);
            const Fit fit = densityFit(lobe, outgoing, 300000, seed++);
            BOOST_TEST(fit.passes(), "chi-squared " << fit.statistic << " over " << fit.freedom);
            BOOST_TEST(furnace(lobe, outgoing, 100000, seed++, 1.0F) == 1.0F, boost::test_tools::tolerance(0.01F));
            BOOST_TEST(furnace(lobe, outgoing, 100000, seed++, 0.0F) == 0.0F, boost::test_tools::tolerance(1.0e-6F));
        }
    }
}

// each node alone makes the closure of moya's model of the same parameters
BOOST_AUTO_TEST_CASE(moya_flattened_node_is_its_model_test) {
    const glm::vec3 outgoing = towards(0.7F, 0.3F);
    const glm::vec3 incoming = towards(0.5F, 2.5F);
    Tree tree {};
    float * node = added(tree, bsdf::Node::Burley, 0, 0.5F);
    node[bsdf::kNodeFirst] = 0.8F;
    node[bsdf::kNodeFirst + 1U] = 0.4F;
    node[bsdf::kNodeFirst + 2U] = 0.2F;
    node[bsdf::kNodeRoughness] = 0.6F;
    bsdf::Closure closure;
    closure.model = bsdf::Model::Burley;
    closure.weight = weighed(0.5F);
    closure.colour = reflectance(glm::vec3 { 0.8F, 0.4F, 0.2F });
    closure.roughness = 0.6F;
    const spectrum::SampledSpectrum made = flattened(tree, outgoing).evaluate(outgoing, incoming);
    const spectrum::SampledSpectrum expected = alone(closure).evaluate(outgoing, incoming);
    for (int i = 0; i < spectrum::kSamples; ++i) {
        BOOST_TEST(made[i] == expected[i], boost::test_tools::tolerance(1.0e-5F));
    }
}

// a layer scales its base by one less its top's albedo at outgoing's cosine, and weighs both by
// its own weight, and a sum beside it is weighed by its own
BOOST_AUTO_TEST_CASE(moya_flattened_layer_scales_its_base_by_its_top_test) {
    const glm::vec3 incoming = towards(0.6F, 2.2F);
    for (const float cosine : { 0.9F, 0.35F }) {
        const glm::vec3 outgoing = towards(cosine, 0.2F);
        Tree tree {};
        float * layer = added(tree, bsdf::Node::Layer, 0, 0.75F);
        layer[bsdf::kNodeTop] = 1.0F;
        float * top = added(tree, bsdf::Node::Specular, 1, 1.0F);
        top[bsdf::kNodeRoughness] = 0.3F;
        top[bsdf::kNodeRoughness + 1U] = 0.3F;
        top[bsdf::kNodeIor] = 1.5F;
        added(tree, bsdf::Node::Diffuse, 2, 1.0F);
        added(tree, bsdf::Node::Diffuse, 0, 0.25F);

        bsdf::Closure specular;
        specular.model = bsdf::Model::Specular;
        specular.weight = spectrum::SampledSpectrum(1.0F);
        specular.colour = reflectance(glm::vec3 { 1.0F });
        specular.alpha = glm::vec2 { 0.3F };
        specular.ior = 1.5F;
        bsdf::Closure diffuse;
        diffuse.model = bsdf::Model::Diffuse;
        diffuse.weight = reflectance(glm::vec3 { 1.0F });
        const float covered = bsdf::scattering::Specular::albedo(v3d::moya::material::ggxAlbedos(), cosine, 0.3F, 1.5F);
        const spectrum::SampledSpectrum lit = weighed(0.75F);
        const spectrum::SampledSpectrum beside = weighed(0.25F);
        const spectrum::SampledSpectrum whole = weighed(1.0F);
        const spectrum::SampledSpectrum made = flattened(tree, outgoing).evaluate(outgoing, incoming);
        const spectrum::SampledSpectrum over = alone(specular).evaluate(outgoing, incoming);
        const spectrum::SampledSpectrum under = alone(diffuse).evaluate(outgoing, incoming);
        BOOST_TEST_CONTEXT("cosine " << cosine) {
            for (int i = 0; i < spectrum::kSamples; ++i) {
                const float base = (1.0F - std::fmin(whole[i] * covered, 1.0F)) * whole[i] * under[i];
                const float expected = (lit[i] * ((whole[i] * over[i]) + base)) + (beside[i] * under[i]);
                BOOST_TEST(made[i] == expected, boost::test_tools::tolerance(1.0e-4F));
            }
        }
    }
}

// a layer nested in a layer's base is scaled by both tops, and a white tree of them loses no more
// light than its tops reflect away
BOOST_AUTO_TEST_CASE(moya_flattened_nested_layers_conserve_energy_test) {
    const glm::vec3 outgoing = towards(0.6F, 0.9F);
    Tree tree {};
    added(tree, bsdf::Node::Layer, 0, 1.0F)[bsdf::kNodeTop] = 1.0F;
    float * coat = added(tree, bsdf::Node::Specular, 1, 1.0F);
    coat[bsdf::kNodeRoughness] = 0.1F;
    coat[bsdf::kNodeRoughness + 1U] = 0.1F;
    coat[bsdf::kNodeIor] = 1.6F;
    added(tree, bsdf::Node::Layer, 2, 1.0F)[bsdf::kNodeTop] = 3.0F;
    added(tree, bsdf::Node::Sheen, 3, 1.0F)[bsdf::kNodeRoughness] = 0.4F;
    added(tree, bsdf::Node::Diffuse, 4, 1.0F);
    const bsdf::Bsdf layered = flattened(tree, outgoing);
    BOOST_TEST(layered.count == 3U);
    const float energy = furnace(layered, outgoing, 400000, 841);
    BOOST_TEST(energy <= 1.02F);
    BOOST_TEST(energy > 0.9F);
}

// a node whose normal is not the first one's claims the coat frame, and one past the most nodes
// adds nothing
BOOST_AUTO_TEST_CASE(moya_flattened_frames_and_limits_test) {
    const glm::vec3 outgoing = towards(0.8F, 0.1F);
    Tree tree {};
    added(tree, bsdf::Node::Diffuse, 0, 0.5F);
    float * tilted = added(tree, bsdf::Node::Specular, 0, 0.5F);
    const glm::vec3 normal = glm::normalize(glm::vec3 { 0.3F, 0.0F, 1.0F });
    tilted[bsdf::kNodeNormal] = normal.x;
    tilted[bsdf::kNodeNormal + 1U] = normal.y;
    tilted[bsdf::kNodeNormal + 2U] = normal.z;
    tilted[bsdf::kNodeIor] = 1.5F;
    const bsdf::Bsdf two = flattened(tree, outgoing);
    BOOST_TEST_REQUIRE(two.count == 2U);
    BOOST_TEST(!two.closures[0].coated);
    BOOST_TEST(two.closures[1].coated);
    BOOST_TEST(glm::dot(two.coatFrame.normal, normal) == 1.0F, boost::test_tools::tolerance(1.0e-4F));

    Tree full {};
    for (std::uint32_t i = 0; i < bsdf::kMostNodes; ++i) {
        added(full, bsdf::Node::Diffuse, 0, 0.01F);
    }
    full[0] = static_cast<float>(bsdf::kMostNodes + 4U);
    BOOST_TEST(flattened(full, outgoing).count <= bsdf::kMostClosures);
}

};  // namespace

};  // namespace v3d::moya::tracing
