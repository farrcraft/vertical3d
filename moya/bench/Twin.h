/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/scene/Scene.h>

#include <cstdint>

#include <boost/shared_ptr.hpp>

namespace v3d::moya::bench {

/**
 * A scene of the table of sampling and its twin, which differs only in how it samples: the
 * scene's name in the table, and each one's name for how it samples. It makes either at side by
 * side pixels, the samples a pixel, and the frame its numbers are drawn from.
 **/
struct Twin {
    const char * name;
    const char * off;
    const char * on;
    boost::shared_ptr<scene::Scene> (*make)(bool on, std::uint32_t side, std::uint32_t samples, std::int32_t frame);
};

};  // namespace v3d::moya::bench
