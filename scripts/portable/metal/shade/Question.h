/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

namespace v3d::trial {

/** One thing the conductor's BSDF is asked. Every device is asked the same. **/
struct Question {
    float outgoing[3];
    float incoming[3];
    /** The microfacets' alphas along the tangent and the bitangent. **/
    float alpha[2];
    /** What the metal reflects at normal incidence, and its F82 tint. **/
    float normal;
    float tint;
    /** A thin film's thickness in nanometres, or zero for none. **/
    float film;
};

/** How many points the albedo table has along the cosine and along the roughness. **/
constexpr int kAlbedoPoints = 4;

};  // namespace v3d::trial
