/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Bend.h"

#include <vertical3d/src/command/skin/Held.h>
#include <vertical3d/src/scene/Scene.h>

#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::command::lattice {

/**
 **/
Bend::Bend(const boost::shared_ptr<scene::Scene>& scene, const std::vector<skin::Held>& meshes, const std::string& name) :
    scene_(scene),
    meshes_(meshes),
    name_(name) {
}

/**
 **/
void Bend::undo() {
    for (const skin::Held& each : meshes_) {
        skin::give(scene_.get(), *each.mesh, each.before);
    }
}

/**
 **/
void Bend::redo() {
    for (const skin::Held& each : meshes_) {
        skin::give(scene_.get(), *each.mesh, each.after);
    }
}

/**
 **/
std::string Bend::name() const {
    return name_;
}

};  // namespace v3d::editor::command::lattice
