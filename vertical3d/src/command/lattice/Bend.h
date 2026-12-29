/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/command/Command.h>
#include <vertical3d/src/command/skin/Held.h>
#include <vertical3d/src/scene/Scene.h>

#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::command::lattice {

/**
 * A change to which lattice some mesh items bend by. It holds each item's deformers from before the
 * change and from after it, and undo and redo give the item either.
 **/
class Bend final : public Command {
 public:
    /**
     * @param name what the change is called
     **/
    Bend(const boost::shared_ptr<scene::Scene>& scene, const std::vector<skin::Held>& meshes, const std::string& name);

    void undo() override;
    void redo() override;
    std::string name() const override;

 private:
    boost::shared_ptr<scene::Scene> scene_;
    std::vector<skin::Held> meshes_;
    std::string name_;
};

};  // namespace v3d::editor::command::lattice
