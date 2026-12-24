/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <optional>
#include <vector>

#include "Figure.h"

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::view::bone {

/**
 * Makes the figure of each joint a walk of the scene passes.
 *
 * A joint's bones run to the joints beneath it. An item of another kind may stand between two
 * joints, and the bone runs past it. A joint the walk finds no joint beneath has one bone, to its
 * own tip.
 *
 * A walk passes a joint before the items beneath it and leaves it after them, so a joint's figure
 * is whole when the walk leaves it. A walk enters only the joints it shows, and may leave any
 * item.
 **/
class Figures final {
 public:
    /**
     * Take a joint the walk has come to.
     *
     * @param id the joint's id()
     * @param world its world matrix
     * @param tip where its own bone ends, in its own space
     **/
    void enter(unsigned int id, const glm::mat4& world, const glm::vec3& tip);

    /**
     * Leave an item, once everything beneath it has been passed.
     *
     * @return the item's figure, or nothing for one that was not entered
     **/
    std::optional<Figure> leave(unsigned int id);

 private:
    /**
     * A joint the walk is beneath, whose figure is not whole yet.
     **/
    struct Entered final {
        unsigned int id = 0;
        glm::vec3 tip{ 0.0F };  // in the world
        Figure figure{};
    };

    // from the topmost joint down to the last one entered
    std::vector<Entered> above_;
};

};  // namespace v3d::editor::view::bone
