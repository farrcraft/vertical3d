/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/material/Id.h>
#include <api/material/textures/Set.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>

#include <expected>
#include <string>

#include "Command.h"
#include "Look.h"
#include "Material.h"

#include <boost/shared_ptr.hpp>

namespace v3d::editor::command {

/**
 * A texture set read into a material, new or the scene's own, and the material given to the meshes
 * that are to wear it, as one change.
 **/
class TextureSet final : public Command {
 public:
    /**
     * A command, which may change nothing, or why the change cannot be made.
     **/
    using Made = std::expected<boost::shared_ptr<TextureSet>, v3d::type::Failure>;

    /**
     * What a set is read into: a material of the scene, or the nil id for a new one of the set's
     * name. Each mesh item among the wearers is given it on every face, and with no wearers none
     * is.
     **/
    struct Target {
        v3d::material::Id material{};
        scene::Items wearers{};
    };

    /**
     * Read a set into a material, as material::textures::apply() does. The scene is left as it is,
     * and redo() makes the change.
     *
     * @return the command, or why there is none. The scene has to have the material, and its
     *         surface to be OpenPBR Surface. A set that would give it a new fault is refused, and
     *         so are wearers with no mesh among them
     **/
    [[nodiscard]] static Made read(const boost::shared_ptr<scene::Scene>& scene, const v3d::material::textures::Set& set, const Target& target);

    /**
     * @param look what gives the material to the wearers, or empty for none
     **/
    TextureSet(const boost::shared_ptr<Material>& material, const boost::shared_ptr<Look>& look);

    void undo() override;
    void redo() override;
    std::string name() const override;

    /**
     * @return whether the command changes nothing, since the material holds the set already and
     *         each wearer wears it
     **/
    bool empty() const;

    /**
     * @return the id of the material the set is read into
     **/
    v3d::material::Id material() const noexcept;

 private:
    boost::shared_ptr<Material> material_;
    boost::shared_ptr<Look> look_;
};

};  // namespace v3d::editor::command
