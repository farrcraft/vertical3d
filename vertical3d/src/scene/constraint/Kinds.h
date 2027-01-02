/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <string>
#include <vector>

#include "Kind.h"

#include <boost/shared_ptr.hpp>

namespace v3d::editor::scene::constraint {

/**
 * Every kind of constraint a scene can hold, in the order a list offers them. There is one of each
 * for every scene, so two constraints of one kind share it.
 **/
const std::vector<boost::shared_ptr<const Kind>>& kinds();

/**
 * @return the kind of that name, or an empty pointer
 **/
boost::shared_ptr<const Kind> kindNamed(const std::string& name);

};  // namespace v3d::editor::scene::constraint
