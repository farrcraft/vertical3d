/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>
#include <vertical3d/src/command/Command.h>
#include <vertical3d/src/command/figure/Held.h>
#include <vertical3d/src/command/figure/Records.h>
#include <vertical3d/src/scene/exchange/painted/again/Reading.h>
#include <vertical3d/src/scene/image/File.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/store/Project.h>

#include <expected>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::command::image {

/**
 * A painted file read again: its record, and the figures that show it, as one change.
 *
 * It holds the whole record and the whole setup of each figure from before the read and from after
 * it. The poses and the keys of the figures are no part of it. The welds of their meshes are
 * applied to what the read leaves.
 **/
class Reread final : public Command {
 public:
    /**
     * Make the change, which leaves the scene as it is until redo().
     *
     * @param project the one the scene is in
     * @param reading what is to be, whose file is named as the scene names it
     * @param name what the change is called
     * @return the command, or why the scene cannot hold what it would make
     **/
    [[nodiscard]] static std::expected<boost::shared_ptr<Reread>, v3d::type::Failure> make(const boost::shared_ptr<scene::Scene>& scene,
        const boost::shared_ptr<const store::Project>& project, const scene::exchange::painted::again::Reading& reading, const std::string& name);

    void undo() override;
    void redo() override;
    std::string name() const override;

    /**
     * @return whether the change changes nothing
     **/
    bool empty() const;

    /**
     * @return the sentences to follow what the read found, which say what the welds of the figures'
     *         meshes did and lost
     **/
    const std::string& said() const noexcept;

 private:
    Reread(const boost::shared_ptr<scene::Scene>& scene, const boost::shared_ptr<const store::Project>& project, const std::string& name);

    boost::shared_ptr<scene::Scene> scene_;
    boost::shared_ptr<const store::Project> project_;
    std::string name_;
    std::string said_;
    figure::Records::Change image_;
    scene::image::File between_;            // the record as it is to be, with the parts it had before as well
    std::vector<figure::Held> figures_;
};

};  // namespace v3d::editor::command::image
