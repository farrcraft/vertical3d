/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/item/Joint.h>
#include <vertical3d/src/scene/Scene.h>

#include <vector>

#include <glm/vec3.hpp>

namespace v3d::editor::command::skin {

/**
 * The bones of one joint in the scene, as a view draws them. There is one to each joint beneath it,
 * past an item of another kind that stands between the two. A joint with none beneath it has one to
 * its own tip.
 **/
class Bones final {
 public:
    /**
     * @param evaluation where the scene's items are
     **/
    Bones(const scene::Scene& scene, const scene::evaluation::Evaluation& evaluation, const scene::item::Joint& joint);

    /**
     * @return how far a point of the scene is from the nearest of the bones
     **/
    float distance(const glm::vec3& point) const;

 private:
    glm::vec3 start_;
    std::vector<glm::vec3> ends_;
};

};  // namespace v3d::editor::command::skin
