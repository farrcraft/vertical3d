/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/BRep.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/lattice/Cage.h>

#include <map>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "Reference.h"

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

/**
 * The deformers of a mesh item, which bend the geometry the item shows.
 **/
namespace v3d::editor::scene::deform {

struct Deformer;

/**
 * One kind of deformer: what it is called, the numbers an artist sets on it, what it reads of other
 * items, and how it moves the points of a mesh. Each kind is a class derived from this one, and
 * never changes once it is made. A kind holds no scene and no item.
 **/
class Kind {
 public:
    /**
     * One number a deformer of the kind holds, which a curve can drive.
     **/
    struct Setting final {
        std::string name;
        float initial = 0.0F;   /**< what a new deformer has **/
        float minimum = 0.0F;
        float maximum = 1.0F;
    };

    /**
     * The numbers a deformer holds, by their settings' names, with one for each setting.
     **/
    using Numbers = std::map<std::string, float>;

    /**
     * The result one Reference names. The member that the reference asks for is set. None is
     * when the scene does not have the item, or the item has no such result.
     **/
    struct Found final {
        const glm::mat4* world = nullptr;
        const v3d::brep::BRep* shape = nullptr;
        const item::lattice::Cage* cage = nullptr;
    };

    /**
     * What a deformer moves points by.
     **/
    struct Given final {
        const v3d::brep::BRep& geometry;    /**< the geometry the item holds, before any deformer **/
        const Deformer& deformer;           /**< with its numbers as they are at the frame **/
        std::span<const Found> found;       /**< one for each of its references(), in their order **/
    };

    Kind() = default;
    virtual ~Kind() = default;

    Kind(const Kind&) = delete;
    Kind& operator=(const Kind&) = delete;
    Kind(Kind&&) = delete;
    Kind& operator=(Kind&&) = delete;

    /**
     * The name a document and a script call the kind by, in lower case.
     **/
    virtual const std::string& name() const noexcept = 0;

    /**
     * The settings of every deformer of the kind.
     **/
    virtual const std::vector<Setting>& settings() const noexcept = 0;

    /**
     * @return whether a deformer of the kind follows joints, as its Skinning says. A kind that does
     *         not leaves this as it is
     **/
    virtual bool binds() const noexcept;

    /**
     * @return whether a deformer of the kind adds one of the geometry's targets, which
     *         Deformer::target names. Each of its numbers is then the weight of an offset it adds
     *         to every point, wherever the point is. A kind that does not leaves this as it is
     **/
    virtual bool blends() const noexcept;

    /**
     * @return the kind of item a deformer of the kind names as Deformer::item, or nothing for a
     *         kind that names none, which leaves this as it is
     **/
    virtual std::optional<item::Item::Kind> refers() const noexcept;

    /**
     * @return whether a deformer of the kind is bound to the surface of the mesh item it names, as
     *         its Deformer::binding says. Such a kind refers() to a mesh. A kind that is not leaves
     *         this as it is
     **/
    virtual bool wraps() const noexcept;

    /**
     * The results a deformer of the kind reads, of its own item or of others. They come from what
     * the deformer refers to, and not from its numbers. A kind that reads none does not
     * override this.
     **/
    virtual std::vector<Reference> references(const Deformer& deformer) const;

    /**
     * Move the points of a mesh. What they become depends on what is given and on nothing else.
     * It is called on several threads at once, so a kind holds nothing that a call changes.
     *
     * @param points one for each vertex, in the vertices' order, as the deformers before this one
     *        left them. A deformer makes no point and removes none
     **/
    virtual void apply(const Given& given, std::span<glm::vec3> points) const = 0;
};

};  // namespace v3d::editor::scene::deform
