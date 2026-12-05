/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/log/Logger.h>
#include <moya/libmoya/colour/Config.h>

#include <cstdint>
#include <map>

#include <boost/shared_ptr.hpp>

#include "Making.h"
#include "Profiles.h"
#include "Textures.h"

namespace v3d::moya::light::internal {

/**
 * What Lights keeps from one update to the next: the textures and the profiles its lights read,
 * and each light of the scene as it was made, by its index.
 **/
struct Kept {
    Kept(const colour::Config & config, const boost::shared_ptr<log::Logger> & logger) : read(config, logger), shapes(logger) {
    }

    Textures read;
    Profiles shapes;
    std::map<std::uint32_t, Made> made{};
};

};  // namespace v3d::moya::light::internal
