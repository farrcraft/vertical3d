/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>
#include <vertical3d/src/scene/exchange/Import.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/store/Project.h>

#include <cstdint>
#include <expected>
#include <string>
#include <vector>

#include "Command.h"
#include "figure/Held.h"
#include "figure/Records.h"

#include <boost/shared_ptr.hpp>

namespace v3d::editor::command {

/**
 * A file's materials and items put into the scene, with the items' hierarchy and their curves, as
 * one change. A material whose name is taken is given a number, as Scene::add() gives it one.
 *
 * Removing an item takes its links and its curves with it, so the command holds both and puts
 * them back each time it is redone. The items at the top of the import become the selection.
 *
 * A mesh item is given its blend shapes and its skin the first time, once its joints have document
 * ids, and keeps them.
 *
 * A figure is given its slots, attachments and skins each time, once the scene holds the images
 * they show. A file two imports show has one record, which an undo leaves as it was before.
 **/
class Import final : public Command {
 public:
    /**
     * @param file what the command is called, which is the name of the file read
     **/
    Import(const boost::shared_ptr<scene::Scene>& scene, const scene::exchange::Import& imported, const std::string& file);

    /**
     * The same for an import whose figures show images, each picture named by its whole path.
     *
     * A painted file's layers take the place of those its record has, as
     * figure::Records::painted() puts them, and nothing may show one of those.
     *
     * @param project the project the scene is in
     * @return the command, or a failure when a file is smaller than a part of it the scene has
     **/
    [[nodiscard]] static std::expected<boost::shared_ptr<Import>, v3d::type::Failure> make(const boost::shared_ptr<scene::Scene>& scene,
        const scene::exchange::Import& imported, const std::string& file, const boost::shared_ptr<const store::Project>& project);

    void undo() override;
    void redo() override;
    std::string name() const override;

 private:
    /**
     * Give each mesh item in the scene the blend shapes and the skin it was read with, and add the
     * curves of its weights to those the command holds.
     **/
    void deform();

    /**
     * Name each joint for its rig, and work out what each figure is given, from the ids the scene
     * gave the items.
     **/
    void furnish();

    /**
     * @return a document id no item or deformer has, which is then taken
     **/
    std::int64_t take();

    boost::shared_ptr<scene::Scene> scene_;
    scene::exchange::Import imported_;
    std::string file_;
    bool deformed_ = false;     // whether the items have the deformers they were read with
    boost::shared_ptr<const store::Project> project_;
    std::vector<figure::Records::Change> images_;
    std::vector<figure::Held> figures_;     // none until the first redo
};

};  // namespace v3d::editor::command
