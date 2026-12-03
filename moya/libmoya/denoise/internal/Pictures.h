/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/denoise/internal/Picture.h>
#include <moya/libmoya/device/Device.h>
#include <moya/libmoya/device/Work.h>
#include <moya/libmoya/film/Film.h>

#include <cstddef>
#include <cstdint>
#include <vector>

namespace v3d::moya::denoise::internal {

/**
 * The pictures of one film, resolved where OIDN's device reads them: in the memory of the film's
 * device, or in host copies when OIDN's device reads the host's. The device, its work and the film
 * outlive it.
 **/
class Pictures {
 public:
    /**
     * @param copied whether OIDN reads host copies of the pictures
     **/
    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the device, then its work
    Pictures(device::Device & device, device::Work & work, const film::Film & film, bool copied);

    /** A picture of the film, resolved from the floats at an offset of each pixel. **/
    Picture resolved(std::uint32_t offset, bool mean);

    /** A picture for a filter to write. **/
    Picture blank();

    /** A picture's floats in host memory. **/
    std::vector<float> taken(const Picture & picture);

 private:
    device::Device & device_;
    device::Work & work_;
    const film::Film & film_;
    bool copied_;

    /** The floats of each picture. **/
    std::size_t count_;
};

};  // namespace v3d::moya::denoise::internal
