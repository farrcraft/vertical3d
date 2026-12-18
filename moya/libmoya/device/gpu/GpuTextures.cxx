/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/device/gpu/GpuTextures.h>

#include <moya/libmoya/device/Buffer.h>
#include <moya/libmoya/device/Device.h>
#include <moya/libmoya/device/gpu/GpuDevice.h>
#include <moya/libmoya/device/gpu/stages/Textures.h>
#include <moya/libmoya/kernel/texture/Pages.h>
#include <moya/libmoya/kernel/texture/Texture.h>
#include <moya/libmoya/texture/Cache.h>
#include <moya/libmoya/texture/Textures.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <numeric>
#include <stdexcept>
#include <vector>

#include <glm/vec4.hpp>

namespace v3d::moya::device::gpu {

namespace {

/** The bytes one page takes in the pool. **/
constexpr std::size_t kPageBytes = std::size_t { kernel::texture::kPageTexels } * sizeof(glm::vec4);

/** The bits of a word of requests. **/
constexpr std::uint32_t kWordBits = 32;

/** How many pages a side of a level takes. **/
std::uint32_t pagesAlong(std::uint32_t texels) {
    return (texels + kernel::texture::kPageSide - 1U) / kernel::texture::kPageSide;
}

};  // namespace

GpuTextures::GpuTextures(GpuDevice & device, const texture::Textures & textures) :
    device_(device), textures_(textures), sizes_(textures.cache().textures()) {
    std::vector<std::uint32_t> levels;
    std::vector<std::uint32_t> firsts;
    for (std::uint32_t texture = 0; texture < sizes_.size(); ++texture) {
        const kernel::texture::Texture & size = sizes_[texture];
        levels.push_back(static_cast<std::uint32_t>(firsts.size()));
        for (std::uint32_t level = 0; level < size.levels; ++level) {
            firsts.push_back(static_cast<std::uint32_t>(places_.size()));
            const std::uint32_t across = pagesAlong(size.widthAt(level));
            const std::uint32_t down = pagesAlong(size.heightAt(level));
            for (std::uint32_t row = 0; row < down; ++row) {
                for (std::uint32_t column = 0; column < across; ++column) {
                    places_.push_back(Place { .texture = texture, .level = level, .column = column, .row = row });
                }
            }
        }
    }
    pages_.assign(places_.size(), kernel::texture::kNotHeld);

    const std::size_t free = device.available();
    if (!places_.empty() && free < kPageBytes) {
        throw std::runtime_error("the GPU has no room for a page of textures");
    }
    const std::size_t room = std::max<std::size_t>(std::min(textures.options().memory, free) / kPageBytes, 1U);
    held_.assign(std::min(room, places_.size()), kernel::texture::kNotHeld);

    levelBuffer_ = uploaded(device, levels);
    firstBuffer_ = uploaded(device, firsts);
    pageBuffer_ = uploaded(device, pages_);
    poolBuffer_ = device.allocate(held_.size() * kPageBytes);
    requestBuffer_ = uploaded(device, std::vector<std::uint32_t>((places_.size() + kWordBits - 1U) / kWordBits, 0U));
    readBuffer_ = uploaded(device, std::vector<std::uint32_t>(held_.size(), 0U));
}

stages::Textures GpuTextures::view() const {
    return stages::Textures { kernel::texture::Pages { .catalog = textures_.catalog(),
        .levels = device::view<std::uint32_t>(*levelBuffer_),
        .firsts = device::view<std::uint32_t>(*firstBuffer_),
        .pages = device::view<std::uint32_t>(*pageBuffer_),
        .pool = device::view<glm::vec4>(*poolBuffer_),
        .requested = device::view<std::uint32_t>(*requestBuffer_),
        .read = device::view<std::uint32_t>(*readBuffer_),
        .run = run_,
        .missed = nullptr } };
}

GpuTextures::Loaded GpuTextures::load() {
    std::vector<std::uint32_t> requested(requestBuffer_->bytes() / sizeof(std::uint32_t));
    device_.download(*requestBuffer_, requested.data(), requestBuffer_->bytes());
    std::vector<std::uint32_t> wanted;
    for (std::uint32_t page = 0; page < places_.size(); ++page) {
        if ((requested[page / kWordBits] & (1U << (page % kWordBits))) != 0U && pages_[page] == kernel::texture::kNotHeld) {
            wanted.push_back(page);
        }
    }
    ++run_;
    if (wanted.empty()) {
        return {};
    }

    // free slots first, then the slots read longest ago
    std::vector<std::uint32_t> read(held_.size());
    device_.download(*readBuffer_, read.data(), readBuffer_->bytes());
    std::vector<std::uint32_t> order(held_.size());
    std::iota(order.begin(), order.end(), 0U);
    const auto age = [&](std::uint32_t slot) { return held_[slot] == kernel::texture::kNotHeld ? std::uint64_t { 0 } : std::uint64_t { read[slot] } + 1U; };
    std::ranges::stable_sort(order, [&](std::uint32_t one, std::uint32_t other) { return age(one) < age(other); });

    Loaded out;
    for (const std::uint32_t page : wanted) {
        if (out.pages == order.size()) {
            ++out.left;
            continue;
        }
        const std::uint32_t slot = order[out.pages];
        if (held_[slot] != kernel::texture::kNotHeld) {
            pages_[held_[slot]] = kernel::texture::kNotHeld;
        }
        held_[slot] = page;
        pages_[page] = slot;
        fill(places_[page], slot);
        ++out.pages;
    }
    device_.upload(*pageBuffer_, pages_.data(), pages_.size() * sizeof(std::uint32_t));
    std::ranges::fill(requested, 0U);
    device_.upload(*requestBuffer_, requested.data(), requested.size() * sizeof(std::uint32_t));
    return out;
}

void GpuTextures::fill(const Place & place, std::uint32_t slot) {
    const kernel::texture::Texture & size = sizes_[place.texture];
    const std::uint32_t left = place.column * kernel::texture::kPageSide;
    const std::uint32_t top = place.row * kernel::texture::kPageSide;
    const std::uint32_t width = std::min(kernel::texture::kPageSide, size.widthAt(place.level) - left);
    const std::uint32_t height = std::min(kernel::texture::kPageSide, size.heightAt(place.level) - top);
    std::vector<glm::vec4> texels(kernel::texture::kPageTexels, glm::vec4 { 0.0F });
    float out[4] {};  // NOLINT(cppcoreguidelines-avoid-c-arrays) - the cache writes a texel's four channels
    for (std::uint32_t row = 0; row < height; ++row) {
        for (std::uint32_t column = 0; column < width; ++column) {
            texture::Cache::fetch(&textures_.reader(), place.texture, place.level, left + column, top + row, out);
            texels[(row * kernel::texture::kPageSide) + column] = glm::vec4 { out[0], out[1], out[2], out[3] };
        }
    }
    device_.upload(*poolBuffer_, slot * kPageBytes, texels.data(), kPageBytes);
}

};  // namespace v3d::moya::device::gpu
