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
 * The commands that make a lattice, bend meshes by one, and change how many points it has and how
 * they are blended.
 *
 * A lattice or a mesh a command leaves out is the one selected, which then fills its parameter.
 * resize, with its counts left out, adds a point along each axis.
 **/
class LatticeCommands final {
 public:
    /**
     * What the commands act on. The document is read when a command runs, so it may be made after
     * the commands are registered.
     **/
    struct Parts final {
        const Reporter& reporter;
        const boost::shared_ptr<document::Document>& document;
    };

    explicit LatticeCommands(const Parts& parts);

    /**
     * Register the commands.
     **/
    void registerCommands(CommandTable* table) const;

 private:
    [[nodiscard]] document::Outcome create(script::Arguments* arguments) const;
    [[nodiscard]] document::Outcome fit(script::Arguments* arguments) const;
    [[nodiscard]] document::Outcome use(script::Arguments* arguments) const;
    [[nodiscard]] document::Outcome resize(script::Arguments* arguments) const;
    [[nodiscard]] document::Outcome interpolate(script::Arguments* arguments) const;

    Parts parts_;
};

};  // namespace v3d::editor::app::deform
