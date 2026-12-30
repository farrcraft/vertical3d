/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "Buffer.h"

#include <boost/json.hpp>
#include <glm/mat4x4.hpp>

namespace v3d::interchange::rig::write {

/**
 * A skin as glTF holds it.
 *
 * @param name may be empty, and is then left out
 * @param joints the node of each joint
 * @param inverseBinds one matrix for each joint, from the mesh's space to the joint's
 * @param buffer given the matrices
 **/
boost::json::object skinOf(const std::string& name, const std::vector<std::size_t>& joints, const std::vector<glm::mat4>& inverseBinds, Buffer* buffer);

};  // namespace v3d::interchange::rig::write
