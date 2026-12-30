/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/command/Command.h>
#include <vertical3d/src/scene/item/flat/Figure.h>

#include <string>

#include <boost/shared_ptr.hpp>

/**
 * The changes to how a figure takes light.
 **/
namespace v3d::editor::command::figure::light {

/**
 * Has the scene's lights light a figure in a render, or has the figure show its own colours.
 **/
class Lit final : public Command {
 public:
    Lit(const boost::shared_ptr<scene::item::flat::Figure>& figure, bool lit);

    void undo() override;
    void redo() override;
    std::string name() const override;

    /**
     * @return whether the figure is as it was asked to be already
     **/
    bool empty() const noexcept;

 private:
    boost::shared_ptr<scene::item::flat::Figure> figure_;
    bool before_;
    bool after_;
};

};  // namespace v3d::editor::command::figure::light
