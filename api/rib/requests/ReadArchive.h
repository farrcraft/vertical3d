/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <string>

namespace v3d::rib::requests {

/**
 * RiReadArchive: the name of a RIB file to read in place of the request.
 **/
struct ReadArchive {
    std::string name;    /**< the file, as the request gives it **/
    std::string source;  /**< what the RIB that holds the request was read as, or empty for a stream of no name **/
};

};  // namespace v3d::rib::requests
