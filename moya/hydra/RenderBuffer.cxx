/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "RenderBuffer.h"

#include <api/colour/Transform.h>
#include <api/type/Checked.h>
#include <moya/libmoya/film/Channel.h>
#include <moya/libmoya/film/Snapshot.h>
#include <moya/libmoya/integrate/Picture.h>
#include <moya/libmoya/output/Png.h>
#include <pxr/base/gf/half.h>
#include <pxr/base/gf/vec3i.h>
#include <pxr/imaging/hd/types.h>
#include <pxr/usd/sdf/path.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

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
        case PXR_NS::HdFormatInt32: {
            // an ID is a whole number, and a value that is no integer is written as -1
            const v3d::type::Range<std::int32_t> range { .minimum = std::numeric_limits<std::int32_t>::lowest(), .maximum = std::numeric_limits<std::int32_t>::max() };
            const std::int32_t whole = v3d::type::toInteger(std::round(value), range).value_or(-1);
            std::memcpy(to, &whole, sizeof(whole));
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

/**
 * A component of a beauty pixel. An 8-bit buffer takes its colour from the display's bytes
 * in shown, and keeps what it holds when shown is null; any other component is the pixel's.
 **/
void place(std::uint8_t * to, PXR_NS::HdFormat component, std::size_t channel, const glm::vec4 & pixel, const std::uint8_t * shown) {
    if (component != PXR_NS::HdFormatUNorm8 || channel >= 3U) {
        store(to, component, pixel[static_cast<glm::length_t>(channel)]);
    } else if (shown != nullptr) {
        *to = shown[channel];
    }
}

};  // namespace

float RenderBuffer::Clip::operator()(float depth) const {
    if (!std::isfinite(depth) || yon <= hither) {
        return 1.0F;
    }
    // OpenGL's projection gives a depth from -1 at the near plane to 1 at the far one
    const float span = yon - hither;
    const float ndc = perspective ? ((yon + hither) / span) - ((2.0F * yon * hither) / (span * depth)) : ((2.0F * depth) - yon - hither) / span;
    return std::clamp((0.5F * ndc) + 0.5F, 0.0F, 1.0F);
}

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
        case PXR_NS::HdFormatInt32:
            return sizeof(std::int32_t);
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

void RenderBuffer::beauty(const film::Snapshot & snapshot, const v3d::colour::Transform & display, const v3d::colour::Transform * linear, bool colour) {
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
    if (component == PXR_NS::HdFormatUNorm8 && colour) {
        shown = output::displayed(snapshot, display);
    }
    for (std::uint32_t y = 0; y < height; y++) {
        for (std::uint32_t x = 0; x < width; x++) {
            std::uint8_t * pixel = data_.data() + at(glm::uvec2 { x, y });
            const std::size_t source = (static_cast<std::size_t>(y) * snapshot.resolution.x) + x;
            const float * values = snapshot.values.data() + (source * snapshot.stride);
            glm::vec3 rgb { values[0], values[1], values[2] };
            if (linear != nullptr) {
                rgb = linear->apply(rgb);
            }
            const glm::vec4 converted { rgb, components > 3U ? values[3] : 0.0F };
            const std::uint8_t * display8 = shown.empty() ? nullptr : shown.data() + (source * 3U);
            for (std::size_t channel = 0; channel < components; channel++) {
                place(pixel + (channel * size), component, channel, converted, display8);
            }
        }
    }
}

void RenderBuffer::channel(const film::Snapshot & snapshot, const std::string & name, const std::optional<Clip> & clip) {
    const auto held = std::ranges::find_if(snapshot.channels, [&name](const film::Channel & channel) { return channel.name == name; });
    if (held == snapshot.channels.end()) {
        return;
    }
    const std::uint32_t offset = snapshot.offsets[static_cast<std::size_t>(held - snapshot.channels.begin())];
    const std::scoped_lock lock(mutex_);
    const std::size_t size = componentSize();
    const PXR_NS::HdFormat component = PXR_NS::HdGetComponentFormat(format_);
    if (size == 0 || data_.empty() || component == PXR_NS::HdFormatUNorm8) {
        return;
    }
    const std::size_t components = std::min<std::size_t>(PXR_NS::HdGetComponentCount(format_), 4U);
    const std::uint32_t width = std::min(width_, snapshot.resolution.x);
    const std::uint32_t height = std::min(height_, snapshot.resolution.y);
    for (std::uint32_t y = 0; y < height; y++) {
        for (std::uint32_t x = 0; x < width; x++) {
            std::uint8_t * pixel = data_.data() + at(glm::uvec2 { x, y });
            const std::size_t source = ((static_cast<std::size_t>(y) * snapshot.resolution.x) + x) * snapshot.stride;
            for (std::size_t each = 0; each < components; each++) {
                float value = each < held->components ? snapshot.values[source + offset + each] : 0.0F;
                if (clip) {
                    value = (*clip)(value);
                }
                store(pixel + (each * size), component, value);
            }
        }
    }
}

void RenderBuffer::coarse(const integrate::Picture & picture) {
    showColour(picture.rgb, picture.resolution);
}

void RenderBuffer::denoised(const integrate::Picture & picture) {
    showColour(picture.denoised, picture.resolution);
}

void RenderBuffer::showColour(const std::vector<std::uint8_t> & rgb, const glm::uvec2 & resolution) {
    const std::scoped_lock lock(mutex_);
    if (PXR_NS::HdGetComponentFormat(format_) != PXR_NS::HdFormatUNorm8 || data_.empty() || rgb.size() < static_cast<std::size_t>(resolution.x) * resolution.y * 3U) {
        return;
    }
    const std::size_t components = std::min<std::size_t>(PXR_NS::HdGetComponentCount(format_), 4U);
    const std::uint32_t width = std::min(width_, resolution.x);
    const std::uint32_t height = std::min(height_, resolution.y);
    for (std::uint32_t y = 0; y < height; y++) {
        for (std::uint32_t x = 0; x < width; x++) {
            std::uint8_t * pixel = data_.data() + at(glm::uvec2 { x, y });
            const std::size_t source = (static_cast<std::size_t>(y) * resolution.x) + x;
            for (std::size_t channel = 0; channel < std::min<std::size_t>(components, 3U); channel++) {
                pixel[channel] = rgb[(source * 3U) + channel];
            }
        }
    }
}

};  // namespace v3d::moya::hydra
