/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/log/Logger.h>
#include <moya/libmoya/channel/Channel.h>
#include <moya/libmoya/denoise/Denoiser.h>
#include <moya/libmoya/device/Buffer.h>
#include <moya/libmoya/device/Device.h>
#include <moya/libmoya/device/Work.h>
#include <moya/libmoya/film/Channel.h>
#include <moya/libmoya/film/Film.h>
#include <moya/libmoya/film/Snapshot.h>
#include <moya/libmoya/film/State.h>
#include <moya/libmoya/kernel/film/Combine.h>
#include <moya/libmoya/kernel/film/Pixels.h>
#include <moya/libmoya/kernel/film/Resolve.h>
#include <moya/tests/support/Heard.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>

#include <glm/vec2.hpp>

#include "Denoising.h"

namespace v3d::moya::tracing::cases::denoising {
namespace {

namespace film = v3d::moya::film;
namespace kfilm = v3d::moya::kernel::film;

/** The film's side, in pixels. **/
constexpr std::uint32_t kSide = 64;

/** The film's channels: two guides, a summed channel and a closest one. **/
std::vector<film::Channel> filmChannels() {
    return { film::Channel { .name = "albedo", .components = 3, .combine = kfilm::Combine::Mean },
        film::Channel { .name = "normal", .components = 3, .combine = kfilm::Combine::Mean },
        film::Channel { .name = "glow", .components = 3, .combine = kfilm::Combine::Sum },
        film::Channel { .name = "near", .components = 3, .combine = kfilm::Combine::Closest } };
}

/** The scene's channels the denoiser reads its guides from. **/
std::vector<channel::Channel> outputs() {
    const std::vector<film::Channel> made = filmChannels();
    return { channel::Channel { .film = made[0], .source = channel::Source::Raw, .sourceName = "albedo", .ranks = 0, .denoised = false },
        channel::Channel { .film = made[1], .source = channel::Source::Raw, .sourceName = "denoisingNormal", .ranks = 0, .denoised = false } };
}

/** A float drawn from a seed, which it moves on, from 0 to 1, the same on every run. **/
float drawn(std::uint32_t & seed) {
    seed = (seed * 1664525U) + 1013904223U;
    return static_cast<float>(seed >> 8U) / static_cast<float>(1U << 24U);
}

/**
 * A film on the device, filled with the same sums on every device. Every 23rd pixel no sample
 * reached, and every other holds a weight from one to five.
 **/
boost::shared_ptr<film::Film> filled(device::Device & device) {
    boost::shared_ptr<film::Film> out = boost::make_shared<film::Film>(device, glm::uvec2 { kSide, kSide }, filmChannels());
    film::State state = out->state();
    const std::uint32_t albedo = out->offset("albedo");
    const std::uint32_t normal = out->offset("normal");
    const std::uint32_t glow = out->offset("glow");
    const std::uint32_t near = out->offset("near");
    std::uint32_t seed = 7;
    for (std::uint32_t pixel = 0; pixel < kSide * kSide; ++pixel) {
        float * const sums = &state.sums[static_cast<std::size_t>(pixel) * state.stored];
        if (pixel % 23U == 0U) {
            continue;
        }
        const float weight = 1.0F + static_cast<float>(pixel % 5U);
        const float across = static_cast<float>(pixel % kSide) / static_cast<float>(kSide);
        const bool left = pixel % kSide < kSide / 2U;
        for (std::uint32_t i = 0; i < 3; ++i) {
            sums[i] = weight * (across + (0.5F * (drawn(seed) - 0.5F)));
            sums[albedo + i] = weight * (left == (i == 0U) ? 0.8F : 0.2F);
            sums[normal + i] = weight * (i == 2U ? 1.0F : 0.0F);
            sums[glow + i] = drawn(seed);
            sums[near + i] = drawn(seed);
        }
        sums[3] = weight;
        sums[near + 3] = drawn(seed);
        sums[state.stored - kfilm::kTailFloats + kfilm::kHalfFloats] = 4.0F;
        sums[state.stored - 1U] = weight;
    }
    out->restore(state);
    return out;
}

/** A picture resolved by the device's work, in host memory. **/
std::vector<float> resolved(device::Device & device, device::Work & work, const film::Film & made, std::uint32_t offset, bool mean) {
    const std::size_t floats = static_cast<std::size_t>(kSide) * kSide * kfilm::kResolvedFloats;
    const boost::shared_ptr<device::Buffer> buffer = device.allocate(floats * sizeof(float));
    made.read([&](const kfilm::Pixels & pixels) {
        work.resolve(made.resolution(), kfilm::Resolving { .film = pixels, .offset = offset, .mean = mean, .to = device::view<float>(*buffer) });
    });
    std::vector<float> out(floats);
    device.download(*buffer, out.data(), floats * sizeof(float));
    return out;
}

/** A snapshot's three floats from an offset of each pixel, packed. **/
std::vector<float> pictureAt(const film::Snapshot & snapshot, std::uint32_t offset) {
    std::vector<float> out;
    for (std::size_t pixel = 0; pixel < static_cast<std::size_t>(kSide) * kSide; ++pixel) {
        for (std::uint32_t i = 0; i < kfilm::kResolvedFloats; ++i) {
            out.push_back(snapshot.values[(pixel * snapshot.stride) + offset + i]);
        }
    }
    return out;
}

/** The film's beauty denoised by a denoiser of its own on the device. **/
std::vector<float> denoised(device::Device & device, const film::Film & made, const boost::shared_ptr<log::Logger> & logger) {
    denoise::Denoiser denoiser(device, device.work(), logger);
    return denoiser.beauty(made.snapshot(), made, outputs(), false);
}

/** Whether two pictures hold the same bytes. **/
bool same(const std::vector<float> & left, const std::vector<float> & right) {
    return left.size() == right.size() && std::memcmp(left.data(), right.data(), left.size() * sizeof(float)) == 0;
}

};  // namespace

void resolvedAsASnapshotReads(device::Device & device) {
    const boost::shared_ptr<film::Film> made = filled(device);
    const boost::shared_ptr<device::Work> work = device.work();
    const film::Snapshot snapshot = made->snapshot();
    BOOST_TEST(same(resolved(device, *work, *made, 0, true), pictureAt(snapshot, 0)));
    for (const film::Channel & channel : filmChannels()) {
        const std::uint32_t offset = made->offset(channel.name);
        BOOST_TEST_INFO("channel " << channel.name);
        BOOST_TEST(same(resolved(device, *work, *made, offset, channel.combine == kfilm::Combine::Mean), pictureAt(snapshot, offset)));
    }
}

void denoisedTwiceIsTheSame(device::Device & device, bool copied) {
    const boost::shared_ptr<log::Logger> logger = boost::make_shared<log::Logger>();
    const handling::Heard heard(logger->get());
    const boost::shared_ptr<film::Film> made = filled(device);
    const std::vector<float> first = denoised(device, *made, logger);
    const std::vector<float> second = denoised(device, *made, logger);
    BOOST_TEST(same(first, second));
    BOOST_TEST(!same(first, pictureAt(made->snapshot(), 0)));
    BOOST_TEST(heard.said("OIDN") == copied);
}

void nearTheCpu(device::Device & device, device::Device & cpu) {
    const boost::shared_ptr<log::Logger> logger = boost::make_shared<log::Logger>();
    const std::vector<float> on = denoised(device, *filled(device), logger);
    const std::vector<float> host = denoised(cpu, *filled(cpu), logger);
    BOOST_TEST_REQUIRE(on.size() == host.size());
    double squared = 0.0;
    double sum = 0.0;
    for (std::size_t i = 0; i < host.size(); ++i) {
        const double apart = static_cast<double>(on[i]) - static_cast<double>(host[i]);
        squared += apart * apart;
        sum += host[i];
    }
    const double count = static_cast<double>(host.size());
    const double rms = std::sqrt(squared / count);
    const double mean = sum / count;
    BOOST_TEST_MESSAGE("the device's denoised beauty is " << rms << " from the CPU's, whose mean is " << mean);
    BOOST_TEST(rms <= 0.01 * mean);
}

};  // namespace v3d::moya::tracing::cases::denoising
