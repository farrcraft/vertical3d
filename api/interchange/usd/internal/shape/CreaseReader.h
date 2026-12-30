/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/interchange/Mesh.h>
#include <pxr/usd/usd/timeCode.h>
#include <pxr/usd/usdGeom/mesh.h>

#include <string>
#include <vector>

/**
 * What a stage holds of a mesh's shape beside its points and faces.
 **/
namespace v3d::interchange::usd::internal::shape {

/**
 * Reads a mesh's creases along edges and at points.
 **/
class CreaseReader final {
 public:
    /**
     * @param rest the time the stage is read at
     * @param notes gains a line for each thing left out
     **/
    CreaseReader(pxr::UsdTimeCode rest, std::vector<std::string>* notes);

    void read(const pxr::UsdGeomMesh& source, Mesh* mesh) const;

 private:
    /**
     * The sharpness of an infinitely sharp crease, as OpenSubdiv takes it.
     **/
    static constexpr float SHARPEST = 10.0F;

    /**
     * @return a sharpness clamped to the range from 0 to 10
     **/
    static float sharpnessOf(float sharpness);

    /**
     * @return whether a point index from the file names one of a mesh's points
     **/
    static bool hasPoint(const Mesh& mesh, int index);

    /**
     * Read the creases along edges. Creases whose points or sharpnesses do not match them are left
     * out with a note, and so is an edge that names a point the mesh does not have.
     **/
    void addEdges(const pxr::UsdGeomMesh& source, Mesh* mesh) const;

    /**
     * Read the creases at points. Corners whose sharpnesses do not match them are left out with a
     * note, and so is one at a point the mesh does not have.
     **/
    void addPoints(const pxr::UsdGeomMesh& source, Mesh* mesh) const;

    pxr::UsdTimeCode rest_;
    std::vector<std::string>* notes_;
};

};  // namespace v3d::interchange::usd::internal::shape
