/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/colour/Config.h>
#include <moya/libmoya/colour/Transform.h>

#include <map>
#include <string>
#include <vector>

namespace v3d::moya::colour {

/**
 * The conversions into ACEScg from the spaces a scene's colours name, each made once. A colour in
 * a space the configuration lacks is read in the working space, and a note says why, once for
 * each such space. The configuration outlives it.
 **/
class Inputs final {
 public:
    explicit Inputs(const Config & config);

    /** The conversion from a space, or from the working space when the configuration lacks it. **/
    const Transform & from(const std::string & space);

    /** Why each space the configuration lacks was read in the working space, in the order met. **/
    const std::vector<std::string> & notes() const {
        return notes_;
    }

 private:
    const Config & config_;
    std::map<std::string, Transform> made_;
    std::vector<std::string> notes_;
};

};  // namespace v3d::moya::colour
