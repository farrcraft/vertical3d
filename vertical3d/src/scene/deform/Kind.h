/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/BRep.h>

#include <map>
#include <span>
#include <string>
#include <vector>

#include <glm/vec3.hpp>

/**
 * The deformers of a mesh item, which bend the geometry the item shows.
 **/
namespace v3d::editor::scene::deform {

/**
 * One kind of deformer: what it is called, the numbers an artist sets on it, and how it moves the
 * points of a mesh. Each kind is a class derived from this one, and never changes once it is made.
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
     * What a deformer moves points by.
     **/
    struct Given final {
        const v3d::brep::BRep& geometry;    /**< the geometry the item holds, before any deformer **/
        const Numbers& numbers;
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
     * Move the points of a mesh. What they become depends on what is given and on nothing else.
     *
     * @param points one for each vertex, in the vertices' order, as the deformers before this one
     *        left them. A deformer makes no point and removes none
     **/
    virtual void apply(const Given& given, std::span<glm::vec3> points) const = 0;
};

};  // namespace v3d::editor::scene::deform
