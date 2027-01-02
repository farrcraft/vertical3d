/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>
#include <vertical3d/src/command/Command.h>
#include <vertical3d/src/command/figure/Records.h>
#include <vertical3d/src/scene/image/File.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/store/Project.h>

#include <expected>
#include <functional>
#include <string>

#include <boost/shared_ptr.hpp>

/**
 * The commands that change the records of the image files a scene's figures show.
 **/
namespace v3d::editor::command::image {

/**
 * A change to the record of one image file, or its removal.
 *
 * It holds the whole record from before the change and from after it, its parts and their layers
 * included, and undo and redo give the scene either. The file is named by its whole path in the
 * command, and as the project names it in the scene.
 *
 * The functions of Files.h and Parts.h make one. Each leaves what the scene holds as it is, and
 * redo() makes the change. A new part takes the document's next id when the change is made up.
 **/
class Change final : public Command {
 public:
    /**
     * A change to make, or why there is none. A change that changes nothing is empty().
     **/
    using Made = std::expected<boost::shared_ptr<Change>, v3d::type::Failure>;

    /**
     * Which image file a change is to, by its name in the scene, and which of its parts.
     **/
    struct Subject final {
        boost::shared_ptr<scene::Scene> scene;
        boost::shared_ptr<const store::Project> project;    /**< the one the scene is in **/
        std::string image;
        std::string part{};     /**< by its name in the record, or by the first part's of that name. Only a change to a part reads it **/
    };

    /**
     * What a change makes of the record, starting from the record as it is.
     **/
    struct Draft final {
        scene::image::File file;    /**< named by its whole path. A part with an id of 0 takes a new one **/
        std::string said{};         /**< what the change did, in words **/
    };

    /**
     * Work out a change.
     * @return nothing, or why there is none
     **/
    using Edit = std::function<std::expected<void, v3d::type::Failure>(Draft* draft)>;

    /**
     * Make a change to a record. It is refused when the scene has no such image file, when the edit
     * refuses it, or when the scene could not hold the record it makes: one File::check() refuses,
     * one with a part that has another's id, or one without a part that a figure shows.
     *
     * @param name what the change is called, which begins a refusal
     **/
    [[nodiscard]] static Made make(const Subject& subject, const std::string& name, const Edit& edit);

    /**
     * Take a record out of the scene. It is refused when there is none, or when a figure shows a
     * part of it. The file itself is left where it is, and so are the PNGs of its layers.
     **/
    [[nodiscard]] static Made remove(const Subject& subject);

    void undo() override;
    void redo() override;
    std::string name() const override;

    /**
     * @return whether the change changes nothing
     **/
    bool empty() const;

    /**
     * @return what the change did, in words, or that it changes nothing
     **/
    const std::string& said() const noexcept;

 private:
    Change(const Subject& subject, const std::string& name, const scene::image::File& file);

    boost::shared_ptr<scene::Scene> scene_;
    boost::shared_ptr<const store::Project> project_;
    std::string name_;
    std::string said_;
    figure::Records::Change held_;
    bool removes_ = false;      // the record goes, and held_ has it as it was at both ends
};

};  // namespace v3d::editor::command::image
