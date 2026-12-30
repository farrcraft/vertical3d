/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/BRep.h>
#include <api/type/Failure.h>
#include <vertical3d/src/command/Command.h>
#include <vertical3d/src/command/Deform.h>
#include <vertical3d/src/command/skin/Held.h>
#include <vertical3d/src/scene/deform/Deformer.h>
#include <vertical3d/src/scene/deform/Stack.h>
#include <vertical3d/src/scene/deform/Targets.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>

#include <expected>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>

/**
 * The changes to a mesh item's blend shapes, and to the targets of its geometry that they add.
 **/
namespace v3d::editor::command::blend {

/**
 * A change to the blend shapes of a mesh item, or to the targets of its geometry.
 *
 * The targets belong to the geometry, so every item that shows it can blend with them. Each item
 * has the weights, in its own deformers. The command holds the geometry from before the change and
 * from after it, and the whole stack of each item it changes, and undo and redo put either back. No
 * part is renumbered, so the component selection is kept. A deformer taken out takes the curves of
 * its numbers with it, and undo puts them back.
 *
 * Each function that makes a change leaves the scene as it is, and redo() makes the change.
 **/
class Change final : public Command {
 public:
    /**
     * A change to make, or why there is none. A change that changes nothing is empty().
     **/
    using Made = std::expected<boost::shared_ptr<Change>, v3d::type::Failure>;

    /**
     * The mesh item a change is to. Its deformer is read by use() alone.
     **/
    using Subject = Deform::Subject;

    /** A target of a geometry, by the name it has, and the name to give it. **/
    struct Renaming final {
        std::string target;
        std::string name;
    };

    /**
     * Hold the shape the item's geometry has now, in place of any it held, so that an edit made
     * after can become a target.
     **/
    [[nodiscard]] static Made hold(const Subject& subject);

    /**
     * Let go of the held shape. The points stay where they are.
     **/
    [[nodiscard]] static Made release(const Subject& subject);

    /**
     * Make a target of what an edit did since the shape was held, and give the item a blend shape
     * that adds it with a weight of 1. The points go back to the held shape, which is let go of.
     * The item looks as it did. Any other item that shows the geometry loses the edit.
     *
     * The blend shape runs after the item's other blend shapes that come first in its stack, and
     * before every other deformer, since a target is measured from the points as the item holds
     * them.
     *
     * @param name what the target is called, or empty for "Target". A name another has takes a
     *        number, as Scene::unused() gives it
     * @return the change, or why there is none: no shape is held, or no point has moved since
     **/
    [[nodiscard]] static Made add(const Subject& subject, const std::string& name);

    /**
     * Make a target of the shape another mesh item shows at the current frame, and give the item a
     * blend shape that adds it, as add() does, with a weight of 0. Each point's offset is between
     * where the two items have it in their own spaces, so where the items stand does not matter.
     *
     * @param name what the target is called, or empty for the source's name
     * @return the change, or why there is none: the two do not have the same faces of the same
     *         points, or no point of them differs
     **/
    [[nodiscard]] static Made from(const Subject& subject, const boost::shared_ptr<scene::item::Mesh>& source, const std::string& name);

    /**
     * Have a blend shape of the item add a target its geometry has. With no deformer named, the
     * item is given a blend shape as from() gives one.
     **/
    [[nodiscard]] static Made use(const Subject& subject, const std::string& target);

    /**
     * Give a target another name, made unique as add() makes it. Every blend shape that adds it
     * goes on doing so.
     **/
    [[nodiscard]] static Made rename(const Subject& subject, const Renaming& renaming);

    /**
     * Take a target out of the geometry, and every blend shape that adds it out of the items that
     * show the geometry.
     **/
    [[nodiscard]] static Made remove(const Subject& subject, const std::string& target);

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
    /**
     * The geometry before the change and after it.
     **/
    struct Shapes final {
        v3d::brep::BRep::Snapshot before;
        v3d::brep::BRep::Snapshot after;
    };

    /**
     * An item whose deformers change, with the curves of those that go.
     **/
    struct Bent final {
        skin::Held stack;
        scene::Curves curves{};
    };

    Change(const Subject& subject, const std::string& name);

    /**
     * The start of a change to a mesh of the scene.
     *
     * @param name what the change is called, which begins a refusal
     **/
    static Made begun(const Subject& subject, const std::string& name);

    /**
     * Refuse the change.
     **/
    std::unexpected<v3d::type::Failure> refuse(const std::string& reason) const;

    /**
     * Add a target to the geometry, and a blend shape that adds it to the item.
     *
     * @param mesh the geometry as the change is to leave it, but for the target
     * @param wanted the target's name, which is made unique
     **/
    std::expected<void, v3d::type::Failure> addTarget(v3d::brep::BRep* mesh, const std::string& wanted, const scene::deform::PerPoint& offsets, float weight);

    /**
     * Give the item a blend shape that adds a target.
     **/
    void addBlend(const std::string& target, float weight);

    /**
     * Take the geometry as the change is to leave it.
     **/
    void leave(const v3d::brep::BRep& mesh);

    /**
     * Change the stack of each item that shows the geometry, by what an edit does to each blend
     * shape that adds a target.
     **/
    void change(const std::string& target, const std::function<void(scene::deform::Stack* stack, const scene::deform::Deformer& blend)>& edit);

    Subject subject_;
    boost::shared_ptr<v3d::brep::BRep> mesh_;
    std::string name_;
    std::string said_;
    // nothing when the geometry stays as it is
    std::optional<Shapes> shapes_;
    std::vector<Bent> items_;
};

};  // namespace v3d::editor::command::blend
