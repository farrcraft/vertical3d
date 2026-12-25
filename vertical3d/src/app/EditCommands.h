/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/engine/Settings.h>
#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/Places.h>
#include <vertical3d/src/app/Reporter.h>
#include <vertical3d/src/app/Tools.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/document/Outcome.h>
#include <vertical3d/src/selection/ChosenCurveKey.h>
#include <vertical3d/src/selection/ChosenKeys.h>
#include <vertical3d/src/selection/SelectMask.h>

#include <functional>
#include <string>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::app {

/**
 * The commands that change the document. They make items, group them, key them, set the
 * timeline's range and rate, turn auto key on and off, and set a key's interpolation. They copy
 * and delete items, give meshes geometry of their own and give items a rotation order. They rename
 * items, place them and set their numbers by value. They run the modelling operations, move parts
 * by value and undo. Each one reports what the document said. One more sets the interpolation of
 * new keys, which is the user's setting and not the document's.
 **/
class EditCommands final {
 public:
    /**
     * What the commands read. Each is read when a command runs, so it may be made after the
     * commands are registered.
     **/
    struct Parts final {
        const Reporter& reporter;
        // the active view, which a camera or a light is made at when a script does not say where
        const Places& places;
        // the select mask, which a modelling operation needs
        const Tools& tools;
        const boost::shared_ptr<document::Document>& document;
        // the keys chosen in the timeline, which Delete Keys deletes
        const boost::shared_ptr<selection::ChosenKeys>& keys;
        // the key chosen in the graph editor, which a key's interpolation is set on when a script
        // names none
        const boost::shared_ptr<selection::ChosenCurveKey>& curveKey;
        // the user's settings, which keep the interpolation of new keys, or null when there are
        // none, as in a test
        const boost::shared_ptr<v3d::engine::Settings>& settings;
    };

    /**
     * The settings key the interpolation of new keys is kept under, by its name in a script.
     **/
    static constexpr const char* NEW_KEYS = "interpolation";

    explicit EditCommands(const Parts& parts);

    /**
     * Register every command. A key binding in mappings.json and a menu item in the ui config
     * invoke a command by these names, so all three spell them the same way.
     **/
    void registerCommands(CommandTable* table) const;

    /**
     * Give the scene the interpolation of new keys the user's settings keep. A scene keeps
     * Bezier when the settings keep none, or a name that is not an interpolation.
     **/
    void restore() const;

 private:
    /**
     * The commands that make an item: the primitives, the cameras, the lights, the curves and
     * a group.
     **/
    void registerCreate(CommandTable* table) const;

    /**
     * The modelling operations, each under the select mask whose parts it works on, and the move
     * of parts by an offset.
     **/
    void registerModelling(CommandTable* table) const;

    /**
     * The commands that set a mesh's attributes on its selected parts: its faces' shading, its
     * edges' sharpness, its creases, its colours and its texture coordinates.
     **/
    void registerAttributes(CommandTable* table) const;

    /**
     * Register an operation that takes the parts it works on, under the one mask that selects
     * them.
     * @param what what the operation does, which begins a refusal
     **/
    void onParts(CommandTable* table, const std::string& name, selection::SelectMask mask, const std::string& what,
        const std::function<document::Outcome(document::Document* document)>& run) const;

    /**
     * The commands that set a value by name: an item's name, a number a curve can drive, and
     * the timeline's range and rate.
     **/
    void registerValues(CommandTable* table) const;

    /**
     * The commands that set the interpolation of keys, and of new keys.
     **/
    void registerInterpolation(CommandTable* table) const;

    Parts parts_;
};

};  // namespace v3d::editor::app
