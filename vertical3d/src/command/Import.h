/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/scene/exchange/Import.h>
#include <vertical3d/src/scene/Scene.h>

#include <string>

#include "Command.h"

#include <boost/shared_ptr.hpp>

namespace v3d::editor::command {

/**
 * A file's materials and items put into the scene, with the items' hierarchy and their curves, as
 * one change. A material whose name is taken is given a number, as Scene::add() gives it one.
 *
 * Removing an item takes its links and its curves with it, so the command holds both and puts
 * them back each time it is redone. The items at the top of the import become the selection.
 *
 * A mesh item is given its skin the first time, once its joints have document ids, and keeps it.
 **/
class Import final : public Command {
 public:
    /**
     * @param file what the command is called, which is the name of the file read
     **/
    Import(const boost::shared_ptr<scene::Scene>& scene, const scene::exchange::Import& imported, const std::string& file);

    void undo() override;
    void redo() override;
    std::string name() const override;

 private:
    /**
     * Give a mesh item in the scene the skin it was read with.
     **/
    void follow(const scene::exchange::Import::Skin& skin);

    boost::shared_ptr<scene::Scene> scene_;
    scene::exchange::Import imported_;
    std::string file_;
};

};  // namespace v3d::editor::command
