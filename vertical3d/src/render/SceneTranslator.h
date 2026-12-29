/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/camera/Profile.h>
#include <moya/libmoya/scene/build/Light.h>
#include <moya/libmoya/scene/build/Parameters.h>
#include <moya/libmoya/scene/Declaration.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/Value.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/evaluation/Placed.h>
#include <vertical3d/src/scene/evaluation/Shape.h>
#include <vertical3d/src/scene/figure/Rendered.h>
#include <vertical3d/src/scene/figure/Surface.h>
#include <vertical3d/src/scene/figure/Surfaces.h>
#include <vertical3d/src/scene/item/Bone.h>
#include <vertical3d/src/scene/item/Camera.h>
#include <vertical3d/src/scene/item/Curve.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/Group.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/lattice/Cage.h>
#include <vertical3d/src/scene/item/lattice/Lattice.h>
#include <vertical3d/src/scene/item/Light.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/scene/Visitor.h>

#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "Looks.h"
#include "Networks.h"
#include "RIBExportVisitor.h"

#include <boost/shared_ptr.hpp>

namespace v3d::editor::render {

/**
 * Keeps moya's retained scene in step with the editor's. It makes the objects the RIB export
 * makes through moya's RIB client, so the two describe alike. The options, the camera, the
 * output, each light and each mesh and run of curves come from moya's builders, which the RIB
 * client calls too. The options, the camera and the output come first. Each mesh is a prototype
 * and an instance, and each run of a curve's curves is a prototype and an instance. A scene with
 * no light gets the camera's distant light.
 *
 * **Each material the items wear is a network** of shader nodes and connections, as Networks
 * gives it, and a material of the scene's name for it. A dressed item's instance lists the
 * material of each slot, and its mesh gives each triangle its slot. Any other instance lists one
 * slot with no material. Setting an input declares it again on its node, and one no longer set
 * makes the node again. A material that has no network is a fault, and its slots have none.
 *
 * **A shape several items show, as Looks has it, is one prototype**, as the RIB export's
 * object is through moya's RIB client. The prototype is a group that holds a mesh of the
 * geometry and an instance of the mesh. All three are named after the first item the walk
 * meets that shows the shape. Each item that shows it places the group with an instance of
 * its own. A shape one item shows is a mesh and an instance as any other.
 *
 * **An update changes only what moved.** Each object is kept by its kind and name, which come
 * from the item, and a parameter is set only when its value differs from the one set before. A
 * parameter set before that an update no longer gives goes back to its kind's fallback.
 * A name its kind already holds in the update gets a number after it, in the order the walk meets
 * them, as moya's RIB client numbers it. Each run of a curve after the first, and a mesh named as
 * one of them, then each keep an instance of their own.
 * Moving one item sets its instance's transformation alone. An object no item makes any more is
 * removed. A primvar is declared again only when it changes. A scene takes no primvar back, so a
 * mesh or a node that loses one is removed and made again. An update that changes
 * anything commits once.
 *
 * **A mesh is made as its deformers leave it**, and made again only when the evaluation gives its
 * shape another revision or a render needs other attributes of it. A frame that moves no point of
 * a mesh does not cut it into triangles again.
 *
 * **Each part a figure shows is a mesh and an instance**, named after the figure and the part's
 * slot. The mesh's points are in the world, so the instance moves nothing. The instance has the
 * figure's number, the part's place in the draw order, and moya's mark for a surface that lights
 * nothing. The part's material is a network as any other, marked as blended where its look is. A
 * part is made again only when its surface is another one.
 *
 * **A mesh carries its normals, texture coordinates and colours** as the primvars N, st and Cs,
 * declared as moya's RIB client declares the RIB export's parameters of the same names. A
 * dressed item's mesh has no Cs, and has the attributes its materials read. Any other mesh with
 * no colour, and every run of curves, has a white Cs.
 **/
class SceneTranslator final {
 public:
    /**
     * @param scene made with moya::scene::kinds(), which outlives the translator and is filled by
     *        nothing else
     * @param guides whether the options ask for the beauty denoised, so that the film holds the
     *        albedo and the normal that guide the denoiser. The RIB export asks for neither.
     * @param locate finds the images of the figures. Without it every part of one is plain
     **/
    explicit SceneTranslator(v3d::moya::scene::Scene* scene, bool guides = false, const scene::figure::Surfaces::Locate& locate = {});

    /**
     * Bring the scene in step with an evaluation of the editor's scene, seen from a camera, as the
     * output's settings render it. An item renders do not show is left out.
     *
     * @param scene the same one at each call
     * @return whether anything changed, and so whether a batch was committed
     **/
    bool update(const scene::Scene& scene, const scene::evaluation::Evaluation& evaluation, const v3d::type::camera::Profile& from,
        const RIBExportVisitor::Output& output);

    /**
     * Why each material that the last update's items wear and that has no network has none, and why
     * each figure that was left out was.
     **/
    std::vector<std::string> faults() const;

 private:
    /**
     * Walks the editor's scene, making each item's objects. Lights are made as they are met, and
     * the camera's light at the end when there were none.
     **/
    class Walk final : public scene::Visitor {
     public:
        using Parts = scene::figure::Surfaces::Made;

        /**
         * @param looks what the items the walk visits wear
         * @param figures the surfaces of the figures the walk visits, which outlive it
         **/
        Walk(SceneTranslator* translator, Looks looks, const Parts& figures);

        unsigned int lights() const;

        void visit(const boost::shared_ptr<scene::item::Mesh>& item, const scene::evaluation::Placed& placed, const scene::evaluation::Shape& shown) override;
        void visit(const boost::shared_ptr<scene::item::Camera>& camera, const scene::evaluation::Placed& placed, const scene::item::Camera::Lens& lens) override;
        void visit(const boost::shared_ptr<scene::item::Group>& group, const scene::evaluation::Placed& placed) override;
        void visit(const boost::shared_ptr<scene::item::Curve>& curve, const scene::evaluation::Placed& placed) override;
        void visit(const boost::shared_ptr<scene::item::Bone>& joint, const scene::evaluation::Placed& placed) override;
        void visit(const boost::shared_ptr<scene::item::flat::Figure>& figure, const scene::evaluation::Placed& placed) override;
        void visit(const boost::shared_ptr<scene::item::lattice::Lattice>& lattice, const scene::evaluation::Placed& placed, const scene::item::lattice::Cage& cage) override;
        void visit(const boost::shared_ptr<scene::item::Light>& light, const scene::evaluation::Placed& placed, const scene::item::Light::Emission& emission) override;
        void leave(const boost::shared_ptr<scene::item::Item>& item) override;

     private:
        /** An instance of a prototype at an item's placement, with the material of each slot. **/
        void place(const v3d::moya::scene::Handle& prototype, const std::string& name, const scene::evaluation::Placed& placed, const std::vector<std::string>& worn);

        /**
         * The group of a shape several items show, made with its mesh and the mesh's instance
         * the first time an item shows it. An empty handle for a geometry of no triangle.
         **/
        v3d::moya::scene::Handle group(const Looks::Shape& shape, const scene::evaluation::Shape& shown, const std::string& name);

        SceneTranslator* translator_;
        unsigned int lights_ = 0;
        Looks looks_;
        const Parts& figures_;
        /** The group of each shared shape, or an empty handle for one of no triangle. **/
        std::map<Looks::Shape, v3d::moya::scene::Handle> groups_;

        /** The curve basis each block the walk is inside holds, outermost first. **/
        std::vector<std::string> bases_ { "bezier" };
    };

    /** The object of a kind and name, made the first time an update asks for it. **/
    v3d::moya::scene::Handle object(const std::string& kind, const std::string& name);

    /**
     * @return a name no object of a kind holds in this update: the one given, or it with a number
     *         after it, from 2
     **/
    std::string unique(const std::string& kind, const std::string& base) const;

    /**
     * Give an object these parameters, setting each whose value differs from the one set before.
     * A parameter set before that is not among them is set back to its kind's fallback.
     **/
    void assign(const v3d::moya::scene::Handle& object, const v3d::moya::scene::build::Parameters& parameters);

    /**
     * The object of a kind and name with these primvars and no other. A primvar is declared when
     * it differs from the one declared before, and an object that loses one is made again.
     **/
    v3d::moya::scene::Handle declared(const std::string& kind, const std::string& name, const std::vector<v3d::moya::scene::Declaration>& primvars);

    /** What a mesh was made from. Two that are equal make the same mesh. **/
    struct Made final {
        scene::evaluation::Shape::Source source{};
        std::uint64_t revision = 0;
        bool dressed = false;
        /** The attributes its materials read. **/
        std::set<std::string> layers{};

        bool operator==(const Made& other) const = default;
    };

    /**
     * The mesh of a shape's triangles, named for the item that makes it, with the primvars the
     * RIB export's parameters declare through moya's RIB client. It is left as it is when it was
     * made from the same.
     *
     * @return an empty handle for a shape of no triangle
     **/
    v3d::moya::scene::Handle mesh(const std::string& name, const scene::evaluation::Shape& shown, bool dressed, const std::set<std::string>& layers);

    /** Remove an object from the scene, and what is held of its values and primvars. **/
    void forget(const v3d::moya::scene::Handle& object);

    /** The light of some terms, named for the item that makes it. **/
    void light(const v3d::moya::scene::build::Light& terms, const std::string& name);

    /** One part of a figure, as a mesh and an instance. **/
    void part(const boost::shared_ptr<const scene::figure::Surface>& surface);

    /** Make the network of each material the items and the figures wear, and the materials. **/
    void networks(const scene::Materials& worn, const scene::figure::Surfaces::Made& figures);

    /** The material of a network, with its nodes and connections. **/
    v3d::moya::scene::Handle material(const Networks::Network& network);

    v3d::moya::scene::Scene* scene_;
    bool guides_;
    scene::figure::Rendered figures_;
    std::map<std::pair<std::string, std::string>, v3d::moya::scene::Handle> objects_;
    /** The values set on each object, by its handle's index and generation. **/
    std::map<std::pair<std::uint32_t, std::uint32_t>, std::map<std::string, v3d::moya::scene::Value>> values_;
    /** The primvars declared on each object, by its handle's index and generation. **/
    std::map<std::pair<std::uint32_t, std::uint32_t>, std::vector<v3d::moya::scene::Declaration>> primvars_;
    /** What each mesh was made from, by its handle's index and generation. **/
    std::map<std::pair<std::uint32_t, std::uint32_t>, Made> made_;
    /** The surface each part's mesh was made from, by its handle's index and generation. **/
    std::map<std::pair<std::uint32_t, std::uint32_t>, boost::shared_ptr<const scene::figure::Surface>> parts_;
    std::set<std::pair<std::string, std::string>> seen_;
    /** The materials the networks are of, which are made again when an edit replaces one. **/
    scene::Materials worn_;
    Networks networks_;
    /** The names of the worn materials that a figure's look marks as blended. **/
    std::set<std::string> blended_;
    /** Each material made in this update, by its name in the editor's scene. **/
    std::map<std::string, v3d::moya::scene::Handle> materials_;
    bool changed_ = false;
};

};  // namespace v3d::editor::render
