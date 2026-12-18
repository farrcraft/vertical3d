/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/BRep.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>

#include <cstddef>
#include <string>
#include <vector>

#include "Command.h"

#include <boost/shared_ptr.hpp>

namespace v3d::editor::command {

/**
 * Mesh items given geometry of their own, so an edit of it changes no other item.
 *
 * Each given mesh item whose geometry another item shows takes a copy of it. When every item
 * that shows a geometry is given, the first of them in the scene's order keeps it, since the
 * others' copies already leave it to that one. An item given that is not a mesh, or whose
 * geometry no other item shows, is left alone.
 *
 * The copies are made when the command is made, and redo() and undo() only hand them out and
 * take them back. A copy has the same parts in the same order, so the component selection
 * still names the same parts.
 **/
class Unique final : public Command {
 public:
    Unique(const boost::shared_ptr<scene::Scene>& scene, const scene::Items& items);

    void undo() override;
    void redo() override;
    std::string name() const override;

    /**
     * @return whether the command changes nothing, since no item given shares its geometry
     **/
    bool empty() const noexcept;

    /**
     * @return how many items take a copy
     **/
    std::size_t size() const noexcept;

 private:
    /**
     * One item, the geometry it shared, and its copy.
     **/
    struct Entry final {
        boost::shared_ptr<scene::item::Mesh> mesh;
        boost::shared_ptr<v3d::brep::BRep> before;
        boost::shared_ptr<v3d::brep::BRep> after;
    };

    std::vector<Entry> entries_;
};

};  // namespace v3d::editor::command
