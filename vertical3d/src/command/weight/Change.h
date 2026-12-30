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
#include <vertical3d/src/command/skin/Held.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>

#include <expected>
#include <functional>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>

/**
 * The commands that change a mesh's weight groups and the weights of its points.
 **/
namespace v3d::editor::command::weight {

/**
 * A change to the weight groups of a mesh item's geometry, or to the weights of its points.
 *
 * The groups belong to the geometry, so every item that shows it sees the change. The command holds
 * the names of the groups and the attributes, which hold the weights, from before the change and
 * from after it. Undo and redo put either back whole. No part is renumbered, so the component
 * selection is kept. A skin names the groups it follows, so a change that renames or removes a
 * group also changes every skin of those items that names it.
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
     * The mesh item whose geometry a change is to, and the scene it is in.
     **/
    struct Subject final {
        boost::shared_ptr<scene::Scene> scene;
        boost::shared_ptr<scene::item::Mesh> mesh;
    };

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
     * Make a change, by what an edit does to a copy of the geometry. The edit changes no part of
     * it.
     *
     * @param name what the change is called, which begins a refusal
     * @param skins what the change does to each skin of each item that shows the geometry, once the
     *        edit is done. Empty when it leaves them as they are
     **/
    [[nodiscard]] static Made make(const Subject& subject, const std::string& name, const Edit& edit, const skin::Edit& skins = {});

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
};

};  // namespace v3d::editor::command::weight
