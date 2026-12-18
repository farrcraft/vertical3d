/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/scene/Schema.h>
#include <moya/libmoya/scene/build/Parameters.h>
#include <pxr/base/tf/token.h>
#include <pxr/imaging/hd/dataSource.h>
#include <pxr/pxr.h>

#include <cstdint>
#include <string>
#include <vector>

#include "Motion.h"
#include "Placing.h"

namespace v3d::moya::hydra::prim {

/**
 * A UsdLux light as moya's scene makes it: a light of the same kind, with its parameters.
 *
 * **Each of UsdLux's lights is moya's light of the same name**: `rectLight`, `diskLight`,
 * `sphereLight`, `cylinderLight`, `distantLight` and `domeLight`. A `DomeLight_1` is a
 * `domeLight` turned by its `domeOffset`, which puts its pole on the axis its `poleAxis` names.
 * A geometry prim with UsdLux's `MeshLightAPI` is a `meshLight`, which the walk gives the
 * prim's geometry.
 *
 * **Its parameters keep UsdLux's names**, with `color` as `colour`. A light with an area takes
 * its shaping: `shaping:cone:angle` is `coneAngle`, and the profile `shaping:ies:file` names is
 * `iesFile`. A texture is `texture`, and a dome's `texture:format` is `format`. An asset is its
 * resolved path, its directories separated by slashes, or the path as written when it resolves to
 * none. A dome's `normalize` is left out, since UsdLux never normalises a dome.
 *
 * **An input in moya's namespace sets the parameter it names**, one UsdLux has no term for, as
 * `inputs:moya:camera` sets a dome's `camera`. An input that names no parameter of the kind, one
 * UsdLux gives, one the walk sets, or one of a type the parameter does not take, is noted.
 *
 * **Its links are categories.** OpenUSD's light linking scene index gives a light the category
 * of its `lightLink` and of its `shadowLink` collections, each empty when the collection holds
 * everything. A light whose `shadow:enable` is off casts no shadows.
 *
 * **What moya has no term for is noted**: a `diffuse` or `specular` other than 1, a
 * `shaping:focus`, light filters, a dome's portals, and a mesh light's links. OpenUSD's light
 * linking scene index reads the links of a light prim and not those of a mesh, so a mesh light
 * lights and shadows everything.
 **/
struct Light {
    /** What a parameter of UsdLux's holds, and so how moya's parameter takes it. **/
    enum class Held : std::uint8_t { Number, Flag, Colour, Text };

    /** One of UsdLux's parameters and moya's name for it. **/
    struct Renamed {
        const char * from;
        const char * to;
        Held held;
    };

    /** moya's kind of light. **/
    std::string kind;
    /** Every parameter but its transformation and its links. **/
    scene::build::Parameters parameters;
    /** Its transformation, visibility and instancer, as a geometry prim's. **/
    Placing placing;
    /** The category of its light link and of its shadow link, empty for everything. **/
    PXR_NS::TfToken lightLink;
    PXR_NS::TfToken shadowLink;
    /** Whether it casts shadows at all. **/
    bool shadows { true };
    /** What was noted of the prim, as phrases about it. **/
    std::vector<std::string> notes;

    /** Whether a prim of a type is a light the walk reads. **/
    static bool reads(const PXR_NS::TfToken & type);

    /** Whether a geometry prim is a mesh light. **/
    static bool glows(const PXR_NS::HdContainerDataSourceHandle & prim);

    /**
     * The light a light prim gives, or a mesh light when the prim is geometry that glows, its
     * transform sampled over an interval. The declarations are those of the scene the light is
     * made in.
     **/
    static Light read(const PXR_NS::TfToken & type, const PXR_NS::HdContainerDataSourceHandle & prim, const Interval & interval, const scene::Schema & declarations);
};

};  // namespace v3d::moya::hydra::prim
