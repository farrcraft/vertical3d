/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/project/FileChoice.h>
#include <vertical3d/src/app/Reporter.h>
#include <vertical3d/src/command/figure/Change.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/document/Outcome.h>
#include <vertical3d/src/script/Arguments.h>
#include <vertical3d/src/selection/ChosenSlots.h>

#include <functional>
#include <string>

#include <boost/json.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::editor::app::rig {

/**
 * The commands that build a cut-out figure: make one, give it slots from image files, and change
 * its slots and their regions. One goes from a joint to the figure it is in.
 *
 * A slot's command acts on the slot named, or on the figure's only one. A region's acts on the
 * region named, or on the one the slot shows.
 *
 * The figure's own commands set the pixels to a unit of the images it shows, and whether the
 * scene's lights light it in a render.
 **/
class FigureCommands final {
 public:
    /**
     * What the commands act on. The document is read when a command runs, so it may be made after
     * the commands are registered.
     **/
    struct Parts final {
        const Reporter& reporter;
        const boost::shared_ptr<document::Document>& document;
        // the slots chosen in the outliner and the views, which a command left without one acts on
        const boost::shared_ptr<selection::ChosenSlots>& slots;
        // what asks for the image files, for the menu
        const project::FileChoice& choice;
    };

    explicit FigureCommands(const Parts& parts);

    /**
     * Register the commands.
     * @param table it has to outlive the commands, since the menu's choice of files runs a command
     *        of it once the files are chosen
     **/
    void registerCommands(CommandTable* table) const;

 private:
    using Change = command::figure::Change;

    /**
     * What a command does to the slot or the region it is given.
     **/
    using Made = std::function<document::Outcome(const Change::Subject& subject, script::Arguments* arguments)>;

    /**
     * Register the commands of the figure itself and of its images.
     **/
    void registerFigures(CommandTable* table) const;

    /**
     * Select the figures that some items are in, and nothing else.
     **/
    [[nodiscard]] document::Outcome selectFigures(script::Arguments* arguments) const;

    /**
     * Register the commands of the figure's slots, and of their regions.
     **/
    void registerSlots(CommandTable* table) const;
    void registerRegions(CommandTable* table) const;

    /**
     * Ask for image files, and add them to the selected joint through the command a script adds
     * them with. They are added in the order of their paths, since the platform gives them in none
     * that can be relied on.
     **/
    void chooseImages(CommandTable* table) const;

    /**
     * Ask for a PSD or a PSB, and make a figure of its layers through the command a script does.
     **/
    void choosePainted(CommandTable* table) const;

    /**
     * Ask for the images of the region that is chosen, or that the chosen slot shows, and give it
     * them through the command a script does. A sequence is in the order of the files' paths.
     **/
    void chooseSequence(CommandTable* table) const;

    /**
     * What is done with the image files chosen, in the order of their paths.
     **/
    using Picked = std::function<void(const boost::json::array& files)>;

    /**
     * Ask for image files, beginning in the project's directory. A cancel does nothing.
     **/
    void askImages(const Picked& picked) const;

    /**
     * Set a slot's color, which has to be given.
     **/
    [[nodiscard]] document::Outcome colour(const Change::Subject& subject, const script::Arguments& arguments) const;

    /**
     * Put a slot on another joint, or in another place in the draw order.
     **/
    [[nodiscard]] document::Outcome putOn(const Change::Subject& subject, script::Arguments* arguments) const;
    [[nodiscard]] document::Outcome reorder(const Change::Subject& subject, script::Arguments* arguments) const;

    /**
     * Set the blend mode a command names.
     **/
    [[nodiscard]] document::Outcome blend(const Change::Subject& subject, script::Arguments* arguments) const;

    /**
     * Set where a region stands, or what it shows.
     **/
    [[nodiscard]] document::Outcome place(const Change::Subject& subject, script::Arguments* arguments) const;
    [[nodiscard]] document::Outcome images(const Change::Subject& subject, script::Arguments* arguments) const;

    Parts parts_;
};

};  // namespace v3d::editor::app::rig
