/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <span>
#include <string>
#include <vector>

#include "Kind.h"

#include <glm/vec3.hpp>

namespace v3d::editor::scene::deform {

/**
 * The kind of deformer that adds one target of the geometry to a mesh's points, by a weight.
 *
 * Each point moves by its offset in the target times the weight, wherever the deformers before this
 * one left it. The weights of several blend shapes therefore add, in any order. One whose target
 * the geometry does not have moves nothing.
 **/
class Blend final : public Kind {
 public:
    static constexpr const char* NAME = "blendshape";       /**< the kind's name **/
    static constexpr const char* WEIGHT = "weight";         /**< the name of its one setting **/
    // a weight past 0 or 1 exaggerates a target or turns it round
    static constexpr float LEAST = -10.0F;                  /**< the least a weight is **/
    static constexpr float MOST = 10.0F;                    /**< the most a weight is **/

    const std::string& name() const noexcept override;
    const std::vector<Setting>& settings() const noexcept override;

    bool blends() const noexcept override;

    void apply(const Given& given, std::span<glm::vec3> points) const override;

 private:
    const std::string name_ = NAME;
    const std::vector<Setting> settings_ = { { .name = WEIGHT, .minimum = LEAST, .maximum = MOST } };
};

};  // namespace v3d::editor::scene::deform
