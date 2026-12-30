/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>
#include <moya/libmoya/scene/Declaration.h>
#include <moya/libmoya/scene/Value.h>
#include <pxr/base/tf/token.h>
#include <pxr/base/vt/value.h>
#include <pxr/imaging/hd/dataSource.h>
#include <pxr/imaging/hd/primvarSchema.h>
#include <pxr/pxr.h>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <string>
#include <vector>

namespace v3d::moya::hydra::prim {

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
     * The primvar a schema gives, by a name, its value at a time from the frame. Or why moya cannot
     * hold it: a type it does not hold, an interpolation by instance, or an element size above one.
     **/
    static std::expected<Primvar, v3d::type::Failure> read(const std::string & name, const PXR_NS::HdPrimvarSchema & schema, float time);

    /**
     * A constant primvar of a value, whose vector of three takes its type from a role of
     * HdPrimvarSchema's, or why moya cannot hold the value's type.
     **/
    static std::expected<Primvar, v3d::type::Failure> of(const std::string & name, const PXR_NS::VtValue & value, const PXR_NS::TfToken & role);

    /**
     * Every primvar of a prim that moya can hold, by the names nameOf() gives them, each value at
     * a time from the frame. A primvar moya cannot hold is left out, and noted as a phrase about
     * the prim. A primvar in moya's namespace sets a parameter, as Shape reads it, and is left out
     * unnoted. A primvar with no value is left out unnoted too, which the scene index lists as a
     * name with no primvar under it. A primvar of UsdSkel's is left out unnoted as well, since
     * OpenUSD has read it to bend the prim.
     **/
    static std::vector<Primvar> readAll(const PXR_NS::HdContainerDataSourceHandle & prim, float time, std::vector<std::string> & notes);

    /**
     * The name moya's scene gives a primvar USD names: `P` for `points`, `N` for `normals`,
     * `Cs` for `displayColor` and `Os` for `displayOpacity`, and any other its own.
     **/
    static std::string nameOf(const std::string & name);

    /** Takes the primvar of a name out of a prim's primvars, or nothing when there is none. **/
    static std::optional<Primvar> take(std::vector<Primvar> & primvars, const std::string & name);

    /** The number of its elements. **/
    std::size_t count() const;

    /** Keeps the elements at the places given, in their order. Each place is below count(). **/
    void pick(const std::vector<std::size_t> & places);

    /** Its elements as points, or nothing when it is not a point or a float of width three. **/
    std::optional<scene::Value> points() const;

    /** The primvar as the scene declares it, its value as its fallback, of any count. **/
    scene::Declaration declaration() const;
};

};  // namespace v3d::moya::hydra::prim
