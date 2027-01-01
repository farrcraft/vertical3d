/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <string>

namespace v3d::trial {

/** A library to open: a compiled .metallib, or a .metal text that the device compiles itself. **/
struct Source {
    std::string path;
    /** The language of a text, such as 4.0. **/
    std::string language;
    /** Whether a text is compiled with the maths that may reorder and approximate. **/
    bool fast { false };
};

};  // namespace v3d::trial
