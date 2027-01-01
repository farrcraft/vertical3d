/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

// Walks along a chain in device memory, through pointers given as arguments and through pointers that
// a buffer holds. metal.sh prepares this file as it does shade/Shade.metal.

#include <scripts/portable/metal/reach/Chain.h>

V3D_ENTRY void hold(const device std::uint32_t * links [[buffer(0)]], const device float * values [[buffer(1)]], device v3d::trial::Chain * held [[buffer(2)]]) {
    v3d::trial::Chain chain;
    chain.links.data = links;
    chain.links.size = v3d::trial::kChainLinks;
    chain.values.data = values;
    chain.values.size = v3d::trial::kChainLinks;
    held[0] = chain;
}

V3D_ENTRY void given(const device std::uint32_t * links [[buffer(0)]], const device float * values [[buffer(1)]], device float * sums [[buffer(3)]],
    uint at [[thread_position_in_grid]]) {
    v3d::trial::Chain chain;
    chain.links.data = links;
    chain.values.data = values;
    sums[at] = chain.sumFrom(at % v3d::trial::kChainLinks);
}

V3D_ENTRY void held(const device v3d::trial::Chain * kept [[buffer(2)]], device float * sums [[buffer(3)]], uint at [[thread_position_in_grid]]) {
    const v3d::trial::Chain chain = kept[0];
    sums[at] = chain.sumFrom(at % v3d::trial::kChainLinks);
}
