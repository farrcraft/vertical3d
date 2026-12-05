/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/scene/Declaration.h>

#include <cstdint>
#include <string>
#include <vector>

namespace v3d::moya::scene {

/**
 * What a renderer makes of a kind's objects. A reader that takes every kind of one sort finds
 * them by their category, so a kind added to a category is read with the others.
 **/
enum class Category : std::uint8_t {
    /** A kind no category holds. **/
    Other,

    /** Geometry described by its points, such as a mesh or curves. **/
    Surface,

    /** One of RI's quadrics, described by its dimensions. **/
    Quadric,

    /** A volume of fields. **/
    Volume,

    /** A prototype made of the instances that name it. **/
    Group,

    /** A light of a shape of its own, which a ray can meet. **/
    ShapedLight,

    /** A light that takes its shape from a geometry, or has none. **/
    Light,
};

/**
 * A kind of scene object, such as a camera or a mesh: its name, its declared parameters, and its
 * category. A kind that holds primvars takes a declaration of each one from its client, per
 * object.
 **/
struct Kind {
    std::string name;
    std::vector<Declaration> parameters;
    bool primvars { false };
    Category category { Category::Other };
};

};  // namespace v3d::moya::scene
