/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/log/Logger.h>
#include <api/ui/Image.h>
#include <vertical3d/src/control/ConsoleEditor.h>
#include <vertical3d/src/control/GraphEditor.h>
#include <vertical3d/src/control/Panels.h>
#include <vertical3d/src/control/Playback.h>
#include <vertical3d/src/control/RenderView.h>
#include <vertical3d/src/control/shading/InputRows.h>
#include <vertical3d/src/control/shading/PatternEditor.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/document/Outcome.h>
#include <vertical3d/src/script/Journal.h>
#include <vertical3d/src/selection/ChosenCurveKey.h>
#include <vertical3d/src/selection/ChosenKeys.h>

#include <functional>
#include <string>

#include <boost/shared_ptr.hpp>

namespace v3d::editor {

/**
 * The panel of each kind of editor an area can show but a viewport, made from the parts of the
 * editor they read.
 **/
class PanelSet final {
 public:
    /**
     * What the panels are made from.
     **/
    struct Parts final {
        boost::shared_ptr<document::Document> document;
        boost::shared_ptr<control::Playback> playback;
        boost::shared_ptr<selection::ChosenKeys> keys;            /**< the keys chosen in every timeline editor **/
        boost::shared_ptr<selection::ChosenCurveKey> curveKey;    /**< the key chosen in every graph editor **/
        boost::shared_ptr<control::RenderView> renderView;
        boost::shared_ptr<script::Journal> journal;               /**< what a console lists **/
        std::function<void(const document::Outcome&)> report;     /**< told what an operation a panel asked for did **/
        std::function<v3d::ui::Image(const std::string&)> icons;
        std::function<std::string(const std::string&)> shortcut;  /**< the keys bound to a command, or empty **/
        std::function<bool()> adding;                             /**< whether a click adds to the selection **/
        control::GraphEditor::Navigation navigated;                /**< the camera move held or latched **/
        std::function<void(const std::string&)> line;             /**< runs a line typed in a console **/
        control::shading::InputRows::Browse browse;               /**< asks for an image **/
    };

    /**
     * Make every panel, and log an error for each kind that has none.
     **/
    void build(const Parts& parts, const v3d::log::Logger& logger);

    /**
     * @return the panel of each kind of editor, which are none before build()
     **/
    control::Panels& panels() noexcept;

    /**
     * Step a console's line through the lines run before, when one holds the keyboard.
     * @return whether one does
     **/
    bool recall(int step);

    /**
     * Take the delete key for an editor under the cursor: a pattern graph deletes its nodes.
     * @return whether the editor took it
     **/
    bool remove(std::size_t editor);

    /**
     * Drop the drag under way in an editor under the cursor, as escape does.
     * @return whether there was one
     **/
    bool cancel(std::size_t editor);

 private:
    control::Panels panels_;
    boost::shared_ptr<control::ConsoleEditor> console_;
    boost::shared_ptr<control::shading::PatternEditor> patterns_;
};

};  // namespace v3d::editor
