/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/guide/Field.h>
#include <moya/libmoya/kernel/Constants.h>
#include <moya/libmoya/kernel/guide/DirectionNode.h>
#include <moya/libmoya/kernel/guide/Field.h>
#include <moya/libmoya/kernel/guide/SpaceNode.h>
#include <moya/libmoya/kernel/guide/Square.h>
#include <moya/libmoya/kernel/guide/Vertices.h>
#include <moya/libmoya/kernel/guide/Weight.h>
#include <moya/libmoya/kernel/spectrum/Colorimetry.h>
#include <moya/libmoya/kernel/spectrum/Spectrum.h>
#include <moya/libmoya/kernel/spectrum/Wavelengths.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <optional>
#include <random>
#include <span>
#include <stdexcept>
#include <thread>
#include <utility>
#include <vector>

#include <boost/test/unit_test.hpp>

#include <glm/geometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace {

namespace kernel = v3d::moya::kernel;
using kernel::kPi;
using v3d::moya::guide::Field;

/** An iteration's samples a pixel large enough that no leaf splits. **/
constexpr std::uint32_t kNoSplit = 1U << 30U;

/** A training sample: where, from which direction, and its weight. **/
struct Training {
    glm::vec3 point { 0.0F };
    glm::vec3 direction { 0.0F, 0.0F, 1.0F };
    float weight { 1.0F };
};

/** A number of [0, 1) from a generator, the same on every standard library. **/
float uniform(std::mt19937 & random) {
    return static_cast<float>(random() >> 8U) * 0x1.0p-24F;
}

/** A direction drawn about +z with a density of its cosine over pi. **/
glm::vec3 cosineAboutZ(std::mt19937 & random) {
    const float radius = std::sqrt(uniform(random));
    const float angle = 2.0F * kPi * uniform(random);
    return glm::vec3 { radius * std::cos(angle), radius * std::sin(angle), std::sqrt(std::fmax(0.0F, 1.0F - (radius * radius))) };
}

/** Adds training samples to a field through kernel code. **/
void train(Field & field, const std::vector<Training> & samples) {
    const kernel::guide::Field view = field.view();
    for (const Training & sample : samples) {
        view.train(view.leafAt(sample.point), sample.direction, sample.weight);
    }
}

/** Every array of a field's view, as bytes, so two fields can be compared. **/
std::vector<unsigned char> bytesOf(Field & field) {
    const kernel::guide::Field view = field.view();
    std::vector<unsigned char> out;
    const auto append = [&out](const void * data, std::size_t size) {
        const auto * bytes = static_cast<const unsigned char *>(data);
        out.insert(out.end(), bytes, bytes + size);
    };
    append(&view.lower, sizeof(view.lower));
    append(&view.side, sizeof(view.side));
    append(view.space.data, view.space.size * sizeof(kernel::guide::SpaceNode));
    append(view.sampling.data, view.sampling.size * sizeof(kernel::guide::DirectionNode));
    append(view.training.data, view.training.size * sizeof(glm::uvec4));
    return out;
}

/** Training samples spread over the unit cube, from cosine lobes about +z, of varied weights. **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the count, then the seed
std::vector<Training> spread(std::size_t count, std::uint32_t seed) {
    // NOLINTNEXTLINE(bugprone-random-generator-seed) - every run trains from the same samples
    std::mt19937 random { seed };
    std::vector<Training> out(count);
    for (Training & sample : out) {
        sample.point = glm::vec3 { uniform(random), uniform(random), uniform(random) };
        sample.direction = cosineAboutZ(random);
        sample.weight = std::exp2((uniform(random) * 20.0F) - 10.0F);
    }
    return out;
}

/** What a field's training holds: its training quadtrees' sums, then each leaf's count. **/
std::vector<std::uint64_t> trainedOf(Field & field) {
    const kernel::guide::Field view = field.view();
    std::vector<std::uint64_t> out(view.sums.data, view.sums.data + view.sums.size);
    out.insert(out.end(), view.counts.data, view.counts.data + view.counts.size);
    return out;
}

/** A field over the unit cube that has learned from samples spread through it, and split. **/
Field splitField() {
    Field field { glm::vec3 { 0.0F }, glm::vec3 { 1.0F } };
    train(field, spread(31000U, 3U));
    field.update(1U);
    return field;
}

/** The field words hold, which the case expects them to. **/
Field readBack(const std::vector<std::uint32_t> & words) {
    std::optional<Field> out = Field::read(words);
    if (!out) {
        throw std::runtime_error("words that hold no field");
    }
    return std::move(*out);
}

/** One sample's luminance of a spectrum of one value at every wavelength. **/
float luminanceOf(float value, const kernel::spectrum::SampledWavelengths & wavelengths) {
    return kernel::spectrum::toXyz(kernel::spectrum::SampledSpectrum(value), wavelengths).y;
}

// the map from directions to the square keeps them, and each axis's ends land where they belong
BOOST_AUTO_TEST_CASE(moya_guide_a_direction_maps_to_the_square_and_back_test) {
    // NOLINTNEXTLINE(bugprone-random-generator-seed) - every run checks the same directions
    std::mt19937 random { 7U };
    for (int i = 0; i < 1000; ++i) {
        const glm::vec3 direction = glm::normalize(glm::vec3 { uniform(random) - 0.5F, uniform(random) - 0.5F, uniform(random) - 0.5F });
        const glm::vec2 square = kernel::guide::squareOf(direction);
        BOOST_TEST(square.x >= 0.0F);
        BOOST_TEST(square.x < 1.0F);
        BOOST_TEST(square.y >= 0.0F);
        BOOST_TEST(square.y < 1.0F);
        BOOST_TEST(glm::length(kernel::guide::directionOf(square) - direction) < 1.0e-5F);
    }
    BOOST_TEST(kernel::guide::squareOf(glm::vec3 { 0.0F, 0.0F, -1.0F }).x == 0.0F);
    BOOST_TEST(kernel::guide::squareOf(glm::vec3 { 0.0F, 0.0F, 1.0F }).x < 1.0F);
    BOOST_TEST(kernel::guide::squareOf(glm::vec3 { 0.0F, -1.0F, 0.0F }).y == 0.75F);
}

// a weight is counted in units of 2^-20, held to 2^28, and nothing for one that is not above zero
BOOST_AUTO_TEST_CASE(moya_guide_a_weight_is_counted_in_fixed_point_test) {
    BOOST_TEST(kernel::guide::fixedWeight(1.0F) == 1048576U);
    BOOST_TEST(kernel::guide::fixedWeight(0x1.0p-20F) == 1U);
    BOOST_TEST(kernel::guide::fixedWeight(0x1.0p-21F) == 0U);
    BOOST_TEST(kernel::guide::fixedWeight(1.0e30F) == (std::uint64_t { 1 } << 48U));
    BOOST_TEST(kernel::guide::fixedWeight(std::numeric_limits<float>::infinity()) == (std::uint64_t { 1 } << 48U));
    BOOST_TEST(kernel::guide::fixedWeight(-1.0F) == 0U);
    BOOST_TEST(kernel::guide::fixedWeight(std::numeric_limits<float>::quiet_NaN()) == 0U);
}

// a field that has learned nothing has one leaf, which does not guide, and trains directions in
// 256 even cells: 85 nodes down to the depth where a cell holds less than one hundredth
BOOST_AUTO_TEST_CASE(moya_guide_a_new_field_does_not_guide_and_trains_evenly_test) {
    Field field { glm::vec3 { -1.0F, 0.0F, 0.0F }, glm::vec3 { 3.0F, 1.0F, 2.0F } };
    const kernel::guide::Field view = field.view();
    BOOST_TEST(view.space.size == 1U);
    BOOST_TEST(!view.guides(0U));
    BOOST_TEST(view.density(0U, glm::vec3 { 0.0F, 0.0F, 1.0F }) == 0.0F);
    BOOST_TEST(view.sampling.size == 0U);
    BOOST_TEST(view.training.size == 85U);
    BOOST_TEST(view.sums.size == 4U * 85U);
    // the cube has the box's centre and its longest side
    BOOST_TEST(view.side == 4.0F);
    BOOST_TEST(view.lower.y == -1.5F);
    BOOST_TEST(view.lower.z == -1.0F);
}

// a field trained from a cosine lobe draws directions from it: its density follows the cosine,
// integrates to one over the sphere, and is what sample() reports for each direction it draws
BOOST_AUTO_TEST_CASE(moya_guide_a_trained_quadtree_samples_its_distribution_test) {
    Field field { glm::vec3 { 0.0F }, glm::vec3 { 1.0F } };
    // NOLINTNEXTLINE(bugprone-random-generator-seed) - every run trains from the same samples
    std::mt19937 random { 11U };
    for (int iteration = 0; iteration < 2; ++iteration) {
        std::vector<Training> samples(200000);
        for (Training & sample : samples) {
            sample.point = glm::vec3 { 0.5F };
            sample.direction = cosineAboutZ(random);
        }
        train(field, samples);
        field.update(kNoSplit);
    }
    const kernel::guide::Field view = field.view();
    BOOST_TEST_REQUIRE(view.guides(0U));

    // the density over the square, at the middles of a fine grid, sums to one
    constexpr int kAcross = 512;
    double integral = 0.0;
    for (int i = 0; i < kAcross; ++i) {
        for (int j = 0; j < kAcross; ++j) {
            const glm::vec2 square { (static_cast<float>(i) + 0.5F) / static_cast<float>(kAcross), (static_cast<float>(j) + 0.5F) / static_cast<float>(kAcross) };
            integral += 4.0 * kPi * view.density(0U, kernel::guide::directionOf(square));
        }
    }
    integral /= kAcross * kAcross;
    BOOST_TEST(integral == 1.0, boost::test_tools::tolerance(0.01));

    // the density near the pole and partway down follows the cosine over pi
    for (const float cosine : { 0.9F, 0.6F, 0.3F }) {
        const glm::vec3 direction { std::sqrt(1.0F - (cosine * cosine)), 0.0F, cosine };
        BOOST_TEST_CONTEXT("cosine " << cosine) {
            BOOST_TEST(view.density(0U, direction) == cosine / kPi, boost::test_tools::tolerance(0.15F));
        }
    }
    BOOST_TEST(view.density(0U, glm::vec3 { 0.0F, 0.0F, -1.0F }) == 0.0F);

    // drawn directions fall as the lobe does, three quarters of them above a cosine of a half,
    // and each with the density density() gives it
    constexpr int kDrawn = 100000;
    int above = 0;
    int below = 0;
    int differing = 0;
    for (int i = 0; i < kDrawn; ++i) {
        float density = 0.0F;
        const glm::vec3 direction = view.sample(0U, glm::vec2 { uniform(random), uniform(random) }, density);
        above += direction.z > 0.5F ? 1 : 0;
        below += direction.z < 0.0F ? 1 : 0;
        const float again = view.density(0U, direction);
        differing += std::fabs(again - density) > 1.0e-3F * density ? 1 : 0;
    }
    BOOST_TEST(static_cast<double>(above) / kDrawn == 0.75, boost::test_tools::tolerance(0.02));
    BOOST_TEST(below == 0);
    // a direction drawn at a cell's edge may round into its neighbour
    BOOST_TEST(differing < kDrawn / 1000);
}

// the same training samples make the same field, byte for byte, in reverse order and added by
// four threads at once, through two updates that split leaves
BOOST_AUTO_TEST_CASE(moya_guide_a_field_is_the_same_from_samples_in_any_order_test) {
    Field ordered { glm::vec3 { 0.0F }, glm::vec3 { 1.0F } };
    Field reversed { glm::vec3 { 0.0F }, glm::vec3 { 1.0F } };
    Field threaded { glm::vec3 { 0.0F }, glm::vec3 { 1.0F } };
    for (std::uint32_t iteration = 0; iteration < 2U; ++iteration) {
        const std::vector<Training> samples = spread(60000, 23U + iteration);
        train(ordered, samples);
        train(reversed, std::vector<Training>(samples.rbegin(), samples.rend()));
        const kernel::guide::Field view = threaded.view();
        std::vector<std::thread> threads;
        threads.reserve(4U);
        for (std::size_t part = 0; part < 4U; ++part) {
            threads.emplace_back([&samples, view, part] {
                for (std::size_t i = part; i < samples.size(); i += 4U) {
                    view.train(view.leafAt(samples[i].point), samples[i].direction, samples[i].weight);
                }
            });
        }
        for (std::thread & thread : threads) {
            thread.join();
        }
        ordered.update(1U);
        reversed.update(1U);
        threaded.update(1U);
    }
    BOOST_TEST(ordered.view().space.size > 1U);
    BOOST_TEST(bytesOf(ordered) == bytesOf(reversed));
    BOOST_TEST(bytesOf(ordered) == bytesOf(threaded));
}

// a leaf that took more samples than the split count halves across x, and each half across y
// while it holds more, each keeping the quadtree its parent learned
BOOST_AUTO_TEST_CASE(moya_guide_a_leaf_that_takes_many_samples_splits_test) {
    Field field { glm::vec3 { 0.0F }, glm::vec3 { 1.0F } };
    // 31000 samples split the root into halves of 15500, which split again into quarters of 7750
    const std::vector<Training> samples = spread(31000, 5U);
    train(field, samples);
    field.update(1U);
    const kernel::guide::Field view = field.view();
    BOOST_TEST_REQUIRE(view.space.size == 7U);
    BOOST_TEST(view.space[0].axis == 0U);
    BOOST_TEST(view.space[view.space[0].left].axis == 1U);
    BOOST_TEST(view.space[view.space[0].left + 1U].axis == 1U);
    const std::uint32_t lowLow = view.leafAt(glm::vec3 { 0.25F, 0.25F, 0.1F });
    BOOST_TEST(view.leafAt(glm::vec3 { 0.25F, 0.25F, 0.9F }) == lowLow);
    BOOST_TEST(view.leafAt(glm::vec3 { 0.75F, 0.25F, 0.1F }) != lowLow);
    BOOST_TEST(view.leafAt(glm::vec3 { 0.25F, 0.75F, 0.1F }) != lowLow);
    BOOST_TEST(view.leafAt(glm::vec3 { 0.75F, 0.75F, 0.1F }) != view.leafAt(glm::vec3 { 0.75F, 0.25F, 0.1F }));
    // a point outside the cube is in the leaf nearest it
    BOOST_TEST(view.leafAt(glm::vec3 { -5.0F, -5.0F, 0.5F }) == lowLow);
    const glm::vec3 up { 0.0F, 0.0F, 1.0F };
    for (std::uint32_t i = 0; i < view.space.size; ++i) {
        if (view.space[i].leaf()) {
            BOOST_TEST_CONTEXT("leaf " << i) {
                BOOST_TEST(view.guides(i));
                BOOST_TEST(view.density(i, up) == view.density(lowLow, up));
            }
        }
    }
}

// light from one direction divides the training quadtree a few depths further each iteration.
// It reaches the deepest cell about it with one node at each depth. A leaf that then learns
// nothing stops guiding and trains evenly again
BOOST_AUTO_TEST_CASE(moya_guide_a_quadrant_that_loses_its_light_is_merged_test) {
    Field field { glm::vec3 { 0.0F }, glm::vec3 { 1.0F } };
    const glm::vec3 direction = glm::normalize(glm::vec3 { 0.3F, -0.2F, 0.9F });
    for (int iteration = 0; iteration < 10; ++iteration) {
        train(field, std::vector<Training>(1000, Training { .point = glm::vec3 { 0.5F }, .direction = direction }));
        field.update(kNoSplit);
    }
    {
        const kernel::guide::Field view = field.view();
        BOOST_TEST(view.training.size == 20U);
        BOOST_TEST(view.sampling.size == 20U);
        float density = 0.0F;
        const glm::vec3 drawn = view.sample(0U, glm::vec2 { 0.3F, 0.8F }, density);
        BOOST_TEST(glm::dot(drawn, direction) > 0.9999F);
        BOOST_TEST(density > 1.0e9F);
    }
    field.update(kNoSplit);
    const kernel::guide::Field view = field.view();
    BOOST_TEST(!view.guides(0U));
    BOOST_TEST(view.training.size == 85U);
}

// a path trains each point it kept, in that point's leaf and along its direction, by the luminance
// of the light it gathered after the point over what it reached there
BOOST_AUTO_TEST_CASE(moya_guide_a_path_trains_each_point_on_the_light_after_it_test) {
    using kernel::spectrum::SampledSpectrum;
    Field kept = splitField();
    Field direct = splitField();
    const kernel::spectrum::SampledWavelengths wavelengths = kernel::spectrum::SampledWavelengths::visible(0.37F);
    const glm::vec3 near { 0.1F };
    const glm::vec3 far { 0.9F };
    const glm::vec3 up { 0.0F, 0.0F, 1.0F };
    const glm::vec3 aside = glm::normalize(glm::vec3 { 1.0F, -1.0F, 0.2F });
    const kernel::guide::Field view = kept.view();
    BOOST_TEST(view.leafAt(near) != view.leafAt(far));
    kernel::guide::Vertices vertices;
    vertices.keep(view, near, up, SampledSpectrum(0.25F), SampledSpectrum(0.5F));
    vertices.keep(view, far, aside, SampledSpectrum(0.5F), SampledSpectrum(0.125F));
    BOOST_TEST(vertices.count == 2U);
    vertices.train(view, SampledSpectrum(1.0F), wavelengths);
    const kernel::guide::Field other = direct.view();
    other.train(other.leafAt(near), up, luminanceOf(1.5F, wavelengths));
    other.train(other.leafAt(far), aside, luminanceOf(4.0F, wavelengths));
    BOOST_TEST(luminanceOf(1.5F, wavelengths) > 0.0F);
    BOOST_TEST(trainedOf(kept) == trainedOf(direct));
}

// a point after which the path gathered nothing, or that it reached with nothing, counts as a
// sample of no weight, and a path keeps no more than its first kMostVertices points
BOOST_AUTO_TEST_CASE(moya_guide_a_path_keeps_its_first_points_and_counts_the_dark_ones_test) {
    using kernel::spectrum::SampledSpectrum;
    Field kept = splitField();
    Field direct = splitField();
    const kernel::spectrum::SampledWavelengths wavelengths = kernel::spectrum::SampledWavelengths::visible(0.61F);
    const glm::vec3 point { 0.3F, 0.7F, 0.4F };
    const glm::vec3 up { 0.0F, 0.0F, 1.0F };
    const glm::vec3 down { 0.0F, 0.0F, -1.0F };
    const kernel::guide::Field view = kept.view();
    kernel::guide::Vertices vertices;
    vertices.keep(view, point, down, SampledSpectrum(1.0F), SampledSpectrum(0.5F));
    vertices.keep(view, point, down, SampledSpectrum(0.0F), SampledSpectrum(0.0F));
    for (std::uint32_t i = 2U; i < kernel::guide::kMostVertices + 3U; ++i) {
        vertices.keep(view, point, up, SampledSpectrum(0.0F), SampledSpectrum(2.0F));
    }
    BOOST_TEST(vertices.count == kernel::guide::kMostVertices);
    vertices.train(view, SampledSpectrum(1.0F), wavelengths);
    const kernel::guide::Field other = direct.view();
    const std::uint32_t leaf = other.leafAt(point);
    other.train(leaf, down, 0.0F);
    other.train(leaf, down, 0.0F);
    for (std::uint32_t i = 2U; i < kernel::guide::kMostVertices; ++i) {
        other.train(leaf, up, luminanceOf(0.5F, wavelengths));
    }
    BOOST_TEST(trainedOf(kept) == trainedOf(direct));
}


// a field gives its words, what it took since its last update included. It reads back from them to
// the same field. Words cut short, run long or with a child before its parent read as none
BOOST_AUTO_TEST_CASE(moya_guide_a_field_reads_back_from_its_words_test) {
    Field field = splitField();
    train(field, spread(5000U, 7U));
    const std::vector<std::uint32_t> words = field.words();
    Field read = readBack(words);
    BOOST_TEST(read.words() == words, boost::test_tools::per_element());
    BOOST_TEST(bytesOf(read) == bytesOf(field));
    BOOST_TEST(trainedOf(read) == trainedOf(field));
    BOOST_TEST(!read.frozen());
    field.freeze();
    Field frozen = readBack(field.words());
    BOOST_TEST(frozen.frozen());
    BOOST_TEST(bytesOf(frozen) == bytesOf(field));
    BOOST_TEST(!Field::read(std::span<const std::uint32_t>(words).first(words.size() - 1U)).has_value());
    std::vector<std::uint32_t> longer = words;
    longer.push_back(0U);
    BOOST_TEST(!Field::read(longer).has_value());
    // a field of one leaf holds its sampling quadtree after the leaf's node, axis and count: a root
    // whose first child is itself
    Field leaf { glm::vec3 { 0.0F }, glm::vec3 { 1.0F } };
    train(leaf, spread(2000U, 5U));
    leaf.update(kNoSplit);
    std::vector<std::uint32_t> looped = leaf.words();
    const std::size_t root = 6U + 4U;
    BOOST_TEST_REQUIRE(Field::read(looped).has_value());
    BOOST_TEST_REQUIRE(looped[root] != 0U);
    looped[root + 1U] = 0U;
    BOOST_TEST(!Field::read(looped).has_value());
}

// a frozen field still guides as it did, and takes no training samples: its view trains() false,
// and has no training arrays
BOOST_AUTO_TEST_CASE(moya_guide_a_frozen_field_takes_no_training_test) {
    Field field = splitField();
    const glm::vec3 point { 0.3F, 0.7F, 0.4F };
    const glm::vec3 up { 0.0F, 0.0F, 1.0F };
    const kernel::guide::Field learning = field.view();
    const std::uint32_t leaf = learning.leafAt(point);
    BOOST_TEST(learning.trains());
    BOOST_TEST_REQUIRE(learning.guides(leaf));
    const float density = learning.density(leaf, up);
    field.freeze();
    const kernel::guide::Field frozen = field.view();
    BOOST_TEST(!frozen.trains());
    BOOST_TEST(frozen.training.size == 0U);
    BOOST_TEST(frozen.sums.size == 0U);
    BOOST_TEST(frozen.counts.size == 0U);
    BOOST_TEST(frozen.leafAt(point) == leaf);
    BOOST_TEST(frozen.density(leaf, up) == density);
}

// a field restored to what it had taken drops the samples added since, and is then the same as one
// that never took them
BOOST_AUTO_TEST_CASE(moya_guide_a_restored_field_drops_what_it_took_since_test) {
    Field field = splitField();
    Field kept = splitField();
    train(field, spread(4000U, 11U));
    train(kept, spread(4000U, 11U));
    const Field::Taken taken = field.taken();
    train(field, spread(4000U, 13U));
    BOOST_TEST(trainedOf(field) != trainedOf(kept));
    field.restore(taken);
    BOOST_TEST(trainedOf(field) == trainedOf(kept));
    field.update(1U);
    kept.update(1U);
    BOOST_TEST(bytesOf(field) == bytesOf(kept));
}

};  // namespace
