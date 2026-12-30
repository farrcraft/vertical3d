/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/command/Command.h>
#include <vertical3d/src/scene/item/lattice/Cage.h>
#include <vertical3d/src/scene/item/lattice/Lattice.h>
#include <vertical3d/src/scene/Scene.h>

#include <string>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::command::lattice {

/**
 * A change to how many points a lattice has, or to how their offsets are blended.
 *
 * A change of the counts numbers the points again, so doing it and undoing it each deselect the
 * lattice's points.
 **/
class Reshape final : public Command {
 public:
    /**
     * @param after what the lattice is to hold
     * @param name what the change is called
     **/
    Reshape(const boost::shared_ptr<scene::Scene>& scene, const boost::shared_ptr<scene::item::lattice::Lattice>& lattice,
        const scene::item::lattice::Cage& after, const std::string& name);

    void undo() override;
    void redo() override;
    std::string name() const override;

 private:
    void give(const scene::item::lattice::Cage& cage);

    boost::shared_ptr<scene::Scene> scene_;
    boost::shared_ptr<scene::item::lattice::Lattice> lattice_;
    scene::item::lattice::Cage before_;
    scene::item::lattice::Cage after_;
    std::string name_;
};

};  // namespace v3d::editor::command::lattice
