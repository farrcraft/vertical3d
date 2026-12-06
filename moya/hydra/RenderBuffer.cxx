/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "RenderBuffer.h"

#include <api/type/Checked.h>
#include <moya/libmoya/colour/Transform.h>
#include <moya/libmoya/film/Snapshot.h>
#include <moya/libmoya/integrate/Picture.h>
#include <moya/libmoya/output/Png.h>
#include <pxr/base/gf/half.h>
#include <pxr/base/gf/vec3i.h>
#include <pxr/imaging/hd/types.h>
#include <pxr/usd/sdf/path.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <mutex>
#include <vector>

#include <glm/vec2.hpp>

namespace v3d::moya::hydra {

namespace {

/** The largest value of an 8-bit component. **/
constexpr std::uint32_t kByte = 255;

/** A float as a component of a format: a float, a half, or a byte from 0 to 1 as 0 to 255. **/
void store(std::uint8_t * to, PXR_NS::HdFormat component, float value) {
    switch (component) {
        case PXR_NS::HdFormatFloat32:
            std::memcpy(to, &value, sizeof(float));
            return;
        case PXR_NS::HdFormatFloat16: {
            const PXR_NS::GfHalf half(value);
            std::memcpy(to, &half, sizeof(half));
            return;
        }
        case PXR_NS::HdFormatUNorm8: {
            // rounded to the nearest byte, and a value that is not a number is written as zero
            const float scaled = (std::clamp(value, 0.0F, 1.0F) * static_cast<float>(kByte)) + 0.5F;
            const std::uint32_t byte = v3d::type::toCount(scaled, kByte + 1U).value_or(0U);
            *to = static_cast<std::uint8_t>(std::min(byte, kByte));
            return;
        }
        default:
            return;
    }
}

};  // namespace

RenderBuffer::RenderBuffer(const PXR_NS::SdfPath & id) : PXR_NS::HdRenderBuffer(id) {
}

RenderBuffer::~RenderBuffer() = default;

bool RenderBuffer::Allocate(const PXR_NS::GfVec3i & dimensions, PXR_NS::HdFormat format, bool /*multiSampled*/) {
    const std::scoped_lock lock(mutex_);
    data_.clear();
    width_ = 0;
    height_ = 0;
    format_ = PXR_NS::HdFormatInvalid;
    if (dimensions[0] <= 0 || dimensions[1] <= 0 || dimensions[2] != 1 || format == PXR_NS::HdFormatInvalid) {
        return false;
    }
    const std::size_t size = PXR_NS::HdDataSizeOfFormat(format);
    if (size == 0) {
        return false;
    }
    width_ = static_cast<std::uint32_t>(dimensions[0]);
    height_ = static_cast<std::uint32_t>(dimensions[1]);
    format_ = format;
    data_.assign(static_cast<std::size_t>(width_) * height_ * size, 0);
    converged_.store(false);
    return true;
}

unsigned int RenderBuffer::GetWidth() const {
    return width_;
}

unsigned int RenderBuffer::GetHeight() const {
    return height_;
}

unsigned int RenderBuffer::GetDepth() const {
    return 1;
}

PXR_NS::HdFormat RenderBuffer::GetFormat() const {
    return format_;
}

bool RenderBuffer::IsMultiSampled() const {
    return false;
}

void * RenderBuffer::Map() {
    mutex_.lock();
    mapped_++;
    return data_.data();
}

void RenderBuffer::Unmap() {
    mapped_--;
    mutex_.unlock();
}

bool RenderBuffer::IsMapped() const {
    return mapped_.load() > 0;
}

void RenderBuffer::Resolve() {
}

bool RenderBuffer::IsConverged() const {
    return converged_.load();
}

void RenderBuffer::converge(bool converged) {
    converged_.store(converged);
}

void RenderBuffer::_Deallocate() {
    const std::scoped_lock lock(mutex_);
    data_.clear();
    data_.shrink_to_fit();
    width_ = 0;
    height_ = 0;
    format_ = PXR_NS::HdFormatInvalid;
}

std::size_t RenderBuffer::componentSize() const {
    switch (PXR_NS::HdGetComponentFormat(format_)) {
        case PXR_NS::HdFormatFloat32:
            return sizeof(float);
        case PXR_NS::HdFormatFloat16:
            return sizeof(PXR_NS::GfHalf);
        case PXR_NS::HdFormatUNorm8:
            return 1;
        default:
            return 0;
    }
}

std::size_t RenderBuffer::at(const glm::uvec2 & pixel) const {
    const std::size_t row = static_cast<std::size_t>(height_) - 1U - pixel.y;
    return ((row * width_) + pixel.x) * PXR_NS::HdDataSizeOfFormat(format_);
}

void RenderBuffer::beauty(const film::Snapshot & snapshot, const colour::Transform & display) {
    const std::scoped_lock lock(mutex_);
    const std::size_t size = componentSize();
    if (size == 0 || data_.empty()) {
        return;
    }
    const PXR_NS::HdFormat component = PXR_NS::HdGetComponentFormat(format_);
    const std::size_t components = std::min<std::size_t>(PXR_NS::HdGetComponentCount(format_), 4U);
    const std::uint32_t width = std::min(width_, snapshot.resolution.x);
    const std::uint32_t height = std::min(height_, snapshot.resolution.y);
    // an 8-bit buffer shows the beauty as a display does, and keeps the film's alpha
    std::vector<std::uint8_t> shown;
    if (component == PXR_NS::HdFormatUNorm8) {
        shown = output::displayed(snapshot, display);
    }
    for (std::uint32_t y = 0; y < height; y++) {
        for (std::uint32_t x = 0; x < width; x++) {
            std::uint8_t * pixel = data_.data() + at(glm::uvec2 { x, y });
            const std::size_t source = (static_cast<std::size_t>(y) * snapshot.resolution.x) + x;
            for (std::size_t channel = 0; channel < components; channel++) {
                if (component == PXR_NS::HdFormatUNorm8 && channel < 3U) {
                    pixel[channel] = shown[(source * 3U) + channel];
                } else {
                    store(pixel + (channel * size), component, snapshot.values[(source * snapshot.stride) + channel]);
                }
            }
        }
    }
}

void RenderBuffer::coarse(const integrate::Picture & picture) {
    const std::scoped_lock lock(mutex_);
    if (PXR_NS::HdGetComponentFormat(format_) != PXR_NS::HdFormatUNorm8 || data_.empty()) {
        return;
    }
    const std::size_t components = std::min<std::size_t>(PXR_NS::HdGetComponentCount(format_), 4U);
    const std::uint32_t width = std::min(width_, picture.resolution.x);
    const std::uint32_t height = std::min(height_, picture.resolution.y);
    for (std::uint32_t y = 0; y < height; y++) {
        for (std::uint32_t x = 0; x < width; x++) {
            std::uint8_t * pixel = data_.data() + at(glm::uvec2 { x, y });
            const std::size_t source = (static_cast<std::size_t>(y) * picture.resolution.x) + x;
            for (std::size_t channel = 0; channel < std::min<std::size_t>(components, 3U); channel++) {
                pixel[channel] = picture.rgb[(source * 3U) + channel];
            }
        }
    }
}

};  // namespace v3d::moya::hydra
