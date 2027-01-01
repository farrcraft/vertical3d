/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/type/Failure.h>
#include <vertical3d/src/command/Command.h>
#include <vertical3d/src/command/figure/Change.h>
#include <vertical3d/src/command/skin/Held.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>

#include <expected>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "Target.h"

#include <boost/shared_ptr.hpp>

/**
 * The commands that change a mesh's weight groups and the weights of its points.
 **/
namespace v3d::editor::command::weight {

/**
 * A change to the weight groups of a mesh's geometry, or to the weights of its points. The mesh is
 * an item, or one of a figure.
 *
 * An item's groups belong to the geometry, so every item that shows it sees the change. The
 * command holds the names of the groups and the attributes, which hold the weights, from before the
 * change and from after it. Undo and redo put either back whole. A figure's mesh is given a changed
 * copy of its geometry, by a figure::Change that this command holds. The meshes linked to it see
 * the change.
 *
 * No part is renumbered, so the component selection is kept. A skin names the groups it follows,
 * and so do the binds of a figure's mesh. A change that renames or removes a group therefore
 * changes those that name it too.
 *
 * The functions of Groups.h and Points.h, and skin::automatic(), make one. Each leaves the scene as
 * it is, and redo() makes the change.
 **/
class Change final : public Command {
 public:
    /**
     * A change to make, or why there is none. A change that changes nothing is empty().
     **/
    using Made = std::expected<boost::shared_ptr<Change>, v3d::type::Failure>;

    /**
     * The mesh a change is to, and the scene it is in.
     **/
    using Subject = Target;

    /**
     * A geometry's weight groups, and its attributes, which hold the weights.
     **/
    struct Weights final {
        std::vector<std::string> groups;
        v3d::brep::Attributes attributes;

        bool operator==(const Weights& other) const = default;
    };

    /**
     * Change a copy of the geometry.
     * @return what the change did, in words, or why there is none
     **/
    using Edit = std::function<std::expected<std::string, v3d::type::Failure>(v3d::brep::BRep* mesh)>;

    /**
     * What a joint that follows a group follows once the change is made.
     * @return the name of its group then, or nothing when it follows none
     **/
    using Follow = std::function<std::optional<std::string>(const std::string& group)>;

    /**
     * Make a change, by what an edit does to a copy of the geometry. The edit changes no part of
     * it.
     *
     * @param name what the change is called, which begins a refusal
     * @param follow what becomes of the joints that follow the groups, asked once the edit is done.
     *        They are bound to the figure's mesh, or by a skin of an item that shows the geometry.
     *        Empty when the change leaves them as they are
     **/
    [[nodiscard]] static Made make(const Subject& subject, const std::string& name, const Edit& edit, const Follow& follow = {});

    /**
     * @return a change of a figure that changes the weights of one of its meshes, as a change of
     *         weights, or why there is none
     **/
    [[nodiscard]] static Made of(const figure::Change::Made& made);

    /**
     * @return the place of a group in an item's geometry, by its name, or why there is none
     **/
    [[nodiscard]] static std::expected<v3d::brep::Index, v3d::type::Failure> placeOf(const scene::item::Mesh& item, const std::string& group);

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

    /**
     * Add to what said() gives, such as what the change could not do.
     **/
    void also(const std::string& more);

 private:
    Change(const Subject& subject, const std::string& name);
    explicit Change(const boost::shared_ptr<figure::Change>& part);

    /**
     * Make a change to a figure's mesh.
     **/
    static Made ofPart(const figure::Change::Subject& subject, const std::string& name, const Edit& edit, const Follow& follow);

    /**
     * Give the geometry some weights.
     **/
    void put(const Weights& weights) const;

    boost::shared_ptr<scene::Scene> scene_;
    boost::shared_ptr<v3d::brep::BRep> mesh_;
    std::string name_;
    std::string said_;
    Weights before_;
    Weights after_;
    std::vector<skin::Held> skins_;
    boost::shared_ptr<figure::Change> part_;        // the whole change, when it is to a figure's mesh
};

};  // namespace v3d::editor::command::weight
