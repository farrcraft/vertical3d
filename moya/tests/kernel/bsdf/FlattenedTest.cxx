/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/colour/RgbTables.h>
#include <moya/libmoya/kernel/bsdf/Bsdf.h>
#include <moya/libmoya/kernel/bsdf/Closure.h>
#include <moya/libmoya/kernel/bsdf/Flattened.h>
#include <moya/libmoya/kernel/bsdf/Layering.h>
#include <moya/libmoya/kernel/bsdf/Model.h>
#include <moya/libmoya/kernel/bsdf/Nodes.h>
#include <moya/libmoya/kernel/bsdf/Sample.h>
#include <moya/libmoya/kernel/bsdf/scattering/Hair.h>
#include <moya/libmoya/kernel/bsdf/reflectance/ThinFilm.h>
#include <moya/libmoya/kernel/bsdf/scattering/Specular.h>
#include <moya/libmoya/kernel/Constants.h>
#include <moya/libmoya/kernel/spectrum/Rgb.h>
#include <moya/libmoya/kernel/spectrum/RgbTable.h>
#include <moya/libmoya/kernel/spectrum/Spectrum.h>
#include <moya/libmoya/kernel/spectrum/Wavelengths.h>
#include <moya/libmoya/kernel/surface/Frame.h>
#include <moya/libmoya/kernel/surface/Hair.h>
#include <moya/libmoya/kernel/volume/Enclosed.h>
#include <moya/libmoya/kernel/volume/Medium.h>
#include <moya/libmoya/kernel/volume/openpbr/Subsurface.h>
#include <moya/libmoya/material/Albedos.h>
#include <moya/tests/support/Scattering.h>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <set>

#include <boost/test/unit_test.hpp>

#include <glm/geometric.hpp>
#include <glm/vec3.hpp>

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

// an emission node makes no closure and covers nothing. It adds its weight times its colour, as an
// illuminant, to the BSDF's emission, scaled as a closure of its group is, so one below a layer
// loses what the top covers. The tree's emitted colour sums the nodes with no layer's scale
BOOST_AUTO_TEST_CASE(moya_flattened_emission_node_adds_to_the_emission_test) {
    const float cosine = 0.7F;
    const glm::vec3 outgoing = towards(cosine, 0.4F);
    const glm::vec3 warm { 0.5F, 0.25F, 1.0F };
    Tree tree {};
    float * glow = added(tree, bsdf::Node::Emission, 0, 2.0F);
    for (std::uint32_t i = 0; i < 3U; ++i) {
        glow[bsdf::kNodeFirst + i] = warm[static_cast<glm::length_t>(i)];
    }
    added(tree, bsdf::Node::Layer, 0, 0.75F)[bsdf::kNodeTop] = 1.0F;
    float * top = added(tree, bsdf::Node::Specular, 1, 1.0F);
    top[bsdf::kNodeRoughness] = 0.3F;
    top[bsdf::kNodeRoughness + 1U] = 0.3F;
    top[bsdf::kNodeIor] = 1.5F;
    added(tree, bsdf::Node::Emission, 2, 1.0F);
    const bsdf::Bsdf made = flattened(tree, outgoing);
    BOOST_TEST(made.count == 1U);

    const spectrum::RgbTable & table = colour::acescgTable();
    const float covered = bsdf::scattering::Specular::albedo(v3d::moya::material::ggxAlbedos(), cosine, 0.3F, 1.5F);
    const spectrum::SampledSpectrum lit = weighed(0.75F);
    const spectrum::SampledSpectrum whole = weighed(1.0F);
    const spectrum::SampledSpectrum own = spectrum::illuminant(table, 2.0F * warm, wavelengths());
    const spectrum::SampledSpectrum below = spectrum::illuminant(table, glm::vec3 { 1.0F }, wavelengths());
    for (int i = 0; i < spectrum::kSamples; ++i) {
        const float expected = own[i] + (lit[i] * (1.0F - std::fmin(whole[i] * covered, 1.0F)) * below[i]);
        BOOST_TEST(made.emission[i] == expected, boost::test_tools::tolerance(1.0e-4F));
    }
    const glm::vec3 summed = bsdf::Flattened::emitted(tree.data(), bsdf::kFlattenedFloats);
    for (glm::length_t i = 0; i < 3; ++i) {
        BOOST_TEST(summed[i] == (2.0F * warm[i]) + 1.0F, boost::test_tools::tolerance(1.0e-6F));
    }
}

// each closure node gives its closure its label, one less than its float, and each part and
// sample of that closure carries it. A node whose label is zero gives none
BOOST_AUTO_TEST_CASE(moya_flattened_a_nodes_label_is_its_closures_test) {
    const glm::vec3 outgoing = towards(0.7F, 0.3F);
    const glm::vec3 incoming = towards(0.5F, 2.5F);
    Tree tree {};
    added(tree, bsdf::Node::Diffuse, 0, 0.5F)[bsdf::kNodeLabel] = 3.0F;
    added(tree, bsdf::Node::Mirror, 0, 0.5F);
    const bsdf::Bsdf made = flattened(tree, outgoing);
    BOOST_TEST_REQUIRE(made.count == 2U);
    BOOST_TEST(made.closures[0].label == 2U);
    BOOST_TEST(made.closures[1].label == kernel::kNoLabel);
    BOOST_TEST(made.part(0, outgoing, incoming).label == 2U);
    BOOST_TEST(made.part(1, outgoing, incoming).label == kernel::kNoLabel);
    std::set<std::uint32_t> drawn;
    for (const float pick : { 0.1F, 0.3F, 0.7F, 0.9F }) {
        const bsdf::Sample sample = made.sample(outgoing, glm::vec2 { pick, 0.4F }, 0.5F);
        BOOST_TEST(sample.label == made.closures[sample.closure].label);
        drawn.insert(sample.label);
    }
    BOOST_TEST((drawn == std::set<std::uint32_t> { 2U, kernel::kNoLabel }));
}

// a medium node makes no closure and covers nothing. The tree's enclosed medium sums each node's
// weight times its absorption, with no layer's scale. A node joins the lobe of its anisotropy, or
// else an empty one, and once both lobes are taken the last one. Its index is the first one given
BOOST_AUTO_TEST_CASE(moya_flattened_medium_nodes_give_the_enclosed_medium_test) {
    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - each in a node's order
    const auto medium = [](Tree & tree, std::uint32_t group, float weight, const glm::vec3 & absorption, const glm::vec3 & scattering, float anisotropy, float ior) {
        float * node = added(tree, bsdf::Node::Medium, group, weight);
        for (std::uint32_t i = 0; i < 3U; ++i) {
            node[bsdf::kNodeFirst + i] = absorption[static_cast<glm::length_t>(i)];
            node[bsdf::kNodeSecond + i] = scattering[static_cast<glm::length_t>(i)];
        }
        node[bsdf::kNodeRoughness] = anisotropy;
        node[bsdf::kNodeIor] = ior;
    };
    Tree tree {};
    added(tree, bsdf::Node::Layer, 0, 0.5F)[bsdf::kNodeTop] = 1.0F;
    float * top = added(tree, bsdf::Node::Dielectric, 1, 1.0F);
    top[bsdf::kNodeIor] = 1.5F;
    medium(tree, 2, 2.0F, glm::vec3 { 0.1F, 0.2F, 0.3F }, glm::vec3 { 0.5F }, 0.3F, 0.0F);
    medium(tree, 2, 1.0F, glm::vec3 { 1.0F }, glm::vec3 { 0.25F }, 0.3F, 1.33F);
    medium(tree, 0, 1.0F, glm::vec3 { 0.0F }, glm::vec3 { 1.0F, 2.0F, 3.0F }, -0.5F, 1.2F);
    medium(tree, 0, 1.0F, glm::vec3 { 0.0F }, glm::vec3 { 0.5F }, 0.9F, 0.0F);
    const bsdf::Bsdf made = flattened(tree, towards(0.7F, 0.4F));
    BOOST_TEST(made.count == 1U);
    BOOST_TEST((made.closures[0].model == bsdf::Model::Dielectric));

    const v3d::moya::kernel::volume::Enclosed enclosed = bsdf::Flattened::enclosed(tree.data(), bsdf::kFlattenedFloats);
    const glm::vec3 absorption { 1.2F, 1.4F, 1.6F };
    const glm::vec3 first { 1.25F };
    const glm::vec3 second { 1.5F, 2.5F, 3.5F };
    for (glm::length_t i = 0; i < 3; ++i) {
        BOOST_TEST(enclosed.medium.absorption[i] == absorption[i], boost::test_tools::tolerance(1.0e-6F));
        BOOST_TEST(enclosed.medium.lobes[0].scattering[i] == first[i], boost::test_tools::tolerance(1.0e-6F));
        BOOST_TEST(enclosed.medium.lobes[1].scattering[i] == second[i], boost::test_tools::tolerance(1.0e-6F));
        BOOST_TEST(enclosed.medium.emission[i] == 0.0F);
    }
    BOOST_TEST(enclosed.medium.lobes[0].anisotropy == 0.3F);
    BOOST_TEST(enclosed.medium.lobes[1].anisotropy == -0.5F);
    BOOST_TEST(enclosed.index == 1.33F);

    Tree none {};
    added(none, bsdf::Node::Diffuse, 0, 1.0F);
    const v3d::moya::kernel::volume::Enclosed empty = bsdf::Flattened::enclosed(none.data(), bsdf::kFlattenedFloats);
    BOOST_TEST(v3d::moya::kernel::volume::empty(empty.medium));
    BOOST_TEST(empty.index == 0.0F);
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

/** A hair whose every parameter is apart from MaterialX's default. **/
kernel::surface::Hair hairOf(float ior) {
    kernel::surface::Hair out;
    out.tintR = glm::vec3 { 0.9F, 0.8F, 0.7F };
    out.tintTT = glm::vec3 { 0.6F, 0.5F, 0.4F };
    out.tintTRT = glm::vec3 { 0.3F, 0.4F, 0.5F };
    out.ior = ior;
    out.roughnessR = glm::vec2 { 0.2F, 0.3F };
    out.roughnessTT = glm::vec2 { 0.1F, 0.4F };
    out.roughnessTRT = glm::vec2 { 0.5F, 0.6F };
    out.cuticleAngle = 0.4F;
    out.absorption = glm::vec3 { 0.2F, 0.5F, 0.9F };
    return out;
}

/** Writes a hair's parameters into its node, where kNodeHairRoughnessTT says. **/
void written(float * node, const kernel::surface::Hair & hair) {
    for (std::uint32_t i = 0; i < 3U; ++i) {
        node[bsdf::kNodeFirst + i] = hair.tintR[static_cast<int>(i)];
        node[bsdf::kNodeSecond + i] = hair.tintTT[static_cast<int>(i)];
        node[bsdf::kNodeThird + i] = hair.tintTRT[static_cast<int>(i)];
        node[bsdf::kNodeHairAbsorption + i] = hair.absorption[static_cast<int>(i)];
    }
    for (std::uint32_t i = 0; i < 2U; ++i) {
        node[bsdf::kNodeRoughness + i] = hair.roughnessR[static_cast<int>(i)];
        node[bsdf::kNodeHairRoughnessTT + i] = hair.roughnessTT[static_cast<int>(i)];
        node[bsdf::kNodeHairRoughnessTRT + i] = hair.roughnessTRT[static_cast<int>(i)];
    }
    node[bsdf::kNodeIor] = hair.ior;
    node[bsdf::kNodeHairCuticle] = hair.cuticleAngle;
}

// a hair node is a fibre of moya's hair model of its parameters, weighed by its node, in the frame
// and at the offset the place gives
BOOST_AUTO_TEST_CASE(moya_flattened_hair_node_is_the_hair_model_test) {
    const glm::vec3 outgoing = towards(0.6F, 0.4F);
    const kernel::surface::Frame along = kernel::surface::Frame::around(glm::normalize(glm::vec3 { 0.2F, 1.0F, 0.3F }));
    const kernel::surface::Hair hair = hairOf(1.6F);
    Tree tree {};
    written(added(tree, bsdf::Node::Hair, 0, 0.5F), hair);
    bsdf::Bsdf made = shaded();
    bsdf::Flattened::add(made, tree.data(), bsdf::kFlattenedFloats, colour::acescgTable(), wavelengths(),
        bsdf::Flattened::Place { .tangents = kernel::surface::Frame::around(glm::vec3 { 0.0F, 0.0F, 1.0F }), .fibre = along, .offset = 0.3F,
            .outgoing = outgoing });

    bsdf::Bsdf expected = shaded();
    expected.wavelengths = wavelengths();
    expected.frame = along;
    expected.coatFrame = along;
    expected.fibre = bsdf::scattering::Hair::fibre(hair, colour::acescgTable(), wavelengths(), 0.3F);
    bsdf::Closure closure;
    closure.model = bsdf::Model::Hair;
    closure.weight = weighed(0.5F);
    closure.roughness = std::sqrt(expected.fibre.variance[0]);
    expected.add(closure);
    BOOST_TEST_REQUIRE(made.count == 1U);
    BOOST_TEST(made.haired());
    for (const glm::vec3 & incoming : { towards(0.5F, 2.5F), towards(-0.7F, 1.0F), towards(0.1F, 4.0F) }) {
        const spectrum::SampledSpectrum one = made.evaluate(outgoing, incoming);
        const spectrum::SampledSpectrum other = expected.evaluate(outgoing, incoming);
        for (int i = 0; i < spectrum::kSamples; ++i) {
            BOOST_TEST(one[i] == other[i], boost::test_tools::tolerance(1.0e-5F));
        }
    }
}

// a BSDF holds one fibre, so a hair node after the first adds nothing, and a tree is read no
// further than the floats it is given
BOOST_AUTO_TEST_CASE(moya_flattened_one_fibre_and_no_more_floats_than_given_test) {
    const glm::vec3 outgoing = towards(0.7F, 0.2F);
    Tree tree {};
    written(added(tree, bsdf::Node::Hair, 0, 0.5F), hairOf(1.6F));
    written(added(tree, bsdf::Node::Hair, 0, 0.5F), hairOf(1.9F));
    added(tree, bsdf::Node::Diffuse, 0, 0.5F);
    const bsdf::Bsdf haired = flattened(tree, outgoing);
    BOOST_TEST_REQUIRE(haired.count == 2U);
    BOOST_TEST((haired.closures[0].model == bsdf::Model::Hair));
    BOOST_TEST((haired.closures[1].model == bsdf::Model::Diffuse));
    BOOST_TEST(haired.fibre.ior == 1.6F);

    Tree three {};
    for (int i = 0; i < 3; ++i) {
        added(three, bsdf::Node::Diffuse, 0, 0.25F);
    }
    bsdf::Bsdf two = shaded();
    bsdf::Flattened::add(two, three.data(), 1U + (2U * bsdf::kNodeFloats), colour::acescgTable(), wavelengths(),
        bsdf::Flattened::Place { .tangents = kernel::surface::Frame::around(glm::vec3 { 0.0F, 0.0F, 1.0F }),
            .fibre = kernel::surface::Frame::around(glm::vec3 { 0.0F, 0.0F, 1.0F }), .offset = 0.0F, .outgoing = outgoing });
    BOOST_TEST(two.count == 2U);
}

/** Writes a subsurface node of a colour, a mean free path and an anisotropy, of a weight. **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - each in a node's order
void subsurfaced(Tree & tree, float weight, const glm::vec3 & colour, const glm::vec3 & path, float anisotropy) {
    float * node = added(tree, bsdf::Node::Subsurface, 0, weight);
    for (std::uint32_t i = 0; i < 3U; ++i) {
        node[bsdf::kNodeFirst + i] = colour[static_cast<glm::length_t>(i)];
        node[bsdf::kNodeSecond + i] = path[static_cast<glm::length_t>(i)];
    }
    node[bsdf::kNodeRoughness] = anisotropy;
}

// a subsurface node is a white diffuse closure of its weight through the surface, which walks, its
// walk seen as its colour. The tree gives the medium below it that OpenPBR's mapping gives its
// colour, mean free path and anisotropy. On a thin wall it reflects its colour and does not walk
BOOST_AUTO_TEST_CASE(moya_flattened_subsurface_node_walks_the_medium_below_it_test) {
    const glm::vec3 colour { 0.9F, 0.6F, 0.4F };
    const glm::vec3 path { 0.5F, 0.25F, 0.125F };
    Tree tree {};
    subsurfaced(tree, 0.75F, colour, path, 0.3F);
    const glm::vec3 outgoing = towards(0.7F, 0.4F);
    const bsdf::Bsdf made = flattened(tree, outgoing);
    BOOST_TEST_REQUIRE(made.count == 1U);
    const bsdf::Closure & walk = made.closures[0];
    BOOST_TEST((walk.model == bsdf::Model::Diffuse));
    BOOST_TEST(walk.through);
    BOOST_TEST(walk.walks);
    const spectrum::SampledSpectrum seen = reflectance(colour);
    const spectrum::SampledSpectrum weight = weighed(0.75F);
    for (int i = 0; i < spectrum::kSamples; ++i) {
        BOOST_TEST(walk.seen[i] == seen[i], boost::test_tools::tolerance(1.0e-6F));
        BOOST_TEST(walk.weight[i] == weight[i], boost::test_tools::tolerance(1.0e-6F));
    }
    BOOST_TEST(furnace(made, outgoing, 100000, 4127, 0.0F) == 0.0F, boost::test_tools::tolerance(1.0e-6F));

    const v3d::moya::kernel::volume::Medium below = bsdf::Flattened::walked(tree.data(), bsdf::kFlattenedFloats);
    const v3d::moya::kernel::volume::Medium expected = v3d::moya::kernel::volume::openpbr::walkedOf(colour, path, 0.3F);
    for (glm::length_t i = 0; i < 3; ++i) {
        BOOST_TEST(below.absorption[i] == expected.absorption[i], boost::test_tools::tolerance(1.0e-6F));
        BOOST_TEST(below.lobes[0].scattering[i] == expected.lobes[0].scattering[i], boost::test_tools::tolerance(1.0e-6F));
        BOOST_TEST(below.absorption[i] + below.lobes[0].scattering[i] == 1.0F / path[i], boost::test_tools::tolerance(1.0e-5F));
    }
    BOOST_TEST(below.lobes[0].anisotropy == 0.3F);

    Tree none {};
    added(none, bsdf::Node::Diffuse, 0, 1.0F);
    BOOST_TEST(v3d::moya::kernel::volume::empty(bsdf::Flattened::walked(none.data(), bsdf::kFlattenedFloats)));

    bsdf::Bsdf thin = shaded();
    const kernel::surface::Frame up = kernel::surface::Frame::around(glm::vec3 { 0.0F, 0.0F, 1.0F });
    bsdf::Flattened::add(thin, tree.data(), bsdf::kFlattenedFloats, colour::acescgTable(), wavelengths(),
        bsdf::Flattened::Place { .tangents = up, .fibre = up, .offset = 0.0F, .outgoing = outgoing, .thin = true });
    BOOST_TEST_REQUIRE(thin.count == 1U);
    BOOST_TEST(!thin.closures[0].through);
    BOOST_TEST(!thin.closures[0].walks);
    const spectrum::SampledSpectrum reflected = seen * weight;
    for (int i = 0; i < spectrum::kSamples; ++i) {
        BOOST_TEST(thin.closures[0].weight[i] == reflected[i], boost::test_tools::tolerance(1.0e-5F));
    }
}

// a path that walks a subsurface leaves it by one white diffuse closure through the surface, of
// weight one, which sends all a furnace's light through and none back
BOOST_AUTO_TEST_CASE(moya_flattened_walk_leaves_by_a_white_lambertian_lobe_test) {
    bsdf::Bsdf left = shaded();
    bsdf::Flattened::walk(left, wavelengths());
    BOOST_TEST_REQUIRE(left.count == 1U);
    BOOST_TEST((left.closures[0].model == bsdf::Model::Diffuse));
    BOOST_TEST(left.closures[0].through);
    BOOST_TEST(!left.closures[0].walks);
    const glm::vec3 outgoing = towards(-0.6F, 1.1F);
    BOOST_TEST(furnace(left, outgoing, 100000, 5113, 1.0F) == 1.0F, boost::test_tools::tolerance(0.01F));
    BOOST_TEST(furnace(left, outgoing, 100000, 5114, 0.0F) == 0.0F, boost::test_tools::tolerance(1.0e-6F));
}

// a specular reflection under a thin film covers what lies below it by the film's reflectance, as
// OpenPBR's layering lets through what the film does not reflect, and a bare one by its albedo
BOOST_AUTO_TEST_CASE(moya_flattened_a_filmed_reflection_covers_by_its_film_test) {
    const auto albedos = v3d::moya::material::ggxAlbedos();
    bsdf::Closure specular;
    specular.model = bsdf::Model::Specular;
    specular.alpha = glm::vec2 { 0.2F };
    specular.ior = 1.5F;
    const float cosine = 0.6F;
    const float reflected = bsdf::scattering::Specular::albedo(albedos, cosine, 0.2F, 1.5F);
    const spectrum::SampledSpectrum bare = bsdf::Flattened::covers(specular, albedos, wavelengths(), cosine);
    specular.film = bsdf::reflectance::ThinFilm { .thickness = 500.0F, .ior = 1.4F };
    specular.filmWeight = 1.0F;
    const spectrum::SampledSpectrum filmed = bsdf::Flattened::covers(specular, albedos, wavelengths(), cosine);
    const spectrum::SampledSpectrum through = bsdf::Layering::filmed(specular, reflected, cosine, wavelengths());
    bool differs = false;
    for (int i = 0; i < spectrum::kSamples; ++i) {
        BOOST_TEST(bare[i] == reflected);
        BOOST_TEST(filmed[i] == 1.0F - through[i], boost::test_tools::tolerance(1.0e-6F));
        differs = differs || std::fabs(filmed[i] - reflected) > 1.0e-3F;
    }
    BOOST_TEST(differs);
}

};  // namespace

};  // namespace v3d::moya::tracing
