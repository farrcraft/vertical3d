/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/material/Id.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>

#include <expected>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "Command.h"

#include <boost/shared_ptr.hpp>

namespace v3d::editor::command {

/**
 * A change to which materials meshes wear: a material assigned to whole items or to some of their
 * faces, or a material slot renamed or removed.
 *
 * A geometry holds the slots and the slot each face is in, and each item holds the material of each
 * slot. An assignment changes the items it is given and no other: an item that shares their
 * geometry wears what it did, on every face.
 *
 * The command holds the slots and the attributes of each geometry it changes, and the materials of
 * each item, from before the change and from after it. Undo and redo put either back whole. No
 * part is renumbered, so the component selection is kept.
 *
 * Each function that makes a command leaves the scene as it is. redo() makes the change.
 **/
class Look final : public Command {
 public:
    /** A geometry's slots, and its attributes, which hold the slot each face is in. **/
    struct Slots {
        std::vector<std::string> names;
        v3d::brep::Attributes attributes;
    };

    /** One geometry, and its slots before the change and after it. **/
    struct Geometry {
        boost::shared_ptr<v3d::brep::BRep> mesh;
        Slots before;
        Slots after;
    };

    /** One item, and the material of each slot before the change and after it. **/
    struct Wearer {
        boost::shared_ptr<scene::item::Mesh> item;
        scene::item::Mesh::Mapping before;
        scene::item::Mesh::Mapping after;
    };

    /** A slot of a geometry, by the name it has, and the name to give it. **/
    struct Renaming {
        std::string slot;
        std::string name;
    };

    /**
     * A command, which may change nothing, or why the change cannot be made.
     **/
    using Made = std::expected<boost::shared_ptr<Look>, v3d::type::Failure>;

    /**
     * Give each mesh item among some items a material on every face.
     *
     * Every slot of the geometry has the material on the item, and every face stays in its slot.
     * Faces in no slot, and a geometry with no slots, are given a new one named for the material,
     * which has none on the other items that share the geometry.
     *
     * @param material the material's id, or the nil id to take every slot's material off the items
     * @return the command, or why there is none: no item is a mesh, the scene has no such material,
     *         or a geometry's MATERIAL attribute is not an Int on faces
     **/
    [[nodiscard]] static Made assign(const boost::shared_ptr<scene::Scene>& scene, const scene::Items& items, const v3d::material::Id& material);

    /**
     * Give the selected faces of each selected mesh item a material.
     *
     * The faces that came from one slot move together. They go into the first slot that has the
     * material on the item, and on each other item that shares the geometry has what the faces wore
     * there. With no such slot, a slot that held no other face stays and has the material on the
     * item. Otherwise the faces go into a new slot, named for the material.
     *
     * @param material the material's id, or the nil id to leave the faces with none
     * @return the command, or why there is none: no face is selected, the scene has no such
     *         material, or a geometry's MATERIAL attribute is not an Int on faces
     **/
    [[nodiscard]] static Made assignFaces(const boost::shared_ptr<scene::Scene>& scene, const v3d::material::Id& material);

    /**
     * Give a slot of an item's geometry another name, made unique among the slots as
     * Scene::unused() makes it. Each item that shares the geometry keeps the slot's material.
     *
     * @return the command, or why there is none: the geometry has no such slot, or the name is
     *         empty
     **/
    [[nodiscard]] static Made renameSlot(const boost::shared_ptr<scene::Scene>& scene, const boost::shared_ptr<scene::item::Mesh>& item,
        const Renaming& renaming);

    /**
     * Take a slot out of an item's geometry. Its faces are then in no slot, and each item that
     * shares the geometry drops the slot's material.
     *
     * @return the command, or why there is none: the geometry has no such slot, or its MATERIAL
     *         attribute is not an Int on faces
     **/
    [[nodiscard]] static Made removeSlot(const boost::shared_ptr<scene::Scene>& scene, const boost::shared_ptr<scene::item::Mesh>& item,
        const std::string& slot);

    /**
     * @param what what to call the change, such as "assign material"
     **/
    Look(const std::vector<Geometry>& geometries, const std::vector<Wearer>& wearers, const std::string& what);

    void undo() override;
    void redo() override;
    std::string name() const override;

    /**
     * @return whether the command changes nothing, since everything given is as it was asked
     **/
    bool empty() const noexcept;

 private:
    /**
     * A change as it is worked out, on copies of the geometries and the items' materials.
     **/
    class Draft final {
     public:
        explicit Draft(const boost::shared_ptr<scene::Scene>& scene);

        /**
         * The copy of an item's geometry, made the first time it is asked for.
         **/
        v3d::brep::BRep& geometry(const scene::item::Mesh& item);

        /**
         * The copy of an item's materials, made the first time it is asked for.
         **/
        scene::item::Mesh::Mapping& materials(const boost::shared_ptr<scene::item::Mesh>& item);

        /**
         * Give an item a material on every face, as Look::assign() does.
         * @param name what a new slot is named for
         **/
        [[nodiscard]] std::expected<void, v3d::type::Failure> dress(const boost::shared_ptr<scene::item::Mesh>& item,
            const v3d::material::Id& material, const std::string& name);

        /**
         * Give an item a material on faces that are all in one slot, or all in none, as
         * Look::assignFaces() does.
         * @param from the slot the faces are in, or nothing
         * @param name what a new slot is named for
         **/
        [[nodiscard]] std::expected<void, v3d::type::Failure> dress(const boost::shared_ptr<scene::item::Mesh>& item,
            const std::vector<v3d::brep::Index>& faces, const std::optional<v3d::brep::Index>& from, const v3d::material::Id& material,
            const std::string& name);

        /**
         * @return the command that makes the change
         **/
        boost::shared_ptr<Look> made(const std::string& what) const;

     private:
        /** One geometry of the scene's, and its copy. **/
        struct Copied {
            boost::shared_ptr<v3d::brep::BRep> mesh;
            boost::shared_ptr<v3d::brep::BRep> copy;
        };

        /**
         * The material a slot has on an item so far, or the nil id for no slot.
         **/
        v3d::material::Id worn(const boost::shared_ptr<scene::item::Mesh>& item, const std::optional<v3d::brep::Index>& slot);

        /**
         * Whether faces can go from one slot into another and each other item that shares the
         * geometry still wear on them what it did.
         **/
        bool keeps(const boost::shared_ptr<scene::item::Mesh>& item, const std::optional<v3d::brep::Index>& from,
            const std::optional<v3d::brep::Index>& to);

        /**
         * Give a slot a material on an item, or none.
         **/
        void give(const boost::shared_ptr<scene::item::Mesh>& item, v3d::brep::Index slot, const v3d::material::Id& material);

        /**
         * Put faces into a new slot, which has a material on the item. On each other item that
         * shares the geometry it has the material of the slot the faces came from.
         **/
        [[nodiscard]] std::expected<void, v3d::type::Failure> separate(const boost::shared_ptr<scene::item::Mesh>& item,
            const std::vector<v3d::brep::Index>& faces, const std::optional<v3d::brep::Index>& from, const v3d::material::Id& material,
            const std::string& name);

        boost::shared_ptr<scene::Scene> scene_;
        // by the scene's geometry, and by the item
        std::map<const v3d::brep::BRep*, Copied> geometries_;
        std::map<const scene::item::Mesh*, Wearer> wearers_;
    };

    /**
     * What a new slot is named for: the material's name, or "Slot" for the nil id.
     * @return the name, or a failure when the scene has no such material
     **/
    static std::expected<std::string, v3d::type::Failure> nameFor(const scene::Scene& scene, const v3d::material::Id& material);

    /**
     * What an assignment is called.
     **/
    static std::string called(const v3d::material::Id& material);

    /**
     * The place of a slot in an item's geometry.
     **/
    static std::expected<v3d::brep::Index, v3d::type::Failure> placeOf(const boost::shared_ptr<scene::item::Mesh>& item, const std::string& slot);

    /**
     * Put slots and attributes in a geometry, and count the change.
     **/
    static void put(v3d::brep::BRep* mesh, const Slots& slots);

    std::vector<Geometry> geometries_;
    std::vector<Wearer> wearers_;
    std::string what_;
};

};  // namespace v3d::editor::command
