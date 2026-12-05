/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <OpenImageDenoise/oidn.hpp>

namespace v3d::moya::denoise::internal {

/** OIDN's device, behind denoise::Denoiser. **/
struct Device {
    oidn::DeviceRef device;

    /**
     * Whether OIDN reads host copies of pictures that the film's device holds in memory OIDN's
     * device cannot read: OIDN's CPU device standing in for a GPU's.
     **/
    bool copied { false };
};

};  // namespace v3d::moya::denoise::internal
