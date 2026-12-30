/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/ui/Immediate.h>
#include <vertical3d/src/command/Deform.h>
#include <vertical3d/src/control/deform/Parts.h>
#include <vertical3d/src/scene/deform/Deformer.h>
#include <vertical3d/src/tool/WeightBrush.h>

#include <string>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::control::rig {

/**
 * The rows of what a skin follows, under its row in the list of a mesh's deformers.
 **/
class SkinRows final {
 public:
    using Subject = command::Deform::Subject;

    explicit SkinRows(const deform::Parts& parts);

    /**
     * Leave the groups this brush has locked as they are when weights are made. Without it none is
     * locked.
     **/
    void brush(const boost::shared_ptr<const tool::WeightBrush>& brush);

    /**
     * Draw how a skin blends its joints, and a list of the skeletons it can be bound to. Under
     * them are buttons that bind it again, unbind it and make its weights, then each weight group
     * of the mesh with the joint it follows.
     *
     * @param subject the mesh item, and the skin by its name
     * @param listed read and written - whether the groups show
     **/
    void draw(v3d::ui::Immediate* ui, const Subject& subject, const scene::deform::Deformer& skin, bool* listed) const;

    /**
     * Draw a list of the scene's skeletons, each by the name of its topmost joint. A choice binds
     * the skin to every joint of that one. A scene with no joint shows no list.
     **/
    void bindTo(v3d::ui::Immediate* ui, const std::string& label, const Subject& subject) const;

 private:
    void buttons(v3d::ui::Immediate* ui, const Subject& subject, const scene::deform::Deformer& skin) const;
    void groups(v3d::ui::Immediate* ui, const Subject& subject, const scene::deform::Deformer& skin, bool* listed) const;

    deform::Parts parts_;
    boost::shared_ptr<const tool::WeightBrush> brush_;
};

};  // namespace v3d::editor::control::rig
