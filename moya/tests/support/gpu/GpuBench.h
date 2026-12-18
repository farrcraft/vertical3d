/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <string>

/**
 * The cases that check the GPU's tables in moya_bench's short pass, which every GPU back end's
 * suite runs for its own back end. Each names the back end as moya_bench does, `CUDA` or `HIP`,
 * and its devices' names start with that name and " on ". The short pass is run once, by the
 * first case that asks for it, at the oldest instruction set, and times the CPU and then the
 * first GPU of each back end the build has. Each function is the body of a case that each
 * suite declares under its own name, and checks with Boost.Test as a case does.
 **/
namespace v3d::moya::tracing::cases {

/**
 * The short pass opens the back end's GPU and traces every fixed scene through it. Each row holds
 * its primitives and a time to build, and both kinds of ray are traced at a rate. The incoherent
 * rays meet as many things as the CPU's do, since both trace the same rays through one scene.
 **/
void aShortPassTracesEveryScene(const std::string & backend);

/**
 * The short pass times the integrator on the GPU over each scene the CPU's tables time, and a
 * counted render counts the rays the GPU's stages trace. A sample traces as many rays on the GPU
 * as on the CPU, within a hundredth, since each sample makes the same choices on both. The
 * textured room traces more: a path that misses a page of texture is generated again once the
 * page is loaded, and traces its rays again. Each stage takes a share of the time, a medium's
 * stage only in a scene of media, and the shares sum to no more than the whole.
 **/
void aShortPassCountsRaysAndStages(const std::string & backend);

/**
 * The short pass times the room with its outputs on the GPU, and a render session over the painted
 * room. Each edit rebuilds on the GPU what it rebuilds on the CPU, a camera move nothing, and gives
 * a picture in a time.
 **/
void aShortPassTimesOutputsAndEdits(const std::string & backend);

/** The short pass times the painted room and the mixed room on the GPU, unsorted and sorted. **/
void aShortPassTimesSorting(const std::string & backend);

/**
 * The short pass times the guided room and its unguided twin on the GPU, and the caustic ball
 * walked and its twin with walks off. Each row has a time, a rate and an error against the GPU's
 * converged picture, and the two of a scene differ in error, since each samples its own way.
 **/
void aShortPassTimesGuidingAndWalks(const std::string & backend);

};  // namespace v3d::moya::tracing::cases
