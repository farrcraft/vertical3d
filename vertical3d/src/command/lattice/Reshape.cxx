/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Reshape.h"

#include <vertical3d/src/scene/item/lattice/Cage.h>
#include <vertical3d/src/scene/item/lattice/Lattice.h>
#include <vertical3d/src/scene/Scene.h>

#include <string>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::command::lattice {

/**
 **/
Reshape::Reshape(const boost::shared_ptr<scene::Scene>& scene, const boost::shared_ptr<scene::item::lattice::Lattice>& lattice,
    const scene::item::lattice::Cage& after, const std::string& name) :
    scene_(scene),
    lattice_(lattice),
    before_(lattice->cage()),
    after_(after),
    name_(name) {
}

/**
 **/
void Reshape::undo() {
    give(before_);
}

/**
 **/
void Reshape::redo() {
    give(after_);
}

/**
 **/
std::string Reshape::name() const {
    return name_;
}

/**
 **/
void Reshape::give(const scene::item::lattice::Cage& cage) {
    if (cage.counts() != lattice_->cage().counts()) {
        scene_->components().clear(lattice_->id());
    }
    lattice_->cage(cage);
}

};  // namespace v3d::editor::command::lattice
