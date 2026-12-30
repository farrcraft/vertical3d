/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/Reporter.h>
#include <vertical3d/src/command/blend/Change.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/script/Arguments.h>

#include <functional>
#include <string>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::app::deform {

/**
 * The commands that change a mesh's blend shapes: hold its shape before an edit and let go of it,
 * add a target, have a blend shape add one, rename one and take one out.
 *
 * The item is the one named, or the one selected mesh. The target of a command that changes one is
 * the one named, or the geometry's only one. Each then fills its parameter.
 **/
class BlendCommands final {
 public:
    /**
     * What the commands act on. The document is read when a command runs, so it may be made after
     * the commands are registered.
     **/
    struct Parts final {
        const Reporter& reporter;
        const boost::shared_ptr<document::Document>& document;
    };

    explicit BlendCommands(const Parts& parts);

    /**
     * Register the commands.
     **/
    void registerCommands(CommandTable* table) const;

 private:
    using Subject = command::blend::Change::Subject;
    using Made = command::blend::Change::Made;

    /**
     * What a command does to a mesh item.
     **/
    using Edit = std::function<Made(const Subject& subject)>;

    /**
     * Run a change on the mesh item a command names.
     * @param what what the command is called, which begins a refusal
     **/
    [[nodiscard]] Ran changed(script::Arguments* arguments, const std::string& what, const Edit& edit) const;

    Parts parts_;
};

};  // namespace v3d::editor::app::deform
