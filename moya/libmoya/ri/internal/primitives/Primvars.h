/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/rib/Declaration.h>
#include <api/rib/Parameters.h>
#include <api/type/Failure.h>
#include <moya/libmoya/scene/Declaration.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/Schema.h>
#include <moya/libmoya/scene/Value.h>

#include <expected>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace v3d::moya::ri::internal::primitives {

/**
 * A RIB parameter's values as a scene value of its declared type. An integer arrives as floats
 * and loses any fraction, and one beyond two billion either way drops the parameter. An hpoint
 * is divided by its w. A matrix's sixteen floats are read in RIB's order, as the reader reads a
 * transformation.
 *
 * @return nothing when the list holds no such parameter
 **/
std::optional<scene::Value> valueOf(const v3d::rib::ParameterList & parameters, const std::string & name);

/** The scene's interpolation class for a RIB storage class. **/
scene::Interpolation interpolationOf(v3d::rib::Declaration::Storage storage);

/**
 * The primvar each parameter of a list declares, with its value as its fallback and its RIB
 * storage class, except the names given, in the list's order. A parameter whose value cannot be
 * read, or whose floats do not make whole elements, declares none.
 *
 * @param constant declare every one as constant, as a shader node's inputs are, rather than by
 *        its storage class
 **/
std::vector<scene::Declaration> primvars(const v3d::rib::ParameterList & parameters, const std::set<std::string> & except, bool constant);

/**
 * Whether an object of a kind can declare the primvars of a list, as primvars() makes them: why
 * the scene refuses the first it does not take.
 *
 * @throws std::invalid_argument when the schema has no such kind
 **/
[[nodiscard]] std::expected<void, v3d::type::Failure> admits(const scene::Schema & schema, const std::string & kind,
    const v3d::rib::ParameterList & parameters, const std::set<std::string> & except, bool constant);

/**
 * Declare the primvars of a list on an object, as primvars() makes them.
 *
 * @throws std::invalid_argument for what admits() refuses, which a caller checks first
 **/
void declare(scene::Scene * scene, const scene::Handle & object, const v3d::rib::ParameterList & parameters,
    const std::set<std::string> & except, bool constant);

};  // namespace v3d::moya::ri::internal::primitives
