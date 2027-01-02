/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/ui/Immediate.h>
#include <vertical3d/src/command/weight/Change.h>
#include <vertical3d/src/control/shading/NameField.h>

#include <string>

#include "Parts.h"

namespace v3d::editor::control::rig {

/**
 * The list of a mesh's weight groups.
 **/
class GroupRows final {
 public:
    explicit GroupRows(const Parts& parts);

    /**
     * Draw the groups in their order, each with a lock at its end. The chosen one is the group the
     * views show and a brush paints, and a click on a row chooses it. Under them are the name of
     * the chosen one, a button that takes it out and one that adds a group.
     *
     * A lock is on a group's name, and the brush holds it. It follows a name that is changed here.
     *
     * Each row of a figure's mesh names the joint its group follows, or None. A button under them
     * weighs the selected points again by the joints, or every point when none is selected.
     *
     * @param subject the mesh, whose weights are its own
     **/
    void draw(v3d::ui::Immediate* ui, const command::weight::Change::Subject& subject);

 private:
    using Subject = command::weight::Change::Subject;

    /**
     * What a row shows of a group beside its name.
     **/
    struct Look final {
        std::string label;      /**< what the row says **/
        bool chosen = false;
    };

    /**
     * Draw one group.
     **/
    void row(v3d::ui::Immediate* ui, const std::string& group, const Look& look) const;

    /**
     * Add a group, and choose it.
     **/
    void add(const Subject& subject) const;

    /**
     * Give a group another name, and choose and lock it as it was.
     **/
    void rename(const Subject& subject, const std::string& group, const std::string& name) const;

    /**
     * Take a group out, and choose the one that is then in its place.
     **/
    void remove(const Subject& subject, const std::string& group) const;

    /**
     * Weigh points of a figure's mesh by the joints it is bound to, and leave the locked groups.
     **/
    void weigh(const Subject& subject) const;

    Parts parts_;
    shading::NameField name_;
};

};  // namespace v3d::editor::control::rig
