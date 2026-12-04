/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <boost/filesystem/path.hpp>

namespace v3d::moya::device::gpu {

/**
 * Code loaded onto a GPU. Only the back end's library reads one: libmoya holds it by reference and
 * passes it back to a launch.
 **/
class Code {
 public:
    /** The vendor's handle of the loaded code, such as HIP's hipModule_t. **/
    void * module { nullptr };

    /** The file it was loaded from. **/
    boost::filesystem::path path;
};

};  // namespace v3d::moya::device::gpu
