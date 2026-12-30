/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/render/realtime/resource/Handle.h>

/**
 * The components an entity is drawn by: a mesh, a sprite, and the look of its particles.
 **/
namespace v3d::render::realtime::component {

/**
 * What a lit entity looks like: a model registered with a MeshRegistry, whether it casts
 * a shadow, and how wide its outline is. Where it stands is its ecs::component::Transform.
 *
 * The material is the registry entry's rather than the entity's, so two entities drawing one
 * model draw it in the same colours.
 **/
struct Mesh final {
    resource::MeshHandle mesh;
    bool castsShadow = true;

    /**
     * What the scene's outline, lighting::Settings::outline, is multiplied by for this entity. The
     * outline is in the model's units, so an entity drawn at a scale has a wider or a narrower
     * one than its neighbours. One over the scale here makes them the same. Zero or less draws
     * none.
     **/
    float outline = 1.0F;
};

};  // namespace v3d::render::realtime::component
