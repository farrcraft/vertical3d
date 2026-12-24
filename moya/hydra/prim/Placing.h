/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/scene/Samples.h>
#include <moya/libmoya/scene/Value.h>
#include <moya/libmoya/scene/build/Parameters.h>
#include <pxr/base/tf/token.h>
#include <pxr/imaging/hd/dataSource.h>
#include <pxr/pxr.h>
#include <pxr/usd/sdf/path.h>

#include <map>
#include <string>
#include <vector>

#include "Motion.h"

#include <glm/mat4x4.hpp>

namespace v3d::moya::hydra::prim {

/** What places a geometry prim, and whether it is rendered. **/
struct Placing {
    /** The material bound for each purpose, by USD's name for the purpose: empty for all. **/
    using Bindings = std::map<std::string, PXR_NS::SdfPath>;

    /**
     * Its transform, at the frame as read() reads it. The reader of a prim that moves sets it
     * over the sampling interval.
     **/
    scene::Samples transform { still(scene::Value::matrix(glm::mat4(1.0F))) };
    bool doubleSided { false };
    bool visible { true };
    /** Its purpose, as USD names it, `default` when it gives none. **/
    PXR_NS::TfToken purpose;
    /** The instancer that places it, or the empty path when the prim places itself. **/
    PXR_NS::SdfPath instancer;
    /**
     * The root of the instancer's prototype it lies in, while an instancer places it. It is empty
     * when the instancer gives none, and the prim is then a prototype of its own.
     **/
    PXR_NS::SdfPath prototype;
    Bindings bindings;
    /** The light link categories it is in, as OpenUSD's light linking scene index gives them. **/
    std::vector<PXR_NS::TfToken> categories;
    /** The parameters its primvars in moya's namespace set on its instance, as Shape reads. **/
    scene::build::Parameters own;

    bool operator==(const Placing & other) const = default;

    /**
     * The placing a prim's xform, visibility, purpose, instancing, material bindings and categories
     * schemas give. It is double-sided only when its reader says so. A prim several instancers
     * place is placed by the first, and noted.
     **/
    static Placing read(const PXR_NS::HdContainerDataSourceHandle & prim, std::vector<std::string> & notes);

    /** The bindings a prim's material bindings schema gives. **/
    static Bindings bindingsOf(const PXR_NS::HdContainerDataSourceHandle & prim);
};

};  // namespace v3d::moya::hydra::prim
