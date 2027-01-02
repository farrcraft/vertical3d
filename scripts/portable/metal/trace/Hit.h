/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

/** The nearest hit: its distance, or a negative one for a miss, and what was met. **/
struct Hit {
    float distance;
    unsigned int primitive;
    /** The instance at the outermost level, and the one inside it, or zero for neither. **/
    unsigned int outer;
    unsigned int inner;
    /** The weights of a triangle's second and third vertices. **/
    float weights[2];
};
