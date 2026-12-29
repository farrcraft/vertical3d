/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/Reporter.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/document/Outcome.h>
#include <vertical3d/src/script/Arguments.h>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::app::deform {

/**
 * The command that binds a mesh to the surface of another, and binds it again.
 *
 * A mesh the command leaves out is the one selected, which then fills its parameter. A surface left
 * out is the one the mesh's wrap follows already, so that a mesh with one wrap is bound again by
 * selecting it alone.
 **/
class WrapCommands final {
 public:
    /**
     * What the command acts on. The document is read when a command runs, so it may be made after
     * the command is registered.
     **/
    struct Parts final {
        const Reporter& reporter;
        const boost::shared_ptr<document::Document>& document;
    };

    explicit WrapCommands(const Parts& parts);

    /**
     * Register the command.
     **/
    void registerCommands(CommandTable* table) const;

 private:
    [[nodiscard]] document::Outcome bind(script::Arguments* arguments) const;

    Parts parts_;
};

};  // namespace v3d::editor::app::deform
