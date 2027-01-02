/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

// Metal's compiler and the CPU's both read this file and Hit.h. Every member is a plain float or
// integer of 32 bits, so that a structure has no padding on either side.

/** A ray over [start, end), at a time from zero to one. **/
struct Ray {
    float origin[3];
    float start;
    float direction[3];
    float end;
    float time;
};
