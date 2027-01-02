/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

// The edge function in pairs of floats, over crossings of shared edges. metal.sh prepares this file
// as it does Shade.metal.

#include <scripts/portable/metal/edge/Crossing.h>
#include <scripts/portable/metal/edge/Signs.h>

V3D_ENTRY void edges(const device v3d::trial::Crossing * crossings [[buffer(0)]], device v3d::trial::Signs * signs [[buffer(1)]],
    uint at [[thread_position_in_grid]]) {
    const v3d::trial::Crossing crossing = crossings[at];
    signs[at] = v3d::trial::Signs::at(crossing);
}
