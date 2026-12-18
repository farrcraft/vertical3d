/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/Value.h>
#include <moya/libmoya/scene/build/Parameters.h>
#include <pxr/pxr.h>
#include <pxr/usd/sdf/path.h>

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "prim/Settings.h"
#include "Setter.h"

namespace v3d::moya::hydra {

/**
 * The outputs and channels of the active settings prim's products and of the AOVs a pass binds.
 *
 * **Each product is an `output`** of its path, written to its productName: a file for `raster`
 * and a deep file for `deepRaster`. A product of another type is logged and left out. Its
 * `moya:` settings are parameters of the output, but for its file, format and channels.
 *
 * **Each var is a `channel`** of the name its `driver:parameters:aov:name` gives, or else its
 * prim's. A var of the beauty is the beauty, which every output holds, and is no channel. Its
 * `moya:` settings are parameters of the channel, but for its source. Two vars of one name are
 * one channel, the first's, and a second unlike it is logged.
 *
 * **Each AOV a pass binds beside `color` reads a channel**: the channel of its name, or else
 * one made for it, as aovChannel() names one. Those channels are the channels of a `framebuffer`
 * output, `hydra`, which holds the film's channels for the buffers and is written to no file.
 **/
class Products final {
 public:
    /** An AOV a pass binds, and the components of its buffer. **/
    struct Bound {
        std::string name;
        std::uint32_t components { 1 };
    };

    Products(scene::Scene & scene, Setter & setter);

    /** Makes the outputs and channels of a settings prim's products. Whether it edited. **/
    bool apply(const std::vector<prim::Settings::Product> & products);

    /** Makes the channels the AOVs a pass binds read. Whether it edited. **/
    bool bind(const std::vector<Bound> & aovs);

    /** The name of the channel a bound AOV reads, or empty for one that reads none. **/
    std::string read(const std::string & aov) const;

    /**
     * The parameters of the channel an AOV Hydra names reads, or nothing for an AOV of no channel.
     * `depth` and `cameraDepth` read the depth, `primId` the instance and `elementId` the face,
     * and a raw value's name that value. `lpe:` and an expression read its light, and `primvars:`
     * and a primvar's name that primvar, of the buffer's components. `instanceId`, among others,
     * reads none.
     **/
    static std::optional<scene::build::Parameters> aovChannel(const std::string & name, std::uint32_t components);

 private:
    /** An object the products made, and the parameters last set there. **/
    struct Made {
        scene::Handle handle;
        std::map<std::string, scene::Value> set;
    };

    /** An output wanted: its name, its parameters, and the names of its channels. **/
    struct Wanted {
        std::string name;
        scene::build::Parameters parameters;
        std::vector<std::string> channels;
    };

    /**
     * Every output and channel wanted now: the channels by their names, in the order they are
     * first wanted, and the var that named each first.
     **/
    struct Plan {
        std::map<std::string, scene::build::Parameters> channels;
        std::vector<std::string> order;
        std::map<std::string, std::string> namedBy;
        std::vector<Wanted> outputs;
    };

    /** Makes, sets and removes every output and channel as they are wanted. Whether it edited. **/
    bool reconcile();

    /** Adds a product's output to a plan, and the channels of its vars. **/
    void plan(Plan & wanted, const prim::Settings::Product & product);

    /** Adds a var's channel to a plan and to its output's channels, unless it is none. **/
    void plan(Plan & wanted, Wanted & output, const prim::Settings::Product::Var & var);

    /** Adds the channels the bound AOVs read to a plan, and the output that holds them. **/
    void planAovs(Plan & wanted);

    /** Makes and sets the plan's channels and outputs. Whether it edited. **/
    bool make(Plan & wanted);

    /** Removes the outputs and channels a plan leaves out. Whether it edited. **/
    bool prune(const Plan & wanted);

    /** The parameters of a kind its `moya:` settings give, but for those excluded. **/
    scene::build::Parameters fromSettings(const std::string & kind, const prim::Namespaced & settings, const std::vector<std::string> & excluded,
        const std::string & about);

    /** Makes or sets an object of a kind, by its name. Whether it edited. **/
    bool made(std::map<std::string, Made> & held, const std::string & kind, const std::string & name, const scene::build::Parameters & parameters);

    scene::Scene & scene_;
    Setter & setter_;
    std::vector<prim::Settings::Product> products_;
    std::vector<Bound> aovs_;
    // the channel each bound AOV reads, by the AOV's name
    std::map<std::string, std::string> read_;
    std::map<std::string, Made> outputs_;
    std::map<std::string, Made> channels_;
};

};  // namespace v3d::moya::hydra
