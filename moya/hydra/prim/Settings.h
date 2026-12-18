/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>
#include <moya/libmoya/scene/Declaration.h>
#include <moya/libmoya/scene/Value.h>
#include <moya/libmoya/scene/build/Parameters.h>
#include <pxr/base/vt/value.h>
#include <pxr/imaging/cameraUtil/conformWindow.h>
#include <pxr/imaging/hd/dataSource.h>
#include <pxr/imaging/hd/renderSettingsSchema.h>
#include <pxr/pxr.h>
#include <pxr/usd/sdf/path.h>

#include <cstdint>
#include <expected>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace v3d::moya::hydra::prim {

/** Settings in moya's namespace, by their names without `moya:`, in the order given. **/
using Namespaced = std::vector<std::pair<std::string, PXR_NS::VtValue>>;

/** The settings in moya's namespace that a container of namespaced settings holds. **/
Namespaced moyaSettingsOf(const PXR_NS::HdContainerDataSourceHandle & settings);

/** A render settings prim, as the scene index's render settings schema gives it. **/
struct Settings {
    /** A render product, as the render settings schema gives it. **/
    struct Product {
        /** A render var, as a product of the render settings schema gives it. **/
        struct Var {
            PXR_NS::SdfPath path;
            /** Its channel's name: its `driver:parameters:aov:name`, or else its prim's. **/
            std::string name;
            std::string dataType;
            std::string sourceType;
            std::string sourceName;
            Namespaced moya;

            /**
             * Whether it is the beauty: a raw source of `color`, `Ci`, `C`, `rgb`, `rgba` or `a`,
             * the names Hydra, RenderMan and Karma give it.
             **/
            bool beauty() const;

            /**
             * The parameters of its channel, but for its `moya:` settings, or why it is none. A raw
             * source takes moya's name for a value Hydra names: `instance` for `primId`, `face`
             * for `elementId` and `depth` for `cameraDepth`. A primvar takes moya's name for it,
             * and an expression loses an `lpe:` before it. Its components are its data type's, or
             * else a raw value's own. A source of another type, `intrinsic` among them, is no
             * channel.
             **/
            std::expected<scene::build::Parameters, v3d::type::Failure> channel() const;
        };

        PXR_NS::SdfPath path;
        /** `raster` or `deepRaster`, or another type moya writes no file of. **/
        std::string type;
        /** Its productName, the file it is written to. **/
        std::string file;
        std::vector<Var> vars;
        Namespaced moya;

        /** The products a render settings prim's schema gives, in its order. **/
        static std::vector<Product> readAll(const PXR_NS::HdRenderSettingsSchema & schema);
    };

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
    /** Its products, each an output of the channels its vars are. **/
    std::vector<Product> products;
    /** Its settings in moya's namespace, by their names without `moya:`, in the order given. **/
    Namespaced moya;

    /** The settings a prim's data source gives. **/
    static Settings read(const PXR_NS::HdContainerDataSourceHandle & prim);
};

/**
 * A setting's value as a parameter declared so holds it, or why it cannot. An integer takes a
 * bool or an integer, a float a number, and a string a string, a token or an asset's path. An
 * array takes a vector or an array of them, and colours take colours of three floats.
 **/
std::expected<scene::Value, v3d::type::Failure> parameterOf(const scene::Declaration & declaration, const PXR_NS::VtValue & value);

/** The components of a render var's data type, or nothing for any other type. **/
std::optional<std::int32_t> componentsOf(const std::string & dataType);

};  // namespace v3d::moya::hydra::prim
