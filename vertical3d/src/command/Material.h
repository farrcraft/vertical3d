/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/material/Id.h>
#include <api/material/Input.h>
#include <api/material/Material.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/Scene.h>

#include <cstdint>
#include <expected>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "Command.h"

#include <boost/shared_ptr.hpp>

namespace v3d::editor::command {

/**
 * A change to one of the scene's materials: one made, duplicated, renamed or deleted, or an input
 * set on it.
 *
 * The command holds the whole material from before the change and from after it, and undo and redo
 * put either in the scene. A material keeps its id through every one of them, so whatever names it
 * by its id names it again after an undo. The slots of the mesh items that had a deleted material
 * have none, and have it again after an undo.
 *
 * Each function that makes a command leaves the scene as it is. redo() makes the change.
 **/
class Material final : public Command {
 public:
    /**
     * A material as the scene holds it, or an empty pointer for none.
     **/
    using Held = boost::shared_ptr<const v3d::material::Material>;

    /**
     * A material from before a change and from after it. Before is empty for a material the change
     * makes, and after is empty for one it deletes. When both are given they have one id.
     **/
    struct Change {
        Held before{};
        Held after{};
    };

    /**
     * A command, which may change nothing, or why the change cannot be made.
     **/
    using Made = std::expected<boost::shared_ptr<Material>, v3d::type::Failure>;

    /**
     * Where an input is in a material: on the shader of one of its terminals, or on a pattern
     * node, and by its name there.
     **/
    struct Address {
        enum class Owner : std::uint8_t { Surface, Displacement, Volume, Node };

        Owner owner = Owner::Surface;
        std::string node{};    /**< the node's name, when the owner is a node **/
        std::string input{};

        bool operator==(const Address&) const = default;
    };

    /**
     * A new material, whose surface is OpenPBR Surface with no input set.
     * @param name what it is called, made unique as Scene::available() makes it
     **/
    static boost::shared_ptr<Material> create(const boost::shared_ptr<scene::Scene>& scene, const std::string& name);

    /**
     * A copy of a material, with an id of its own and the next free name after the original's.
     **/
    [[nodiscard]] static Made duplicate(const boost::shared_ptr<scene::Scene>& scene, const v3d::material::Id& id);

    /**
     * Give a material a name, made unique as Scene::available() makes it.
     **/
    [[nodiscard]] static Made rename(const boost::shared_ptr<scene::Scene>& scene, const v3d::material::Id& id, const std::string& name);

    /**
     * Take a material out of the scene.
     **/
    [[nodiscard]] static Made remove(const boost::shared_ptr<scene::Scene>& scene, const v3d::material::Id& id);

    /**
     * Set what feeds one input, or with no input, clear it so it takes its definition's default.
     *
     * It is refused when the material has no such shader or node, and as change() refuses it.
     **/
    [[nodiscard]] static Made set(const boost::shared_ptr<scene::Scene>& scene, const v3d::material::Id& id, const Address& address,
        const std::optional<v3d::material::Input>& input);

    /**
     * A change of a material the scene holds into another with the same id.
     *
     * It is refused when it would give the material a fault it does not have, as
     * material::check() finds them. A material with pattern nodes is held to MaterialX's
     * definitions too, as materialx::check() does.
     *
     * @param what what to call the change
     **/
    [[nodiscard]] static Made change(const boost::shared_ptr<scene::Scene>& scene, const Held& held, const v3d::material::Material& changed,
        const std::string& what);

    /**
     * The inputs an address is among, or null when the material has no such shader or node.
     **/
    static std::map<std::string, v3d::material::Input>* inputsOf(v3d::material::Material* material, const Address& address);

    /**
     * What an address is on, as a refusal names it.
     **/
    static std::string ownerOf(const Address& address);

    /**
     * @param change the material at both ends of the change
     * @param what what to call the change, such as "rename material"
     **/
    Material(const boost::shared_ptr<scene::Scene>& scene, const Change& change, const std::string& what);

    void undo() override;
    void redo() override;
    std::string name() const override;

    /**
     * @return whether the command changes nothing, since the material is already as it was asked
     *         to be
     **/
    bool empty() const;

    /**
     * @return the id of the material the command changes
     **/
    v3d::material::Id id() const noexcept;

 private:
    /**
     * Take the scene from what a change has before to what it has after.
     **/
    void apply(const Change& change);

    boost::shared_ptr<scene::Scene> scene_;
    Change change_;
    std::string what_;
    // the slots that had the material when the command last took it out of the scene
    std::vector<scene::Scene::Worn> worn_;
};

};  // namespace v3d::editor::command
