/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/device/Buffer.h>

#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::moya::denoise::internal {

/**
 * A picture of three floats a pixel where OIDN's device reads it: in a buffer of the film's device,
 * or in a host copy of one.
 **/
struct Picture {
    boost::shared_ptr<device::Buffer> buffer;
    std::vector<float> copy;

    /** Where OIDN reads and writes it. **/
    float * data() {
        return copy.empty() ? static_cast<float *>(buffer->address()) : copy.data();
    }
};

};  // namespace v3d::moya::denoise::internal
