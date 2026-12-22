/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <OpenColorIO/OpenColorIO.h>

#include <utility>

namespace v3d::colour::internal {

/** An OpenColorIO configuration, behind colour::Config. **/
class Configuration final {
 public:
    /**
     * @param builtIn whether the configuration is one of OpenColorIO's own, not one from a file
     **/
    Configuration(OCIO_NAMESPACE::ConstConfigRcPtr config, bool builtIn) : config_(std::move(config)), builtIn_(builtIn) {
    }

    const OCIO_NAMESPACE::ConstConfigRcPtr & get() const {
        return config_;
    }

    bool builtIn() const noexcept {
        return builtIn_;
    }

 private:
    OCIO_NAMESPACE::ConstConfigRcPtr config_;
    bool builtIn_;
};

};  // namespace v3d::colour::internal
