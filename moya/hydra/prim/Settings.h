/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>
#include <moya/libmoya/scene/Declaration.h>
#include <moya/libmoya/scene/Value.h>
#include <pxr/base/vt/value.h>
#include <pxr/imaging/cameraUtil/conformWindow.h>
#include <pxr/imaging/hd/dataSource.h>
#include <pxr/pxr.h>
#include <pxr/usd/sdf/path.h>

#include <expected>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace v3d::moya::hydra::prim {

/** A render settings prim, as the scene index's render settings schema gives it. **/
struct Settings {
    /** The camera it names, or the empty path. **/
    PXR_NS::SdfPath camera;
    bool depthOfField { true };
    bool motionBlur { true };
    /** Its first product's aspectRatioConformPolicy, when it has a product. **/
    std::optional<PXR_NS::CameraUtilConformWindowPolicy> policy;
    /** The purposes of the prims it renders, by USD's names: `default` and `render` by default. **/
    std::vector<std::string> purposes { "default", "render" };
    /**
     * The purposes of the material bindings it renders, in the order they are looked for, by USD's
     * names: `full` and then the binding for all purposes, the empty name, by default.
     **/
    std::vector<std::string> bindingPurposes { "full", "" };
    /** Its settings in moya's namespace, by their names without `moya:`, in the order given. **/
    std::vector<std::pair<std::string, PXR_NS::VtValue>> moya;

    /** The settings a prim's data source gives. **/
    static Settings read(const PXR_NS::HdContainerDataSourceHandle & prim);
};

/**
 * A setting's value as an options parameter declared so holds it, or why it cannot. An integer
 * takes a bool or an integer, a float a number, and a string a string, a token or an asset's path.
 * An array takes a vector or an array of them, and colours take colours of three floats.
 **/
std::expected<scene::Value, v3d::type::Failure> optionOf(const scene::Declaration & declaration, const PXR_NS::VtValue & value);

};  // namespace v3d::moya::hydra::prim
