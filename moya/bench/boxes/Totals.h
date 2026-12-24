/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vector>

namespace v3d::moya::bench::boxes {

/** What the libraries' traces of every set of rays come to. **/
struct Totals {
    /** The sum over the sets of the logarithm of each library's rate against the first's. **/
    std::vector<double> logs;
    int sets { 0 };
    bool agreed { true };
};

};  // namespace v3d::moya::bench::boxes
