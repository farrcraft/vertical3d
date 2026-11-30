/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Delegate.h"

#include <api/type/camera/Profile.h>
#include <vertical3d/src/scene/RenderSettings.h>
#include <vertical3d/src/scene/Scene.h>

namespace v3d::editor::render {

/**
 **/
Delegate::Delegate() {
}

/**
 **/
Delegate::~Delegate() {
}

/**
 **/
void Delegate::render(const scene::Scene& scene, const v3d::type::camera::Profile& from, const scene::RenderSettings& settings) {
    last_ = Handed::of(scene, from, settings);
    rendered_ = true;
    start(scene, from, settings);
}

/**
 **/
bool Delegate::update(const scene::Scene& scene, const v3d::type::camera::Profile& from, const scene::RenderSettings& settings) {
    if (!rendered_) {
        return false;
    }
    const Handed now = Handed::of(scene, from, settings);
    if (now == last_) {
        return false;
    }
    last_ = now;
    return edit(scene, from, settings);
}

/**
 **/
Delegate::Handed Delegate::Handed::of(const scene::Scene& scene, const v3d::type::camera::Profile& from, const scene::RenderSettings& settings) {
    Handed handed;
    handed.revision = scene.revision();
    handed.eye = from.eye();
    handed.direction = from.direction();
    handed.up = from.up();
    handed.orthographic = from.orthographic();
    handed.fov = from.fov();
    handed.zoom = from.orthoZoom();
    handed.clipping = from.clipping();
    handed.settings = settings;
    return handed;
}

};  // namespace v3d::editor::render
