/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/Reporter.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/script/Arguments.h>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::app {

/**
 * The commands that make materials, set their inputs and assign them, which a script runs. A
 * material is named by its name. The materials panel and the material editor run the same
 * operations on the document.
 **/
class MaterialCommands final {
 public:
    /**
     * What the commands act on. The document is read when a command runs, so it may be made after
     * the commands are registered.
     **/
    struct Parts final {
        const Reporter& reporter;
        const boost::shared_ptr<document::Document>& document;
    };

    explicit MaterialCommands(const Parts& parts);

    /**
     * Register the commands.
     **/
    void registerCommands(CommandTable* table) const;

 private:
    /**
     * Set a number or a colour of a material's surface, as the input takes. A colour is linear,
     * with the primaries of an sRGB display.
     **/
    Ran set(script::Arguments* arguments) const;

    /**
     * Assign a material to the mesh items named, or to the selected ones, on every face.
     **/
    Ran assign(script::Arguments* arguments) const;

    Parts parts_;
};

};  // namespace v3d::editor::app
