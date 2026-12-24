/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Target.h"

#include <algorithm>
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

namespace v3d::interchange::mesh {

std::size_t addTarget(std::vector<Target>* targets, Target target) {
    const std::string base = target.name.empty() ? "target" : target.name;
    target.name = base;
    for (int count = 1; std::ranges::contains(*targets, target.name, &Target::name); count++) {
        target.name = base + "_" + std::to_string(count);
    }
    targets->push_back(std::move(target));
    return targets->size() - 1;
}

};  // namespace v3d::interchange::mesh
