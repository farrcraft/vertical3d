/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "GpuRecords.h"

#include <moya/libmoya/film/Channel.h>
#include <moya/libmoya/film/Compare.h>
#include <moya/libmoya/film/DeepSample.h>
#include <moya/libmoya/film/Snapshot.h>
#include <moya/libmoya/integrate/Trails.h>
#include <moya/libmoya/kernel/integrate/Trail.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/Value.h>
#include <moya/tests/support/References.h>

#include <algorithm>
#include <bit>
#include <cctype>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <tuple>
#include <vector>

#include <boost/test/unit_test.hpp>

namespace v3d::moya::tracing::cases {

namespace {

namespace film = v3d::moya::film;
namespace scene = v3d::moya::scene;

/** How many of the CPU's standard errors of the beauty a float may lie from the CPU's. **/
constexpr float kAllowed = 5.0F;

/** The share of a float, or of one, that rounding between the devices may move it by. **/
constexpr float kRounding = 1.0e-4F;

/** How far a Cryptomatte coverage may lie from the CPU's, by rounding alone. **/
constexpr float kCoverage = 1.0e-3F;

/** The samples of the adaptive render, and the noise at which its pixels stop. **/
constexpr std::int32_t kAdaptiveSamples = 128;
constexpr float kThreshold = 0.05F;

/** Whether a float lies within kAllowed of the beauty's error, and rounding, of the CPU's. **/
bool near(float got, float want, float error) {
    return got == want || std::fabs(got - want) <= (kAllowed * error) + (kRounding * std::fmax(1.0F, std::fabs(want)));
}

/** Whether a film channel is a Cryptomatte layer's ranks: the layer's name and two digits. **/
bool ranked(const std::string & channel, const std::map<std::string, std::string> & manifests) {
    return std::ranges::any_of(manifests, [&](const auto & held) {
        const std::string & layer = held.first;
        return channel.size() == layer.size() + 2U && channel.starts_with(layer) && std::isdigit(static_cast<unsigned char>(channel[layer.size()])) != 0 &&
            std::isdigit(static_cast<unsigned char>(channel[layer.size() + 1U])) != 0;
    });
}

/**
 * Where the GPU's film channels first differ from the CPU's, or empty. A Cryptomatte rank's ID
 * matches exactly, and its coverage by rounding alone.
 **/
std::string channelsDiffer(const film::Snapshot & got, const film::Snapshot & want) {
    const std::size_t pixels = want.errors.size();
    for (std::size_t index = 0; index < want.channels.size(); ++index) {
        const film::Channel & channel = want.channels[index];
        const bool ids = ranked(channel.name, want.manifests);
        for (std::size_t pixel = 0; pixel < pixels; ++pixel) {
            for (std::uint32_t i = 0; i < channel.components; ++i) {
                const std::size_t at = (pixel * want.stride) + want.offsets[index] + i;
                const float left = got.values[at];
                const float right = want.values[at];
                bool same = near(left, right, want.errors[pixel]);
                if (ids) {
                    same = i % 2U == 0U ? std::bit_cast<std::uint32_t>(left) == std::bit_cast<std::uint32_t>(right) : std::fabs(left - right) <= kCoverage;
                }
                if (!same) {
                    return channel.name + " at pixel " + std::to_string(pixel);
                }
            }
        }
    }
    return {};
}

/** Whether two pictures hold the same deep samples, every field of each. **/
bool sameDeep(const film::Snapshot & left, const film::Snapshot & right) {
    return std::ranges::equal(left.deep, right.deep, [](const std::vector<film::DeepSample> & one, const std::vector<film::DeepSample> & other) {
        return std::ranges::equal(one, other, [](const film::DeepSample & first, const film::DeepSample & second) {
            return first.depth == second.depth && first.red == second.red && first.green == second.green && first.blue == second.blue &&
                first.alpha == second.alpha && first.object == second.object && first.material == second.material && first.back == second.back;
        });
    });
}

/** Whether two trails hold the same events, in the same order. **/
bool sameTrail(const std::vector<kernel::integrate::Step> & left, const std::vector<kernel::integrate::Step> & right) {
    return std::ranges::equal(left, right, [](const kernel::integrate::Step & first, const kernel::integrate::Step & second) {
        return first.event.type == second.event.type && first.event.scattering == second.event.scattering && first.event.label == second.event.label &&
            first.gathered == second.gathered;
    });
}

/** A change that samples adaptively, to kThreshold over kAdaptiveSamples. **/
void adaptive(scene::Scene & scene) {
    references::option("samples", scene::Value::integer(kAdaptiveSamples))(scene);
    references::option("noiseThreshold", scene::Value::number(kThreshold))(scene);
}

};  // namespace

void aRecordIsTheSameOnEveryRun(GpuDevice & gpu) {
    for (const std::string & name : references::compositingScenes()) {
        BOOST_TEST_CONTEXT(name) {
            const film::Snapshot first = references::rendered(gpu, name);
            const film::Snapshot second = references::rendered(gpu, name);
            BOOST_TEST(first.values == second.values);
            BOOST_TEST(first.errors == second.errors);
            BOOST_TEST(sameDeep(first, second));
            BOOST_TEST(first.manifests == second.manifests);
        }
    }
}

void aTrailHoldsTheCpusEvents(GpuDevice & gpu, CpuDevice & host) {
    integrate::Trails got;
    integrate::Trails want;
    std::ignore = references::rendered(gpu, "compositing-lpe", {}, &got);
    std::ignore = references::rendered(host, "compositing-lpe", {}, &want);
    BOOST_REQUIRE(got.pixels.size() == want.pixels.size());
    for (std::size_t pixel = 0; pixel < want.pixels.size(); ++pixel) {
        BOOST_TEST(sameTrail(got.pixels[pixel], want.pixels[pixel]), "pixel " << pixel);
    }
}

void anAdaptiveRenderStopsTheSamePixelsOnEveryRun(GpuDevice & gpu, CpuDevice & host) {
    const film::Snapshot first = references::rendered(gpu, "compositing-crypto", adaptive);
    const film::Snapshot second = references::rendered(gpu, "compositing-crypto", adaptive);
    const film::Snapshot reference = references::rendered(host, "compositing-crypto", adaptive);
    BOOST_TEST(first.samples == second.samples);
    BOOST_TEST(first.values == second.values);
    const auto [fewest, most] = std::ranges::minmax(first.samples);
    BOOST_TEST(fewest < most, "no pixel stopped before the others");
    BOOST_TEST(film::furthest(first, reference).sigmas < kAllowed);
    const std::string channels = channelsDiffer(first, reference);
    BOOST_TEST(channels.empty(), channels);
}

};  // namespace v3d::moya::tracing::cases
