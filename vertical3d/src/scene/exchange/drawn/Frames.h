/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/rig/Part.h>
#include <vertical3d/src/scene/figure/Translation.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/Scene.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <glm/mat3x3.hpp>
#include <glm/mat4x4.hpp>

/**
 * Figures written as meshes, for a format that holds no cut-out rig.
 **/
namespace v3d::editor::scene::exchange::drawn {

/**
 * The figures of a scene that show something, at each frame of its timeline. A scene that no curve
 * moves has one frame, the current one.
 **/
class Frames final {
 public:
    /**
     * A figure at one frame. The parts are the same ones in the same order at every frame, since
     * only the joints of a figure are keyed.
     **/
    struct Moment final {
        glm::mat4 world{ 1.0F };            /**< the figure's space in the world **/
        std::vector<glm::mat3> joints{};    /**< each joint of the rig in the figure's space **/

        /**
         * Where each joint's node stands in the figure's space. A node has no shear and takes the
         * whole of its parent, so a node can stand elsewhere than its joint.
         **/
        std::vector<glm::mat3> nodes{};
        std::vector<v3d::animation::rig::Part> parts{};
    };

    struct Shown final {
        boost::shared_ptr<item::flat::Figure> figure;
        std::int32_t number = 1;            /**< its place among the scene's figures, from 1 **/
        figure::Translation translation;
        std::vector<std::uint16_t> order{}; /**< every slot once, the back first **/
        std::vector<Moment> moments{};      /**< one at each frame **/
        float extent = 0.0F;                /**< how far its parts reach across its plane, over every frame **/
    };

    /**
     * @param notes gains one for each figure that cannot be a rig, which is left out
     **/
    Frames(const Scene& scene, std::vector<std::string>* notes);

    const std::vector<Shown>& figures() const noexcept;

    /**
     * @return the frames' numbers, rising
     **/
    const std::vector<float>& numbers() const noexcept;

    /**
     * How far across the scene is: the diagonal of a box round its origin, every item and every
     * part of its figures, over every frame.
     **/
    float size() const noexcept;

 private:
    std::vector<Shown> figures_;
    std::vector<float> numbers_;
    float size_ = 0.0F;
};

};  // namespace v3d::editor::scene::exchange::drawn
