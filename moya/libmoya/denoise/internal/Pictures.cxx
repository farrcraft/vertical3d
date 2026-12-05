/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/denoise/internal/Pictures.h>

#include <moya/libmoya/denoise/internal/Picture.h>
#include <moya/libmoya/device/Buffer.h>
#include <moya/libmoya/device/Device.h>
#include <moya/libmoya/device/Work.h>
#include <moya/libmoya/film/Film.h>
#include <moya/libmoya/kernel/film/Pixels.h>
#include <moya/libmoya/kernel/film/Resolve.h>

#include <cstddef>
#include <cstdint>
#include <vector>

namespace v3d::moya::denoise::internal {

Pictures::Pictures(device::Device & device, device::Work & work, const film::Film & film, bool copied) :
    device_(device), work_(work), film_(film), copied_(copied),
    count_(static_cast<std::size_t>(film.resolution().x) * film.resolution().y * kernel::film::kResolvedFloats) {
}

Picture Pictures::resolved(std::uint32_t offset, bool mean) {
    Picture out { .buffer = device_.allocate(count_ * sizeof(float)), .copy = {} };
    film_.read([&](const kernel::film::Pixels & pixels) {
        work_.resolve(film_.resolution(), kernel::film::Resolving { .film = pixels, .offset = offset, .mean = mean, .to = device::view<float>(*out.buffer) });
    });
    if (copied_) {
        out.copy.resize(count_);
        device_.download(*out.buffer, out.copy.data(), count_ * sizeof(float));
        out.buffer.reset();
    }
    return out;
}

Picture Pictures::blank() {
    if (copied_) {
        return Picture { .buffer = nullptr, .copy = std::vector<float>(count_, 0.0F) };
    }
    return Picture { .buffer = device_.allocate(count_ * sizeof(float)), .copy = {} };
}

std::vector<float> Pictures::taken(const Picture & picture) {
    if (!picture.copy.empty()) {
        return picture.copy;
    }
    std::vector<float> out(count_);
    device_.download(*picture.buffer, out.data(), count_ * sizeof(float));
    return out;
}

};  // namespace v3d::moya::denoise::internal
