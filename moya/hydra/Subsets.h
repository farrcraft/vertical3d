/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <pxr/imaging/hd/dataSource.h>
#include <pxr/pxr.h>
#include <pxr/usd/sdf/path.h>

#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "prim/Mesh.h"
#include "prim/Placing.h"
#include "Setter.h"

namespace v3d::moya::hydra {

/**
 * The geometry subset prims the walk reads: the faces of the mesh above each, and the materials
 * bound to them. They become the mesh's slots.
 *
 * **Slot 0 is the mesh's own binding**, which every face in no subset takes. Each subset bound to a
 * material takes the next slot, in the order of the subsets' paths. A subset bound as its mesh is
 * takes none, since a subset with no binding of its own inherits the mesh's.
 *
 * **What a mesh cannot take is logged and left out**: a subset of anything but faces, an index of
 * no face, and a face a subset before it took.
 **/
class Subsets final {
 public:
    /** A subset prim: its faces, by the mesh's own numbering, and the material of each purpose. **/
    struct Subset {
        std::vector<std::int32_t> faces;
        prim::Placing::Bindings bindings;
    };

    /** The subsets of a mesh that take slots, in the order of their slots, each by its path. **/
    using Slotted = std::vector<std::pair<PXR_NS::SdfPath, const Subset *>>;

    explicit Subsets(Setter & setter);

    /** Reads a subset prim, in place of what was read of it before. **/
    void read(const PXR_NS::SdfPath & path, const PXR_NS::HdContainerDataSourceHandle & prim);

    /** Whether it holds the subset of a path. **/
    bool holds(const PXR_NS::SdfPath & path) const;

    /** Forgets the subset of a path. Whether it held one. **/
    bool remove(const PXR_NS::SdfPath & path);

    /** Forgets every subset under a path. Whether it held any. **/
    bool removeUnder(const PXR_NS::SdfPath & path);

    /** The subsets of the mesh of a path that take slots, given the mesh's own bindings. **/
    Slotted of(const PXR_NS::SdfPath & mesh, const prim::Placing::Bindings & bindings) const;

    /** The slot of each face a mesh is made with, or none when no subset of it takes a slot. **/
    std::vector<std::int32_t> slots(const PXR_NS::SdfPath & mesh, const prim::Placing::Bindings & bindings, const prim::Mesh::Faces & faces) const;

 private:
    Setter & setter_;
    std::map<PXR_NS::SdfPath, Subset> subsets_;
};

};  // namespace v3d::moya::hydra
