/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/command/Command.h>
#include <vertical3d/src/command/figure/Change.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/document/Outcome.h>
#include <vertical3d/src/scene/item/Item.h>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>

#include <boost/shared_ptr.hpp>

/**
 * The rows the properties editor shows of a cut-out figure: of the figure, of a 2D joint, of a slot
 * and of what a slot shows.
 **/
namespace v3d::editor::control::figure::properties {

/**
 * A change a widget makes as it is dragged or typed into, which is one entry of the history when it
 * ends.
 *
 * Each step of it takes back the step before and does the change again from where the widget
 * started. The command kept therefore goes from the start of the change to its end.
 **/
class LiveChange final {
 public:
    using Report = std::function<void(const document::Outcome& outcome)>;

    /**
     * One step: the command that goes from the start of the change to what the widget shows now.
     **/
    struct Step final {
        boost::shared_ptr<command::Command> command;
        boost::shared_ptr<const scene::item::Item> item;    /**< what it changes, whose revision moves with it **/
        std::string said;                                   /**< what the change did, in words **/
        bool empty = false;                                 /**< whether the widget is back where it started **/
    };

    /**
     * Makes a step from the scene as it is, or nothing for a value that is not valid.
     **/
    using Make = std::function<std::optional<Step>()>;

    /**
     * What the widget just drawn did this frame.
     **/
    struct Did final {
        bool changed = false;
        bool finished = false;
    };

    /**
     * @param report told what each change did, once it ends
     **/
    LiveChange(const boost::shared_ptr<document::Document>& document, const Report& report);

    /**
     * @return a change of a figure as a step, or nothing for one that is refused
     **/
    static std::optional<Step> stepOf(const command::figure::Change::Subject& subject, const command::figure::Change::Made& made);

    /**
     * Start drawing the widgets of an editor.
     **/
    void begin(std::size_t editor) noexcept;

    /**
     * End drawing them. A change whose widget was not drawn has ended.
     **/
    void end();

    /**
     * Follow the widget just drawn. A change of another widget that has not ended is recorded
     * first.
     *
     * @param field names the widget and what it changes, as no other widget of an editor does
     **/
    void follow(const std::string& field, const Did& did, const Make& make);

    /**
     * Record the change under way, if it changed anything. It is dropped when something else has
     * changed the item since its last step, and when the history was cleared, as opening a project
     * clears it.
     **/
    void finish();

    /**
     * Record the change under way when it is made in an editor that is closing.
     **/
    void forget(std::size_t editor);

 private:
    struct Pending final {
        std::size_t editor = 0;
        std::string field;
        Step step;
        std::uint64_t revision = 0;     /**< the item's, after the last step **/
        std::size_t clears = 0;         /**< how many times the history had been cleared when it began **/
        bool drawn = true;              /**< whether its widget was drawn since begin() **/
    };

    /**
     * Whether the scene is as the last step left it.
     **/
    bool stands() const;

    boost::shared_ptr<document::Document> document_;
    Report report_;
    std::optional<Pending> pending_;
    std::size_t editor_ = 0;
};

};  // namespace v3d::editor::control::figure::properties
