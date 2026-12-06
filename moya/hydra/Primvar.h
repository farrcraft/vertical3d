/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>
#include <moya/libmoya/scene/Declaration.h>
#include <moya/libmoya/scene/Value.h>
#include <pxr/imaging/hd/primvarSchema.h>
#include <pxr/pxr.h>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <string>
#include <vector>

namespace v3d::moya::hydra {

/**
 * A primvar of a geometry prim, as the scene index's primvar schema gives it, in the types moya's
 * scene holds.
 *
 * **An indexed primvar is flattened**, so it holds one element for each place its interpolation
 * names.
 *
 * **A float, a double or a half is a float**, and a vector of two to four of them is a float of
 * that width. A vector of three whose role is a colour, a point, a normal or a vector is of that
 * type, and a colour keeps the colour space it names. An integer or a bool is an integer, a string
 * or a token a string, and a 4 by 4 matrix a matrix.
 **/
struct Primvar {
    std::string name;
    scene::Type type { scene::Type::Float };
    /** The floats each element of a float holds, one to four. **/
    std::uint32_t width { 1 };
    scene::Interpolation interpolation { scene::Interpolation::Constant };
    /** A colour's space, as the primvar names it. **/
    std::string space;
    /** The elements of an integer or a string, or the floats of any other type, in order. **/
    std::vector<std::int32_t> integers;
    std::vector<float> floats;
    std::vector<std::string> strings;

    /**
     * The primvar a schema gives, by a name, or why moya cannot hold it: a type it does not hold,
     * an interpolation by instance, or an element size above one.
     **/
    static std::expected<Primvar, v3d::type::Failure> read(const std::string & name, const PXR_NS::HdPrimvarSchema & schema);

    /** The number of its elements. **/
    std::size_t count() const;

    /** Keeps the elements at the places given, in their order. Each place is below count(). **/
    void pick(const std::vector<std::size_t> & places);

    /** The primvar as the scene declares it, its value as its fallback, of any count. **/
    scene::Declaration declaration() const;
};

};  // namespace v3d::moya::hydra
