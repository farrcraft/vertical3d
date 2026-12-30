/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/colour/Config.h>
#include <moya/libmoya/accel/Assembler.h>
#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/device/Traversal.h>
#include <moya/libmoya/device/gpu/GpuDevice.h>
#include <moya/libmoya/geometry/Prototypes.h>
#include <moya/libmoya/kernel/geometry/Hit.h>
#include <moya/libmoya/kernel/geometry/Ray.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/view/Tracing.h>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <vector>

/**
 * The tracing cases every GPU back end's suite runs on its own device: its traversal of a scene
 * against the CPU's hierarchy and against its own brute-force traversal. Each function is the body
 * of a case that each suite declares under its own name, and checks with Boost.Test as a case
 * does.
 *
 * A back end that moves instances otherwise than the CPU, within a tolerance, is allowed a number
 * of rays that disagree where a case takes one. Every other case agrees exactly.
 **/
namespace v3d::moya::tracing::cases {

using device::gpu::GpuDevice;

/** What a back end built for a traversal, rather than kept from the one before. **/
struct Built {
    std::uint32_t geometries { 0 };
    std::uint32_t scenes { 0 };

    /** The meshes refit in place from the traversal before. **/
    std::uint32_t refit { 0 };

    bool operator==(const Built &) const = default;
};

/** What a back end built for a traversal of its own. **/
using Counting = std::function<Built(const device::Traversal & traversal)>;

/** What tracing rays through the GPU's traversal with a filter gave. **/
struct Refused {
    std::vector<kernel::geometry::Hit> nearest;
    std::vector<std::uint32_t> any;
    std::vector<std::uint32_t> nearestAsked;
    std::vector<std::uint32_t> anyAsked;
};

/**
 * Traces each ray through the GPU's traversal of the prototypes, for its nearest hit and for any,
 * with a filter that refuses a hit on an odd primitive, or every hit when all is true. It counts
 * the hits each ray asked the filter about.
 **/
using Refusing = std::function<Refused(const geometry::Prototypes & prototypes, const std::vector<kernel::geometry::Ray> & rays, bool all)>;

/**
 * A scene the assembler gathers on the CPU, and the GPU's traversal of it, built at each update
 * from the one before, as a render session builds it.
 **/
class Kept {
 public:
    Kept(GpuDevice & gpu, Counting counting);

    /** Brings the traversal up to the scene, keeping what it may of the one before. **/
    Built update(const scene::Scene & scene);

    /**
     * Traces rays through the kept traversal and through the CPU's hierarchy of the scene gathered
     * afresh, and counts the rays they answer otherwise.
     *
     * @param hits given the rays the CPU's hierarchy finds a hit on
     **/
    std::size_t apart(const scene::Scene & scene, const std::vector<kernel::geometry::Ray> & rays, std::size_t & hits);

 private:
    GpuDevice & gpu_;
    Counting counting_;
    device::CpuDevice host_ { 0 };
    const v3d::colour::Config config_;
    accel::Assembler assembler_;
    std::optional<view::Tracing> tracing_;
};

/**
 * Six triangles stacked from z = 0 to z = 5, each over the corner from (0, 0) to (1, 1). The stack
 * is placed three times: cut out at the origin, and solid at x = 5. At x = 10 it is cut out as a
 * mesh of two samples alike.
 **/
geometry::Prototypes stacked();

/** Rays from random points around a cube to random points inside it, at times over the shutter. **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the cube's low corner, then its high one
std::vector<kernel::geometry::Ray> randomRays(std::size_t count, float low, float high, std::uint32_t & seed);

/** Commits and applies the edits made to a scene. **/
void applied(scene::Scene & scene);

/**
 * Scattered triangles placed through groups within groups, turned, scaled and mirrored, are hit on
 * the GPU's traversal as on the CPU's hierarchy and as by brute force.
 **/
void theHierarchyFindsTrianglesThroughNestedGroups(GpuDevice & gpu);

/**
 * Moving quadrics and moving points, round and flat, still and on moving instances, are hit by
 * moya's own tests inside the GPU's boxes as on the CPU.
 **/
void theHierarchyFindsPointsAndQuadrics(GpuDevice & gpu);

/**
 * Curves, linear and cubic, round and flat, whose points and widths move at their own times, are
 * hit by moya's own tests inside the GPU's boxes as on the CPU.
 **/
void theHierarchyFindsCurves(GpuDevice & gpu);

/**
 * A mesh that bends through a middle sample, and instances that turn, move and shear between keys
 * at their own times, are hit as on the CPU through the shutter. As many rays as apart may differ.
 **/
void theHierarchyFindsMovingGeometryAndInstances(GpuDevice & gpu, std::size_t apart);

/**
 * A chain one deeper than a hit records is left out on the GPU as on the CPU, and the chain that
 * fits is hit. An instance hidden from shadow rays is met by every other kind.
 **/
void theHierarchyKeepsDepthAndVisibility(GpuDevice & gpu);

/**
 * A scene holds triangles in nested groups, a quadric and a moving instance. Its hit view at the
 * middle of the shutter holds on the GPU what it holds on the CPU in every pixel.
 **/
void theHitViewIsTheCpus(GpuDevice & gpu);

/**
 * A ray down through a cut-out stack meets the nearest triangle the filter counts. A still mesh
 * and a mesh of two samples agree, and the filter is never asked about the solid stack.
 **/
void aCutOutSurfaceAsksTheFilter(const Refusing & refusing);

/**
 * Where the filter refuses every hit, a cut-out stack is passed through, and each of its triangles
 * is asked about once. The solid stack is still met.
 **/
void aCutOutSurfaceRefusedEverywhereIsPassedThrough(const Refusing & refusing);

/**
 * Figures are met by their parts' numbers as on the CPU and as by brute force. Some cross each
 * other and other surfaces, in a group placed twice, and one has 200 parts in one plane.
 **/
void theHierarchyMeetsFiguresByTheirOrder(GpuDevice & gpu);

/**
 * A ray through a figure meets the part in front of those the filter counts, though the parts are
 * solid. A part the filter refuses does not count, and any hit on a solid part ends a shadow ray
 * with no question asked.
 **/
void aFiguresPartsAskTheFilter(const Refusing & refusing);

/** A mesh edited into a part of a figure, then out of it, is met as on the CPU each time. **/
void anEditMakesAMeshAPart(GpuDevice & gpu, const Counting & counting);

/**
 * Each edit builds again the geometry it changed, and the scenes that place what changed. It keeps
 * the rest, and the kept traversal meets every ray as the CPU's hierarchy of the edited scene does.
 **/
void anEditRebuildsOnlyWhatItTouched(GpuDevice & gpu, const Counting & counting);

/** A scene that places nothing is traced on the GPU, and every ray misses. **/
void aSceneOfNothingIsMissed(GpuDevice & gpu);

};  // namespace v3d::moya::tracing::cases
