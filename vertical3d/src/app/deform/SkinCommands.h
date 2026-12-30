/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/Reporter.h>
#include <vertical3d/src/command/skin/Change.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/script/Arguments.h>

#include <functional>
#include <string>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::app::deform {

/**
 * The commands that change what a skin follows: bind it to joints, unbind it, give one weight group
 * a joint, and choose how it blends them.
 *
 * The item is the one named, or the one selected mesh. The skin is the deformer named, or the
 * item's only skin. Each then fills its parameter.
 **/
class SkinCommands final {
 public:
    /**
     * What the commands act on. The document is read when a command runs, so it may be made after
     * the commands are registered.
     **/
    struct Parts final {
        const Reporter& reporter;
        const boost::shared_ptr<document::Document>& document;
    };

    explicit SkinCommands(const Parts& parts);

    /**
     * Register the commands.
     **/
    void registerCommands(CommandTable* table) const;

 private:
    using Subject = command::skin::Change::Subject;
    using Made = command::skin::Change::Made;

    /**
     * What a command does to a skin.
     **/
    using Edit = std::function<Made(const Subject& subject)>;

    /**
     * Run a change on the skin a command names. The change is given an empty name when the command
     * names none and the item does not have one skin alone.
     * @param what what the command is called, which begins a refusal
     **/
    [[nodiscard]] Ran changed(script::Arguments* arguments, const std::string& what, const Edit& edit) const;

    Parts parts_;
};

};  // namespace v3d::editor::app::deform
