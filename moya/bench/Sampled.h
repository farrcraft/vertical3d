/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/device/cpu/Isa.h>
#include <moya/libmoya/device/Device.h>

#include <cstdint>
#include <vector>

/**
 * moya_bench's table of sampling: path guiding and manifold walks, each timed beside a twin that
 * has it off, with the error of each against a converged picture.
 **/
namespace v3d::moya::bench {

/**
 * Prints the CPU's table of sampling, with rows at each instruction set. It times two scenes, each
 * beside a twin that differs only in how it samples:
 * - the guided room: a closed room lit by the sun through a gap in its ceiling, guided, beside the
 *   same room unguided.
 * - the caustic ball: a glass ball marked as a caster on a floor under a small sphere light, its
 *   light samples walked through the glass, beside the same ball with walks off. The twin finds
 *   the ball's caustic only when a path from the floor refracts through the glass onto the light.
 *
 * Each row gives the fastest of some renders of its scene, at the same samples a pixel as its twin,
 * and its relative mean squared error against a converged picture. The converged picture is the
 * scene sampled with guiding or walks on, at many times the samples and from another frame's
 * numbers. It is rendered once, at the newest instruction set given, since every instruction set
 * gives the same picture. A last column gives the error at the twin's time, taking the error to
 * fall as one over the time a render takes. A short pass renders the scenes smaller and with
 * fewer samples.
 **/
void sampled(const std::vector<device::cpu::Isa> & isas, bool quick, std::uint32_t repeats);

/** Prints a GPU's table of sampling, as the CPU's, its converged pictures rendered on the GPU. **/
void sampled(device::Device & gpu, bool quick, std::uint32_t repeats);

};  // namespace v3d::moya::bench
