/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/material/Material.h>
#include <api/type/Failure.h>
#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/Reporter.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/script/Arguments.h>

#include <expected>
#include <string>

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
     * Set an input of a material's surface, or of the pattern node or the displacement given, as
     * the input takes. A colour with no space is linear, with the primaries of an sRGB display.
     **/
    Ran set(script::Arguments* arguments) const;

    /**
     * Add a pattern node, or a displacement, of a MaterialX definition.
     **/
    Ran add(script::Arguments* arguments) const;

    /**
     * Feed an input from a pattern node's output.
     **/
    Ran link(script::Arguments* arguments) const;

    /**
     * The material a script names, or why there is none.
     **/
    std::expected<boost::shared_ptr<const v3d::material::Material>, v3d::type::Failure> material(script::Arguments* arguments,
        const std::string& command) const;

    /**
     * Assign a material to the mesh items named, or to the selected ones, on every face.
     **/
    Ran assign(script::Arguments* arguments) const;

    Parts parts_;
};

};  // namespace v3d::editor::app
