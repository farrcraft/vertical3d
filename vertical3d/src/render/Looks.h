/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/BRep.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/evaluation/Shape.h>
#include <vertical3d/src/scene/figure/Surfaces.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>

#include <map>
#include <set>
#include <string>
#include <vector>

namespace v3d::editor::render {

/**
 * What the mesh items and the figures a render of a scene shows wear, and which of the items can be
 * one shape.
 *
 * **An item is dressed when one of its faces has a material.** A dressed item's colour layer is
 * not its colour, since its materials say that, and any other item's is. The two send a renderer
 * different values, so two items that show one geometry are one shape only when both are dressed
 * or neither is. An item its deformers change shows a geometry no other item does.
 *
 * It names the geometries of the evaluation it was made from, which it does not keep alive.
 **/
class Looks final {
 public:
    /** A geometry as a renderer is sent it. **/
    struct Shape {
        const v3d::brep::BRep* geometry = nullptr;
        bool dressed = false;

        auto operator<=>(const Shape& other) const = default;
    };

    /** The looks of a scene of no mesh, in which no item is dressed. **/
    Looks() = default;

    static Looks of(const scene::Scene& scene, const scene::evaluation::Evaluation& evaluation);

    /**
     * Add the materials of the figures' parts. One of a name that is held already is left out.
     **/
    void add(const scene::figure::Surfaces::Made& figures);

    /**
     * The materials the items wear, in the order of their names, then each that a figure's part
     * wears, in the order they are first worn.
     **/
    const scene::Materials& materials() const noexcept;

    /**
     * @return whether the material of a name is one a figure's part wears that blends with what is
     *         behind it
     **/
    bool blended(const std::string& material) const;

    /**
     * @param shown what the evaluation says the item shows
     **/
    Shape shape(const scene::item::Mesh& item, const scene::evaluation::Shape& shown) const;

    /**
     * The name of each slot's material on an item, in the order of the slots. A slot that has none,
     * or that no face is in, has an empty name. An item that is not dressed has one slot with none.
     **/
    std::vector<std::string> worn(const scene::item::Mesh& item) const;

    /**
     * Whether two or more of the items show a shape.
     **/
    bool shared(const Shape& shape) const;

    /**
     * The names of the mesh attributes that the materials on a shape read.
     **/
    std::set<std::string> layers(const Shape& shape) const;

 private:
    scene::Materials materials_;
    std::set<std::string> blended_;
    /** The names worn() gives each dressed item. **/
    std::map<const scene::item::Mesh*, std::vector<std::string>> worn_;
    std::map<Shape, unsigned int> counts_;
    std::map<Shape, std::set<std::string>> layers_;
};

};  // namespace v3d::editor::render
