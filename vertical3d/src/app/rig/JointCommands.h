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

/**
 * The commands that make and change the joints that pose a figure.
 **/
namespace v3d::editor::app::rig {

/**
 * The commands that make a joint of either kind, give joints their rest, and set what a 2D joint
 * inherits and is called in its rig.
 **/
class JointCommands final {
 public:
    /**
     * What the commands act on. The document is read when a command runs, so it may be made after
     * the commands are registered.
     **/
    struct Parts final {
        const Reporter& reporter;
        const boost::shared_ptr<document::Document>& document;
    };

    explicit JointCommands(const Parts& parts);

    /**
     * Register the commands.
     **/
    void registerCommands(CommandTable* table) const;

 private:
    /**
     * Make a joint beneath the item named, or beneath the one selected joint. An empty name
     * makes it beneath nothing, and is filled when no one joint is selected. What is made beneath
     * a 2D joint is always a 2D joint.
     * @param flat whether to make a 2D joint beneath anything else
     **/
    [[nodiscard]] document::Outcome create(script::Arguments* arguments, bool flat) const;

    /**
     * Set what the 2D joints named, or those selected, inherit.
     **/
    [[nodiscard]] document::Outcome inherit(script::Arguments* arguments) const;

    Parts parts_;
};

};  // namespace v3d::editor::app::rig
