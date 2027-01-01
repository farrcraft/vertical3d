/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <scripts/portable/metal/shade/Answer.h>
#include <scripts/portable/metal/shade/Question.h>

#include <vector>

namespace v3d::trial {

/** The questions every device answers, the albedo tables they read, and the CPU's answers. **/
struct Cases {
    std::vector<Question> questions;
    std::vector<float> directional;
    std::vector<float> average;
    std::vector<Answer> answers;

    /** A grid of directions on both sides, roughnesses, metals and films, answered on the CPU. **/
    static Cases make();
};

};  // namespace v3d::trial
