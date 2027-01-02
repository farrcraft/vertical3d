/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Clip.h"

#include <api/interchange/constraint/Keys.h>

#include <algorithm>
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

namespace v3d::interchange::clip {

bool Clip::operator==(const Clip& other) const {
    return name == other.name && channels == other.channels && weightKeys == other.weightKeys && constraint::same(constraintKeys, other.constraintKeys);
}

std::size_t addClip(std::vector<Clip>* clips, Clip clip) {
    const std::string base = clip.name.empty() ? UNNAMED : clip.name;
    clip.name = base;
    for (int count = 1; std::ranges::contains(*clips, clip.name, &Clip::name); count++) {
        clip.name = base + "_" + std::to_string(count);
    }
    clips->push_back(std::move(clip));
    return clips->size() - 1;
}

};  // namespace v3d::interchange::clip
