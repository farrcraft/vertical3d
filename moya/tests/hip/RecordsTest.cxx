/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/tests/hip/Hip.h>
#include <moya/tests/hip/Rendered.h>

#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/device/gpu/HipDevice.h>
#include <moya/libmoya/film/Channel.h>
#include <moya/libmoya/film/Compare.h>
#include <moya/libmoya/film/DeepSample.h>
#include <moya/libmoya/film/Snapshot.h>
#include <moya/libmoya/integrate/Trails.h>
#include <moya/libmoya/kernel/integrate/Trail.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/Value.h>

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

#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>

namespace v3d::moya::tracing::hip {
namespace {

namespace film = v3d::moya::film;
namespace scene = v3d::moya::scene;

/**
 * The scenes made for compositing: channels of the first hit by every combine, light path
 * expressions, light groups, Cryptomatte, deep output, and a denoiser's features.
 **/
constexpr const char * kScenes[] = {
    "compositing-hits",
    "compositing-lpe",
    "compositing-groups",
    "compositing-crypto",
    "compositing-deep",
    "compositing-denoise",
};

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

/** A pixel's deep samples composited front to back: red, green, blue and alpha. **/
std::vector<float> flattened(const std::vector<film::DeepSample> & samples) {
    std::vector<float> out(4, 0.0F);
    float clear = 1.0F;
    for (const film::DeepSample & sample : samples) {
        out[0] += clear * sample.red;
        out[1] += clear * sample.green;
        out[2] += clear * sample.blue;
        out[3] += clear * sample.alpha;
        clear *= 1.0F - sample.alpha;
    }
    return out;
}

/**
 * Where a picture's deep samples, flattened, first differ from its own beauty and alpha by more
 * than rounding, or empty. The beauty is compared with the CPU's apart. The deep samples are not
 * compared with the CPU's. A camera sample that passes a cut-out surface on one device may meet
 * it on the other, since HIP RT asks about the surfaces along a ray in another order. The
 * beauty's errors measure its light and not its coverage.
 **/
std::string deepDiffers(const film::Snapshot & picture) {
    for (std::size_t pixel = 0; pixel < picture.deep.size(); ++pixel) {
        const std::vector<float> flat = flattened(picture.deep[pixel]);
        for (std::size_t i = 0; i < flat.size(); ++i) {
            const float beauty = picture.values[(pixel * picture.stride) + i];
            if (std::fabs(flat[i] - beauty) > kRounding * std::fmax(1.0F, std::fabs(beauty))) {
                return "the deep samples at pixel " + std::to_string(pixel);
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
    option("samples", scene::Value::integer(kAdaptiveSamples))(scene);
    option("noiseThreshold", scene::Value::number(kThreshold))(scene);
}

// each compositing scene renders on the GPU as on the CPU: the beauty and every channel within
// kAllowed of the beauty's errors, and each Cryptomatte ID and manifest exactly. Each pixel's deep
// samples flatten to its beauty, as the CPU's do
BOOST_AUTO_TEST_CASE(moya_hip_records_every_compositing_scene_renders_as_on_the_cpu_test) {
    device::CpuDevice host;
    const boost::shared_ptr<device::gpu::HipDevice> gpu = opened(host);
    for (const char * name : kScenes) {
        BOOST_TEST_CONTEXT(name) {
            const film::Snapshot picture = rendered(*gpu, name);
            const film::Snapshot reference = rendered(host, name);
            BOOST_REQUIRE(picture.resolution == reference.resolution);
            const film::Furthest furthest = film::furthest(picture, reference);
            BOOST_TEST(furthest.sigmas < kAllowed, "pixel " << furthest.pixel.x << ", " << furthest.pixel.y << " lies " << furthest.sigmas << " errors away");
            BOOST_TEST(picture.manifests == reference.manifests);
            const std::string channels = channelsDiffer(picture, reference);
            BOOST_TEST(channels.empty(), channels);
            BOOST_TEST(picture.deep.size() == reference.deep.size());
            const std::string deep = deepDiffers(picture);
            BOOST_TEST(deep.empty(), deep);
        }
    }
}

// a compositing scene renders the same bytes on the GPU on every run, in every channel, deep
// sample and manifest, though its paths finish in any order
BOOST_AUTO_TEST_CASE(moya_hip_records_a_picture_is_the_same_on_every_run_test) {
    device::CpuDevice host;
    const boost::shared_ptr<device::gpu::HipDevice> gpu = opened(host);
    for (const char * name : kScenes) {
        BOOST_TEST_CONTEXT(name) {
            const film::Snapshot first = rendered(*gpu, name);
            const film::Snapshot second = rendered(*gpu, name);
            BOOST_TEST(first.values == second.values);
            BOOST_TEST(first.errors == second.errors);
            BOOST_TEST(sameDeep(first, second));
            BOOST_TEST(first.manifests == second.manifests);
        }
    }
}

// each pixel's trail on the GPU holds the CPU's events, in the CPU's order: the light a light
// sample gathers before the bounce the path goes on by
BOOST_AUTO_TEST_CASE(moya_hip_records_a_trail_holds_the_cpus_events_test) {
    device::CpuDevice host;
    const boost::shared_ptr<device::gpu::HipDevice> gpu = opened(host);
    integrate::Trails got;
    integrate::Trails want;
    std::ignore = rendered(*gpu, "compositing-lpe", {}, &got);
    std::ignore = rendered(host, "compositing-lpe", {}, &want);
    BOOST_REQUIRE(got.pixels.size() == want.pixels.size());
    for (std::size_t pixel = 0; pixel < want.pixels.size(); ++pixel) {
        BOOST_TEST(sameTrail(got.pixels[pixel], want.pixels[pixel]), "pixel " << pixel);
    }
}

// an adaptive render on the GPU stops the same pixels on every run, with the same bytes, and lies
// within kAllowed of the CPU's in every channel. Its stopped pixels record no Cryptomatte coverage
// from the pass they stop, so its layers match the CPU's
BOOST_AUTO_TEST_CASE(moya_hip_records_an_adaptive_render_stops_the_same_pixels_on_every_run_test) {
    device::CpuDevice host;
    const boost::shared_ptr<device::gpu::HipDevice> gpu = opened(host);
    const film::Snapshot first = rendered(*gpu, "compositing-crypto", adaptive);
    const film::Snapshot second = rendered(*gpu, "compositing-crypto", adaptive);
    const film::Snapshot reference = rendered(host, "compositing-crypto", adaptive);
    BOOST_TEST(first.samples == second.samples);
    BOOST_TEST(first.values == second.values);
    const auto [fewest, most] = std::ranges::minmax(first.samples);
    BOOST_TEST(fewest < most, "no pixel stopped before the others");
    BOOST_TEST(film::furthest(first, reference).sigmas < kAllowed);
    const std::string channels = channelsDiffer(first, reference);
    BOOST_TEST(channels.empty(), channels);
}

};  // namespace
};  // namespace v3d::moya::tracing::hip
