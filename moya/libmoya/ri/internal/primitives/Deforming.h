/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/log/Logger.h>
#include <api/rib/Accepted.h>
#include <api/rib/Geometry.h>
#include <moya/libmoya/ri/Shaping.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/Value.h>
#include <moya/libmoya/ri/internal/Warnings.h>

#include <map>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>

#include "Shape.h"

namespace v3d::moya::ri::internal::primitives {

/**
 * A deforming primitive: one repeated inside a motion block. The first pose makes a prototype,
 * and begin() is given it. This sink takes each pose after the first, and keeps the values of
 * the parameters its kind declares for motion. end() sets them as samples of the prototype, one
 * at each of the block's times.
 **/
class Deforming final : public Shaping<v3d::rib::Geometry> {
 public:
    /**
     * The scene and the warnings outlive the sink.
     *
     * @param basis the basis the current attribute state gives a cubic curve, which outlives the
     *        sink
     **/
    Deforming(scene::Scene * scene, Warnings * warnings, const boost::shared_ptr<v3d::log::Logger> & logger, const std::string & basis);

    /** Forget any primitive, at the start of a motion block. **/
    void clear();

    /** Take the prototype a motion block's first pose made, and that pose's shape. **/
    void begin(const scene::Handle & prototype, const Shape & shape);

    /**
     * Set the poses as samples of the prototype, at the block's times, and forget the primitive.
     * Poses that differ in their points, or times that are not in order, are logged, and the
     * prototype keeps its first pose.
     **/
    void end(const std::vector<float> & times);

 private:
    /**
     * Keep a later pose's values. A pose of another kind of primitive is logged and left out, as is
     * one whose kind declares nothing it holds for motion.
     **/
    v3d::rib::Accepted shaped(const Shape & shape) override;
    const std::string & cubicBasis() const override;
    Warnings * warnings() override;

    scene::Scene * scene_;
    Warnings * warnings_;
    boost::shared_ptr<v3d::log::Logger> logger_;
    const std::string & basis_;

    /** The prototype the first pose made, and the values of each pose. **/
    scene::Handle prototype_;
    std::map<std::string, std::vector<scene::Value>> samples_;
};

};  // namespace v3d::moya::ri::internal::primitives
