/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/engine/CameraProfiles.h>
#include <api/engine/Settings.h>
#include <api/ui/shell/FileDialog.h>
#include <api/ui/shell/Prompt.h>
#include <vertical3d/src/app/AreaCommands.h>
#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/constraint/ConstraintCommands.h>
#include <vertical3d/src/app/deform/BlendCommands.h>
#include <vertical3d/src/app/deform/DeformerCommands.h>
#include <vertical3d/src/app/deform/LatticeCommands.h>
#include <vertical3d/src/app/deform/SkinCommands.h>
#include <vertical3d/src/app/deform/WrapCommands.h>
#include <vertical3d/src/app/EditCommands.h>
#include <vertical3d/src/app/MaterialCommands.h>
#include <vertical3d/src/app/project/FileChoice.h>
#include <vertical3d/src/app/Places.h>
#include <vertical3d/src/app/PlaybackCommands.h>
#include <vertical3d/src/app/project/Files.h>
#include <vertical3d/src/app/RenderCommands.h>
#include <vertical3d/src/app/Reporter.h>
#include <vertical3d/src/app/rig/BrushCommands.h>
#include <vertical3d/src/app/rig/ChainCommands.h>
#include <vertical3d/src/app/rig/FigureCommands.h>
#include <vertical3d/src/app/rig/FigureSkinCommands.h>
#include <vertical3d/src/app/rig/ImageCommands.h>
#include <vertical3d/src/app/rig/JointCommands.h>
#include <vertical3d/src/app/rig/MeshCommands.h>
#include <vertical3d/src/app/rig/OrderCommands.h>
#include <vertical3d/src/app/rig/OutlineCommands.h>
#include <vertical3d/src/app/rig/WeightCommands.h>
#include <vertical3d/src/app/ToolCommands.h>
#include <vertical3d/src/app/Tools.h>
#include <vertical3d/src/app/ViewCommands.h>
#include <vertical3d/src/app/project/WorkspaceSwitcher.h>
#include <vertical3d/src/control/Playback.h>
#include <vertical3d/src/control/RenderView.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/render/Batch.h>
#include <vertical3d/src/selection/ChosenCurveKey.h>
#include <vertical3d/src/selection/ChosenKeys.h>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::app {

/**
 * Every class of commands the editor registers, made from the parts they read. The controller
 * registers its commands through one, and so does a test that runs every command a script can
 * run.
 *
 * Each command a script can run acts, or refuses with a notice, when the parts are made with no
 * window. The places then hold no layout, views or pointer, and there is no render view, file
 * dialog or prompt. The batch is made with the document, window or not.
 **/
class CommandSet final {
 public:
    /**
     * What the commands read. Each is read when a command runs, so it may be made after the
     * commands are registered.
     **/
    struct Parts final {
        const Reporter& reporter;
        // the windows' areas and the active view, which start() makes
        Places& places;
        const Tools& tools;
        const boost::shared_ptr<document::Document>& document;
        const boost::shared_ptr<control::Playback>& playback;
        // the keys chosen in every timeline editor
        const boost::shared_ptr<selection::ChosenKeys>& keys;
        // the key chosen in every graph editor
        const boost::shared_ptr<selection::ChosenCurveKey>& curveKey;
        // the user's settings, or null when there are none, as in a test
        const boost::shared_ptr<v3d::engine::Settings>& settings;
        // the camera profiles a view can show
        const boost::shared_ptr<v3d::engine::CameraProfiles>& profiles;
        const boost::shared_ptr<control::RenderView>& renderView;
        // what renders a batch of frames, which is made with the document
        const boost::shared_ptr<render::Batch>& batch;
        const boost::shared_ptr<v3d::ui::shell::FileDialog>& dialog;
        const boost::shared_ptr<v3d::ui::shell::Prompt>& prompt;
    };

    explicit CommandSet(const Parts& parts);

    // the figures, the workspaces and the project's files hold the file choice, and the files the
    // workspaces, by their addresses
    CommandSet(const CommandSet&) = delete;
    CommandSet& operator=(const CommandSet&) = delete;
    CommandSet(CommandSet&&) = delete;
    CommandSet& operator=(CommandSet&&) = delete;
    ~CommandSet() = default;

    /**
     * Register every command of every class.
     **/
    void registerCommands(CommandTable* table);

    /**
     * @return the commands that change the document, which restore the user's setting of new keys
     **/
    const EditCommands& edits() const noexcept;

    /**
     * @return the Render menu's commands, which restore how many frames a batch renders at once
     **/
    const RenderCommands& renders() const noexcept;

    /**
     * @return which workspace the editor shows
     **/
    project::WorkspaceSwitcher& workspaces() noexcept;
    const project::WorkspaceSwitcher& workspaces() const noexcept;

    /**
     * @return the project's files, which ask before unsaved changes are lost
     **/
    const project::Files& files() const noexcept;

    /**
     * @return what asks the user for a file, for a panel that needs one
     **/
    const project::FileChoice& choice() const noexcept;

 private:
    EditCommands edits_;
    MaterialCommands materials_;
    deform::DeformerCommands deformers_;
    deform::SkinCommands skins_;
    deform::BlendCommands blends_;
    deform::LatticeCommands lattices_;
    deform::WrapCommands wraps_;
    constraint::ConstraintCommands constraints_;
    rig::JointCommands joints_;
    rig::ChainCommands chains_;
    rig::WeightCommands weights_;
    rig::BrushCommands brush_;
    ToolCommands tools_;
    ViewCommands views_;
    AreaCommands areas_;
    project::FileChoice choice_;
    rig::FigureCommands figures_;
    rig::MeshCommands meshes_;
    rig::OutlineCommands outlines_;
    rig::FigureSkinCommands figureSkins_;
    rig::OrderCommands orders_;
    rig::ImageCommands images_;
    project::WorkspaceSwitcher workspaces_;
    project::Files files_;
    PlaybackCommands playback_;
    RenderCommands render_;
};

};  // namespace v3d::editor::app
