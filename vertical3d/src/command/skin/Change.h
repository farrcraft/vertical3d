/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/weight/Spread.h>
#include <api/type/Failure.h>
#include <vertical3d/src/command/Command.h>
#include <vertical3d/src/command/Deform.h>
#include <vertical3d/src/command/weight/Change.h>
#include <vertical3d/src/scene/deform/Skinning.h>
#include <vertical3d/src/scene/item/Joint.h>
#include <vertical3d/src/scene/Scene.h>

#include <expected>
#include <string>
#include <vector>

#include "Held.h"

#include <boost/shared_ptr.hpp>

namespace v3d::editor::command::skin {

/**
 * A change to what one skin of a mesh item follows, with the weights that binding it makes.
 *
 * It holds the item's whole stack from before the change and from after it. The weights belong to
 * the geometry, so every item that shows it sees them.
 *
 * Each function that makes a change leaves the scene as it is, and redo() makes the change. The
 * skin is the deformer that the subject names, or, with an empty name, the item's only one. A
 * joint is one of the scene's, and never a 2D joint.
 **/
class Change final : public Command {
 public:
    /**
     * A change to make, or why there is none. A change that changes nothing is empty().
     **/
    using Made = std::expected<boost::shared_ptr<Change>, v3d::type::Failure>;

    /**
     * Which skin of which item a change is to.
     **/
    using Subject = Deform::Subject;

    using Joints = std::vector<boost::shared_ptr<scene::item::Joint>>;

    /**
     * Bind a skin to joints as they and the mesh stand at the current frame, so the mesh is there
     * as it was modelled. The skin then follows these joints and no other.
     *
     * An item with no skin is given one, to run after its other deformers. A joint the skin follows
     * already keeps its weight groups, and any other has the group of its name, which is added when
     * the geometry does not have it. A point in none of these groups is weighed by weighByJoints().
     * One that no joint reaches stays in none of them, and does not move. Every other weight stays
     * as it is, those in the groups of other skins too.
     *
     * @param joints one that is given twice is bound once
     * @param spread how distances from the joints become weights
     **/
    [[nodiscard]] static Made bind(const Subject& subject, const Joints& joints, const v3d::brep::weight::Spread& spread = {});

    /**
     * Take every joint from a skin, so it moves nothing. It keeps its place in the stack and its
     * method, and the geometry keeps its weights.
     **/
    [[nodiscard]] static Made unbind(const Subject& subject);

    /**
     * Give a weight group of the item's geometry a joint to follow. It is bound where the joint
     * was when the skin was bound to it, or, for a joint the skin does not follow yet, as it stands
     * at the current frame.
     *
     * @param joint the joint, or an empty pointer for the group to follow none
     **/
    [[nodiscard]] static Made map(const Subject& subject, const std::string& group, const boost::shared_ptr<scene::item::Joint>& joint);

    /**
     * Choose how a skin blends its joints.
     **/
    [[nodiscard]] static Made blend(const Subject& subject, scene::deform::Skinning::Method method);

    void undo() override;
    void redo() override;
    std::string name() const override;

    /**
     * @return whether the change changes nothing
     **/
    bool empty() const;

    /**
     * @return what the change did, in words, or that it changes nothing
     **/
    const std::string& said() const noexcept;

 private:
    Change(const Subject& subject, const std::string& name);

    /**
     * The start of a change to the skin a subject names.
     *
     * @param name what the change is called, which begins a refusal
     * @param adds whether an item with no skin is given one when the subject names none
     **/
    static Made begun(const Subject& subject, const std::string& name, bool adds);

    /**
     * Add a skin that follows nothing to the stack the change leaves. Its id is the document's
     * next, which bind() takes from the scene once nothing is refused.
     **/
    void addSkin();

    /**
     * @return the skin the change is to, as the change leaves it
     **/
    const scene::deform::Deformer& skin() const;

    /**
     * Give the skin what it is to follow after the change.
     **/
    void follow(const scene::deform::Skinning& skinning, const std::string& said);

    boost::shared_ptr<scene::Scene> scene_;
    std::string deformer_;
    std::string name_;
    std::string said_;
    Held held_;
    // the weights binding makes, or nothing when it makes none
    boost::shared_ptr<weight::Change> weights_;
};

};  // namespace v3d::editor::command::skin
