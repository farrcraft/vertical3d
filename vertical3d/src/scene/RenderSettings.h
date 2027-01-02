/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>
#include <optional>
#include <string_view>

#include <glm/vec2.hpp>

namespace v3d::editor::scene {

/**
 * How a document's pictures are rendered: their size, how many samples each pixel takes along
 * each axis, and the device that renders them.
 **/
struct RenderSettings final {
    /**
     * The device that renders: the CPU, or whichever GPU the machine has. A render asked of a GPU
     * on a machine with none renders on the CPU.
     **/
    enum class Device : std::uint8_t { Cpu, Gpu };

    static constexpr unsigned int DEFAULT_WIDTH = 640;
    static constexpr unsigned int DEFAULT_HEIGHT = 480;
    /** The longest side the editor renders, a quarter of the longest moya takes. **/
    static constexpr unsigned int LARGEST_SIDE = 16384;
    /** The most samples along each axis of a pixel. **/
    static constexpr unsigned int MOST_SAMPLES = 16;

    glm::uvec2 size{ DEFAULT_WIDTH, DEFAULT_HEIGHT };
    /** Along each axis. The default gives a pixel the 16 samples that denoising needs. **/
    unsigned int samples = 4;
    Device device = Device::Cpu;

    /**
     * @return whether both sides are between 1 and LARGEST_SIDE, and the samples between 1
     *         and MOST_SAMPLES
     **/
    bool valid() const noexcept {
        return size.x >= 1 && size.y >= 1 && size.x <= LARGEST_SIDE && size.y <= LARGEST_SIDE &&
            samples >= 1 && samples <= MOST_SAMPLES;
    }

    bool operator==(const RenderSettings& other) const = default;
};

/**
 * The name of a device, as a document stores it and a RIB export names it: `cpu` or `gpu`.
 **/
constexpr std::string_view deviceName(RenderSettings::Device device) noexcept {
    return device == RenderSettings::Device::Gpu ? "gpu" : "cpu";
}

/**
 * The device a name gives, or nothing for a name that is neither `cpu` nor `gpu`.
 **/
constexpr std::optional<RenderSettings::Device> deviceNamed(std::string_view name) noexcept {
    if (name == "cpu") {
        return RenderSettings::Device::Cpu;
    }
    if (name == "gpu") {
        return RenderSettings::Device::Gpu;
    }
    return std::nullopt;
}

};  // namespace v3d::editor::scene
