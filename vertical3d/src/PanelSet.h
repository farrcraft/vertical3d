/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/log/Logger.h>
#include <api/ui/Image.h>
#include <vertical3d/src/app/Places.h>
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
#include <vertical3d/src/selection/ChosenSlots.h>
#include <vertical3d/src/tool/MeshSettings.h>
#include <vertical3d/src/tool/WeightBrush.h>
#include <vertical3d/src/view/figure/Figures.h>
#include <vertical3d/src/view/weight/Shown.h>

#include <functional>
#include <string>

#include <boost/shared_ptr.hpp>

struct SDL_KeyboardEvent;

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
        boost::shared_ptr<selection::ChosenSlots> slots;          /**< the slots chosen in the scene's figures **/
        boost::shared_ptr<view::figure::Figures> figures;         /**< the scene's figures as its views show them **/
        boost::shared_ptr<view::weight::Shown> weights;           /**< which weights the views show **/
        boost::shared_ptr<tool::WeightBrush> brush;               /**< what paints them **/
        boost::shared_ptr<tool::MeshSettings> meshes;             /**< how the figures' meshes are edited **/
        std::function<void(const std::string&)> run;              /**< runs a command by its name **/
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
     * Give a pressed key to the panels. The up and down arrows step through the lines a console ran
     * before, while its line holds the keyboard. Delete removes the nodes chosen in the pattern
     * graph of the active area, and Escape drops the drag under way in it.
     * @param places where the active area is found
     * @return whether a panel took the key
     **/
    bool key(const SDL_KeyboardEvent& pressed, const app::Places& places);

    /**
     * Give a pressed key that no field of the ui took to the chosen slots. Delete with no modifier
     * held deletes as edit::remove does while a slot is chosen. Over a timeline editor, the keys
     * chosen in it come first, and the key is left to its binding.
     * @param places where the active area is found
     * @return whether the slots took the key
     **/
    bool slotKey(const SDL_KeyboardEvent& pressed, const app::Places& places) const;

 private:
    Parts parts_;
    control::Panels panels_;
    boost::shared_ptr<control::ConsoleEditor> console_;
    boost::shared_ptr<control::shading::PatternEditor> patterns_;
};

};  // namespace v3d::editor
