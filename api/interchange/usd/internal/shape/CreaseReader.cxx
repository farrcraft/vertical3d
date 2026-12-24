/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "CreaseReader.h"

#include <api/interchange/Mesh.h>
#include <api/interchange/usd/internal/Values.h>
#include <pxr/base/vt/array.h>
#include <pxr/usd/usd/timeCode.h>
#include <pxr/usd/usdGeom/mesh.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace v3d::interchange::usd::internal::shape {

CreaseReader::CreaseReader(pxr::UsdTimeCode rest, std::vector<std::string>* notes) : rest_(rest), notes_(notes) {
}

void CreaseReader::read(const pxr::UsdGeomMesh& source, Mesh* mesh) const {
    addEdges(source, mesh);
    addPoints(source, mesh);
}

float CreaseReader::sharpnessOf(float sharpness) {
    return std::clamp(sharpness, 0.0F, SHARPEST);
}

bool CreaseReader::hasPoint(const Mesh& mesh, int index) {
    return index >= 0 && static_cast<std::size_t>(index) < mesh.points.size();
}

void CreaseReader::addEdges(const pxr::UsdGeomMesh& source, Mesh* mesh) const {
    const pxr::VtArray<int> indices = valueOf(source.GetCreaseIndicesAttr(), rest_, pxr::VtArray<int>());
    const pxr::VtArray<int> lengths = valueOf(source.GetCreaseLengthsAttr(), rest_, pxr::VtArray<int>());
    const pxr::VtArray<float> sharpnesses = valueOf(source.GetCreaseSharpnessesAttr(), rest_, pxr::VtArray<float>());
    if (lengths.empty()) {
        return;
    }
    std::size_t edges = 0;
    std::size_t total = 0;
    for (const int length : lengths) {
        edges += static_cast<std::size_t>(std::max(length - 1, 0));
        total += static_cast<std::size_t>(std::max(length, 0));
    }
    // one sharpness for each crease, or one for each edge along the creases
    const bool perEdge = sharpnesses.size() == edges;
    if (total != indices.size() || (sharpnesses.size() != lengths.size() && !perEdge)) {
        notes_->push_back("mesh " + mesh->name + " has creases whose points or sharpnesses do not match them, and they are left out");
        return;
    }
    std::size_t first = 0;
    std::size_t edge = 0;
    bool outside = false;
    for (std::size_t crease = 0; crease < lengths.size(); crease++) {
        const auto length = static_cast<std::size_t>(std::max(lengths[crease], 0));
        for (std::size_t along = first; along + 1 < first + length; along++) {
            const float sharpness = sharpnesses[perEdge ? edge : crease];
            edge++;
            if (!hasPoint(*mesh, indices[along]) || !hasPoint(*mesh, indices[along + 1])) {
                outside = true;
                continue;
            }
            mesh->creases.push_back({ .from = static_cast<std::uint32_t>(indices[along]), .to = static_cast<std::uint32_t>(indices[along + 1]),
                .sharpness = sharpnessOf(sharpness) });
        }
        first += length;
    }
    if (outside) {
        notes_->push_back("mesh " + mesh->name + " has creases along points it does not have, and they are left out");
    }
}

void CreaseReader::addPoints(const pxr::UsdGeomMesh& source, Mesh* mesh) const {
    const pxr::VtArray<int> corners = valueOf(source.GetCornerIndicesAttr(), rest_, pxr::VtArray<int>());
    const pxr::VtArray<float> sharpnesses = valueOf(source.GetCornerSharpnessesAttr(), rest_, pxr::VtArray<float>());
    if (corners.size() != sharpnesses.size()) {
        notes_->push_back("mesh " + mesh->name + " has corners whose sharpnesses do not match them, and they are left out");
        return;
    }
    bool outside = false;
    for (std::size_t corner = 0; corner < corners.size(); corner++) {
        if (!hasPoint(*mesh, corners[corner])) {
            outside = true;
            continue;
        }
        mesh->pointCreases.push_back({ .point = static_cast<std::uint32_t>(corners[corner]), .sharpness = sharpnessOf(sharpnesses[corner]) });
    }
    if (outside) {
        notes_->push_back("mesh " + mesh->name + " has corners at points it does not have, and they are left out");
    }
}

};  // namespace v3d::interchange::usd::internal::shape
