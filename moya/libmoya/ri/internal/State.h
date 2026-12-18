/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/log/Logger.h>
#include <moya/libmoya/colour/Config.h>
#include <moya/libmoya/ri/internal/primitives/Deforming.h>
#include <moya/libmoya/ri/internal/shading/Materials.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Scene.h>

#include <cstddef>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>

#include "Attributes.h"
#include "Frame.h"
#include "Lights.h"
#include "Objects.h"
#include "Outputs.h"
#include "Transformations.h"
#include "Warnings.h"

namespace v3d::moya::ri::internal {

/**
 * What SceneClient keeps between requests: RI's graphics state, and the parts that turn each
 * kind of request into scene objects. The members are made in the order they are declared, so
 * the frame's options and camera are the first objects the scene holds.
 **/
struct State {
    /** @param scene made with scene::kinds(), which outlives this **/
    State(scene::Scene * scene, const boost::shared_ptr<v3d::log::Logger> & logger);
    State(const State &) = delete;
    State & operator=(const State &) = delete;

    Warnings warnings;
    Frame frame;

    /** The built-in colour configuration textures are made in, made with the first texture. **/
    std::optional<colour::Config> colours{};

    Outputs outputs;

    Attributes current{};
    std::vector<Attributes> attributes{};

    /** How deep the attribute stack was at WorldBegin, which WorldEnd unwinds it to. **/
    std::size_t worldAttributes { 0 };
    Transformations transformations{};

    /** Whether the requests are inside the world. **/
    bool world { false };
    Objects made;
    shading::Materials materials;
    Lights lights;

    /** The groups ObjectBegin made, by handle. **/
    std::map<std::string, scene::Handle> objects{};

    /** The coordinate systems the world named, by name. **/
    std::map<std::string, scene::Handle> spaces{};

    /** Takes the later poses of a deforming primitive. **/
    primitives::Deforming deformations;
};

};  // namespace v3d::moya::ri::internal
