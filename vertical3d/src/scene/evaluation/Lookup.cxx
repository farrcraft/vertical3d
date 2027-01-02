/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Lookup.h"

#include <vector>

namespace v3d::editor::scene::evaluation {

/**
 **/
std::vector<unsigned int> Lookup::upFrom(unsigned int bottom) const {
    std::vector<unsigned int> chain;
    for (unsigned int at = bottom; at != 0; at = parent(at)) {
        chain.push_back(at);
    }
    return chain;
}

};  // namespace v3d::editor::scene::evaluation
