/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Skin.h"

#include <cstddef>
#include <string>
#include <vector>

#include "Buffer.h"

#include <boost/json.hpp>
#include <glm/mat4x4.hpp>

namespace v3d::interchange::rig::write {

boost::json::object skinOf(const std::string& name, const std::vector<std::size_t>& joints, const std::vector<glm::mat4>& inverseBinds, Buffer* buffer) {
    boost::json::object written;
    if (!name.empty()) {
        written["name"] = name;
    }
    written["joints"] = boost::json::array(joints.begin(), joints.end());
    written["inverseBindMatrices"] = buffer->addMatrices(inverseBinds);
    return written;
}

};  // namespace v3d::interchange::rig::write
