/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/Reporter.h>
#include <vertical3d/src/command/Deform.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/document/Outcome.h>
#include <vertical3d/src/script/Arguments.h>

#include <functional>
#include <string>

#include <boost/shared_ptr.hpp>

/**
 * The commands that change what bends a mesh.
 **/
namespace v3d::editor::app::deform {

/**
 * The commands that change a mesh item's deformers: add one, take one out, rename one, switch one
 * on or off, move one in the order they run, and set one's numbers.
 *
 * The item is the one named, or the one selected mesh. The deformer is the one named, or the item's
 * only one. Each then fills its parameter.
 **/
class DeformerCommands final {
 public:
    /**
     * What the commands act on. The document is read when a command runs, so it may be made after
     * the commands are registered.
     **/
    struct Parts final {
        const Reporter& reporter;
        const boost::shared_ptr<document::Document>& document;
    };

    explicit DeformerCommands(const Parts& parts);

    /**
     * Register the commands.
     **/
    void registerCommands(CommandTable* table) const;

 private:
    using Subject = command::Deform::Subject;

    /**
     * What a command does to the deformer it is given.
     **/
    using Change = std::function<document::Outcome(const Subject& subject)>;

    /**
     * What a command adds to each mesh: a kind of deformer, and what one is called.
     **/
    struct Added final {
        std::string kind;
        std::string title;
    };

    /**
     * Register a command that adds a deformer to each of the meshes it names, or to the selected
     * ones, as one change.
     **/
    void add(CommandTable* table, const std::string& command, const Added& added) const;

    /**
     * Run a change on the deformer a command names, or refuse when it names none there is.
     * @param command what begins a refusal
     **/
    Ran changed(script::Arguments* arguments, const std::string& command, const Change& change) const;

    /**
     * Set one of a deformer's numbers.
     **/
    [[nodiscard]] document::Outcome set(const Subject& subject, script::Arguments* arguments) const;

    Parts parts_;
};

};  // namespace v3d::editor::app::deform
