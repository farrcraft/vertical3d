/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <scripts/portable/metal/shade/Cases.h>
#include <scripts/portable/metal/shade/Evaluate.h>

#include <cmath>
#include <vector>

namespace v3d::trial {

namespace {

constexpr float kPi = 3.14159265F;

/** A value from zero to one, at the middle of a step. **/
float middle(int step, int steps) {
    return (static_cast<float>(step) + 0.5F) / static_cast<float>(steps);
}

void direct(float cosine, float angle, float side, float * out) {
    const float sine = std::sqrt(1.0F - (cosine * cosine));
    out[0] = sine * std::cos(angle);
    out[1] = sine * std::sin(angle);
    out[2] = cosine * side;
}

};  // namespace

Cases Cases::make() {
    Cases out;
    // tables between zero and one. Only that every device reads the same matters.
    for (int row = 0; row < kAlbedoPoints; ++row) {
        const float rough = static_cast<float>(row) / static_cast<float>(kAlbedoPoints - 1);
        for (int column = 0; column < kAlbedoPoints; ++column) {
            const float cosine = static_cast<float>(column) / static_cast<float>(kAlbedoPoints - 1);
            out.directional.push_back(1.0F - (0.55F * rough * rough * (1.0F - (0.4F * cosine))));
        }
        out.average.push_back(1.0F - (0.45F * rough * rough));
    }

    for (int rough = 0; rough < 8; ++rough) {
        for (int leaving = 0; leaving < 8; ++leaving) {
            for (int arriving = 0; arriving < 16; ++arriving) {
                for (int turn = 0; turn < 16; ++turn) {
                    for (int kind = 0; kind < 8; ++kind) {
                        const float side = (kind & 1) == 0 ? 1.0F : -1.0F;
                        Question question {};
                        direct(middle(leaving, 8), 0.7F, side, question.outgoing);
                        direct(middle(arriving, 16), 2.0F * kPi * middle(turn, 16), side, question.incoming);
                        const float alpha = middle(rough, 8) * middle(rough, 8);
                        question.alpha[0] = alpha;
                        question.alpha[1] = alpha * 0.6F;
                        question.normal = (kind & 2) == 0 ? 0.95F : 0.55F;
                        question.tint = 0.8F;
                        question.film = (kind & 4) == 0 ? 0.0F : 320.0F;
                        out.questions.push_back(question);
                    }
                }
            }
        }
    }

    v3d::moya::kernel::bsdf::Albedos albedos;
    albedos.cosines = kAlbedoPoints;
    albedos.roughnesses = kAlbedoPoints;
    albedos.directional.data = out.directional.data();
    albedos.directional.size = kAlbedoPoints * kAlbedoPoints;
    albedos.average.data = out.average.data();
    albedos.average.size = kAlbedoPoints;
    for (const Question & question : out.questions) {
        out.answers.push_back(evaluate(question, albedos));
    }
    return out;
}

};  // namespace v3d::trial
