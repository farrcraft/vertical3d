/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Weighed.h"

#include <vertical3d/src/document/Counted.h>

#include <string>

namespace v3d::editor::command::skin {

/**
 **/
std::string Weighed::missed() const {
    std::string said;
    for (const std::string& joint : outside) {
        said += (said.empty() ? ". Joints outside the mesh: " : ", ") + joint;
    }
    return said;
}

/**
 **/
std::string Weighed::trouble() const {
    std::string said = missed();
    if (!unreached.empty()) {
        said += ". No joint reaches " + document::counted(unreached.size(), "vertex", "vertices") + " through the mesh";
    }
    return said;
}

};  // namespace v3d::editor::command::skin
