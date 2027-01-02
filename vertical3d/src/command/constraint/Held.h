/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/scene/constraint/List.h>
#include <vertical3d/src/scene/Scene.h>

/**
 * The changes to a scene's constraints.
 **/
namespace v3d::editor::command::constraint {

/**
 * A scene's constraints with the curves of their numbers, as a change finds them, to be put back
 * when it is undone.
 **/
class Held final {
 public:
    explicit Held(const scene::Scene& scene);

    const scene::constraint::List& list() const noexcept;

    /**
     * Give a scene the constraints and the curves. Every item they pose is in it.
     *
     * @throws std::logic_error when the scene refuses them
     **/
    void restore(scene::Scene* scene) const;

    /**
     * Give a scene constraints it has been asked about and allows.
     *
     * @throws std::logic_error when the scene refuses them
     **/
    static void give(scene::Scene* scene, const scene::constraint::List& list);

 private:
    scene::constraint::List list_;
    // by the path of the number each drives
    scene::Curves curves_;
};

};  // namespace v3d::editor::command::constraint
