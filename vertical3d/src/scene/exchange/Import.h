/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/Curve.h>
#include <api/interchange/Scene.h>
#include <api/material/Material.h>
#include <vertical3d/src/scene/deform/Skinning.h>
#include <vertical3d/src/scene/image/File.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

#include "Into.h"

/**
 * A scene made from an interchange scene, and an interchange scene made from one.
 **/
namespace v3d::editor::scene::exchange {

/**
 * The items and the materials a file's scene becomes, with the items' hierarchy and their curves,
 * ready to be put into a scene.
 *
 * items, parents and curves run in step. An item's parent is an index into items, always an
 * earlier one, or none for an item at the top.
 *
 * A mesh item names the materials it wears by their ids. A texture of a material names a file by
 * its whole path, or an image the interchange scene holds by the image's name.
 **/
struct Import final {
    /**
     * The skin of one mesh item, whose geometry has the weight groups it binds.
     *
     * An item has no document id until a scene gives it one. joints has the place in items of the
     * joint of each bind, and the binds' own joints are 0.
     **/
    struct Skin final {
        std::size_t item = 0;   /**< the mesh item's place in items **/
        std::vector<std::size_t> joints;
        deform::Skinning skinning;
    };

    /**
     * One blend shape of a mesh item: the target of its geometry that it adds, and the weight,
     * whose curve is empty when it is not keyed.
     **/
    struct Blend final {
        std::string target;
        float weight = 0.0F;
        v3d::animation::Curve curve{};
    };

    /**
     * The blend shapes of one mesh item, in the order they run. A skin of the item runs after them.
     **/
    struct Shape final {
        std::size_t item = 0;   /**< the mesh item's place in items **/
        std::vector<Blend> blends{};
    };

    /**
     * One 2D joint of a figure, and the name its rig has it by.
     **/
    struct Joint final {
        std::size_t item = 0;   /**< its place in items **/
        std::string name;
    };

    /**
     * What one figure item holds beside its joints.
     *
     * Nothing has a document id until a scene gives it one. A joint is named by its place in items
     * plus one, and an image by its part's number in pictures. The slots, attachments and skins
     * have ids that no two of the figure's share.
     **/
    struct Figure final {
        std::size_t item = 0;   /**< the figure item's place in items **/
        std::vector<Joint> joints{};
        item::flat::Setup setup{};
    };

    /**
     * An image file the figures show. Its path is the texture as the rig names it, which is a whole
     * path or the name of an image of the interchange scene. Its parts have ids that no other part
     * of the import has. They are all layers for a painted file, and none is for any other.
     **/
    struct Picture final {
        image::File file{};
        bool measured = true;   /**< whether the file could be read, and so has the size it has here **/
    };

    Items items;
    std::vector<std::optional<std::size_t>> parents;
    std::vector<Curves> curves;
    std::vector<v3d::material::Material> materials;
    std::vector<Skin> skins{};
    std::vector<Shape> shapes{};
    std::vector<Figure> figures{};
    std::vector<Picture> pictures{};
    /**
     * What the file held that the scene cannot, or what could not be made, one line each.
     **/
    std::vector<std::string> notes;
};

/**
 * Make items from an interchange scene.
 *
 * Each node becomes one item: a mesh, a camera or a light when it carries one, in that order,
 * and a group when it carries none. A node that carries more than one becomes the first, with
 * the others as its children. A mesh is built with brep::build::mesh(), joining triangles back into
 * quads when the format stores only triangles. Nodes that share a mesh give items that share
 * one geometry. A mesh that cannot be built is noted, and its node becomes a group.
 *
 * A node that a skin names becomes a joint, and carries what else it holds beneath it. It rests
 * where the file places it, and its keys are measured from there. A mesh that wears a skin has a
 * weight group for each of the skin's joints, and its item a skin that binds them as the file does.
 * Points of such a mesh that are in one place and follow different joints stay apart.
 *
 * Each target of a mesh becomes one of its geometry's, and each item of the mesh has a blend shape
 * for each, with the node's weight and its keys. Points in one place that a target moves apart stay
 * apart. How a target turns the normals is not read, since a blended mesh's follow from its points.
 * A mesh with points at each of some times is made at rest.
 *
 * A cut-out rig becomes a figure and its 2D joints. The figure is the node above its first joints,
 * and each joint is the node the scene names for it. A joint hangs from the joint above it in the
 * rig, and a node between the two hangs from that joint too. A joint rests where the rig's setup
 * has it, and the keys of one clip are measured from there. The rig's slots, attachments and skins
 * become the figure's, and a note says what else the rig holds.
 *
 * A file's camera or light points along -z, and the editor's along +z, so each one is turned
 * half a turn about its own y. Its children and its keys are turned back, so they stay where
 * the file put them.
 *
 * A key at a time in seconds is put on the frame at that time at the rate given. A rotation's
 * keys become Euler angles, each set the one closest to the key before. Linear and step keys
 * keep their interpolation. Cubic spline keys become Bezier keys, with the file's tangents as
 * slopes for a translation or a scale, and automatic slopes for a rotation.
 *
 * Each material becomes one of the scene's, with a new id, as look::importMaterials() makes it.
 * A mesh's slots become its geometry's, and each item of the mesh wears each slot's material.
 * Triangles in different slots are not joined.
 *
 * A file is read in metres, and every length is scaled into the scene's unit as it is made.
 **/
Import importScene(const v3d::interchange::Scene& scene, const Into& into);

};  // namespace v3d::editor::scene::exchange
