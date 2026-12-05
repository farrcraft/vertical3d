/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/accel/Assembly.h>
#include <moya/libmoya/geometry/Prototypes.h>
#include <moya/libmoya/integrate/Built.h>
#include <moya/libmoya/scene/Scene.h>

#include <cstdint>
#include <span>

namespace v3d::moya::integrate::internal::structures {

/**
 * Where a render's prototypes and their hierarchies come from. A render given its prototypes
 * builds their hierarchies once. Any other gathers them at each version through an assembler,
 * which rebuilds only what the scene's edits touched.
 **/
class Source {
 public:
    Source() = default;
    Source(const Source &) = delete;
    Source & operator=(const Source &) = delete;
    virtual ~Source() = default;

    /** Brings the prototypes and their hierarchies up to the scene's version. **/
    virtual void update(const scene::Scene & scene) = 0;

    /** The prototypes of the last update. **/
    virtual const geometry::Prototypes & prototypes() const = 0;

    /** The hierarchies of the last update. **/
    virtual const accel::Assembly & assembly() const = 0;

    /**
     * The scene's index of each geometry whose hierarchy the last update built again, as
     * accel::Assembler names them. Every other geometry is as the update before left it.
     **/
    virtual std::span<const std::uint32_t> rebuiltGeometries() const = 0;

    /**
     * Whether the surfaces made from the prototypes of the update before still serve. They do for
     * prototypes that never change, and for an update that gathered nothing anew after edits only
     * to cameras.
     **/
    virtual bool keepsSurfaces(bool onlyCameras) const = 0;

    /** Records what the last update gathered and built anew. **/
    virtual void into(Built & record) const = 0;
};

};  // namespace v3d::moya::integrate::internal::structures
