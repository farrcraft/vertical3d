/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <boost/filesystem/path.hpp>

namespace v3d::moya::device::hip {

/**
 * A code object loaded onto a GPU. Only the HIP library reads one: libmoya holds it by reference
 * and passes it back to a launch.
 **/
class Code {
 public:
    /** The runtime's module, as HIP's hipModule_t. **/
    void * module { nullptr };

    /** The file it was loaded from. **/
    boost::filesystem::path path;
};

};  // namespace v3d::moya::device::hip
