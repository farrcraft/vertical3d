/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Modelling.h"

#include <api/brep/BRep.h>
#include <api/brep/HalfEdge.h>
#include <api/brep/Index.h>
#include <api/brep/Operations.h>
#include <api/brep/Topology.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/item/Components.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <cstddef>
#include <expected>
#include <functional>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

#include "Topology.h"

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::editor::command {

namespace {

/**
 * What an operation on faces gives back: the new faces, or why it made none.
 **/
using Faced = std::expected<std::vector<v3d::brep::Index>, v3d::type::Failure>;

/**
 * Every selected mesh item whose geometry no earlier one shows, in scene order. Two items may
 * share one mesh, and an operation runs on it once, with the selection of the first of them.
 **/
scene::Meshes selectedMeshes(const scene::Scene& scene) {
    scene::Meshes meshes;
    for (const boost::shared_ptr<scene::item::Mesh>& item : scene.selected<scene::item::Mesh>()) {
        const bool seen = std::any_of(meshes.begin(), meshes.end(),
            [&item](const boost::shared_ptr<scene::item::Mesh>& other) { return other->geometry() == item->geometry(); });
        if (!seen) {
            meshes.push_back(item);
        }
    }
    return meshes;
}

/**
 * The selected parts of one kind of a mesh item that its geometry holds, rising.
 **/
std::vector<v3d::brep::Index> selectedParts(const scene::Scene& scene, const scene::item::Mesh& item, scene::item::Component kind, std::size_t count) {
    std::vector<v3d::brep::Index> parts = scene.components().of(item.id(), kind);
    std::erase_if(parts, [count](v3d::brep::Index index) { return index >= count; });
    return parts;
}

/**
 * Give one item a new selection of one kind of part after its geometry has changed. Every
 * other item that shows the geometry loses its component selection, since an index it held
 * could name another part now.
 **/
void reselect(scene::Scene* scene, const scene::item::Mesh& item, scene::item::Component kind, const std::vector<v3d::brep::Index>& parts) {
    scene->deselectComponents(item.geometry().get());
    for (const v3d::brep::Index part : parts) {
        scene->components().select(item.id(), kind, part, true);
    }
}

/**
 * Run an operation on the selected faces of each selected mesh that has any, and record one
 * change for each. The operation keeps the faces' indices, so the faces stay selected. When it
 * refuses one mesh, the meshes it already changed are put back as they were.
 *
 * @return the change, or why there is none: no face is selected, or the operation refused
 **/
Modelled onSelectedFaces(const boost::shared_ptr<scene::Scene>& scene, const std::string& name,
    const std::function<Faced(v3d::brep::BRep*, const std::vector<v3d::brep::Index>&)>& operation) {
    std::vector<Topology::Change> changes;
    for (const boost::shared_ptr<scene::item::Mesh>& item : selectedMeshes(*scene)) {
        const boost::shared_ptr<v3d::brep::BRep>& mesh = item->geometry();
        const std::vector<v3d::brep::Index> faces = selectedParts(*scene, *item, scene::item::Component::Face, mesh->faceCount());
        if (faces.empty()) {
            continue;
        }
        Topology::Change change;
        change.mesh = mesh;
        change.before = mesh->snapshot();
        if (const Faced made = operation(mesh.get(), faces); !made) {
            for (const Topology::Change& done : changes) {
                done.mesh->restore(done.before);
            }
            return std::unexpected(made.error());
        }
        change.after = mesh->snapshot();
        changes.push_back(change);
        reselect(scene.get(), *item, scene::item::Component::Face, faces);
    }
    if (changes.empty()) {
        return v3d::type::fail("no face is selected");
    }
    return boost::make_shared<Topology>(scene, changes, name);
}

/**
 * The one mesh item whose selected vertices an operation works on, and those vertices.
 *
 * @return false when vertices of two meshes are selected
 **/
bool selectedVertices(const scene::Scene& scene, boost::shared_ptr<scene::item::Mesh>* owner, std::vector<v3d::brep::Index>* vertices) {
    std::vector<std::pair<boost::shared_ptr<scene::item::Mesh>, std::vector<v3d::brep::Index>>> found;
    for (const boost::shared_ptr<scene::item::Mesh>& item : selectedMeshes(scene)) {
        std::vector<v3d::brep::Index> parts =
            selectedParts(scene, *item, scene::item::Component::Vertex, item->geometry()->vertexCount());
        if (!parts.empty()) {
            found.emplace_back(item, std::move(parts));
        }
    }
    if (found.size() > 1) {
        return false;
    }
    if (!found.empty()) {
        *owner = found.front().first;
        *vertices = found.front().second;
    }
    return true;
}

};  // namespace

/**
 **/
Modelled splitEdges(const boost::shared_ptr<scene::Scene>& scene) {
    std::vector<Topology::Change> changes;
    for (const boost::shared_ptr<scene::item::Mesh>& item : selectedMeshes(*scene)) {
        const boost::shared_ptr<v3d::brep::BRep>& mesh = item->geometry();
        // a selected edge is either of its halves, and is split once through the half that
        // stands for it
        std::vector<v3d::brep::Index> edges;
        for (v3d::brep::Index id = 0; id < mesh->edgeCount(); id++) {
            if (v3d::brep::ownsEdge(*mesh, id) && scene->components().edge(item->id(), *mesh, id)) {
                edges.push_back(id);
            }
        }
        if (edges.empty()) {
            continue;
        }

        Topology::Change change;
        change.mesh = mesh;
        change.before = mesh->snapshot();
        std::vector<v3d::brep::Index> halves;
        for (const v3d::brep::Index edge : edges) {
            if (!v3d::brep::splitEdge(*mesh, edge)) {
                continue;
            }
            // the half edge now ends at the new vertex, and the next one carries on beyond it
            halves.push_back(edge);
            halves.push_back(mesh->edge(edge)->next());
        }
        change.after = mesh->snapshot();
        changes.push_back(change);
        reselect(scene.get(), *item, scene::item::Component::Edge, halves);
    }
    if (changes.empty()) {
        return v3d::type::fail("no edge is selected");
    }
    return boost::make_shared<Topology>(scene, changes, "split edge");
}

/**
 **/
Modelled splitFace(const boost::shared_ptr<scene::Scene>& scene) {
    boost::shared_ptr<scene::item::Mesh> item;
    std::vector<v3d::brep::Index> vertices;
    if (!selectedVertices(*scene, &item, &vertices)) {
        return v3d::type::fail("the two vertices are in different meshes");
    }
    if (vertices.size() != 2) {
        return v3d::type::fail("it needs exactly two vertices selected, and " + std::to_string(vertices.size()) + " are");
    }

    // any face both are corners of will do, and the first that can be split is
    const boost::shared_ptr<v3d::brep::BRep>& owner = item->geometry();
    const std::vector<v3d::brep::Index> firstFaces = v3d::brep::facesAround(*owner, vertices[0]);
    const std::vector<v3d::brep::Index> secondFaces = v3d::brep::facesAround(*owner, vertices[1]);
    std::vector<v3d::brep::Index> shared;
    std::set_intersection(firstFaces.begin(), firstFaces.end(), secondFaces.begin(), secondFaces.end(),
        std::back_inserter(shared));

    const v3d::brep::BRep::Snapshot before = owner->snapshot();
    for (const v3d::brep::Index face : shared) {
        if (v3d::brep::splitFace(*owner, face, vertices[0], vertices[1])) {
            const Topology::Change change{.mesh = owner, .before = before, .after = owner->snapshot()};
            // a split adds parts and renumbers none, so the two vertices stay selected
            reselect(scene.get(), *item, scene::item::Component::Vertex, vertices);
            return boost::make_shared<Topology>(scene, std::vector<Topology::Change>{change}, "split face");
        }
    }
    return v3d::type::fail(shared.empty() ? "the two vertices are not corners of one face" :
        "the two vertices are next to each other on every face they share");
}

/**
 **/
Modelled extrudeFaces(const boost::shared_ptr<scene::Scene>& scene) {
    return onSelectedFaces(scene, "extrude face", [](v3d::brep::BRep* mesh, const std::vector<v3d::brep::Index>& faces) {
        return v3d::brep::extrudeFaces(*mesh, faces);
    });
}

/**
 **/
Modelled insetFaces(const boost::shared_ptr<scene::Scene>& scene) {
    return onSelectedFaces(scene, "inset face", [](v3d::brep::BRep* mesh, const std::vector<v3d::brep::Index>& faces) {
        return v3d::brep::insetFaces(*mesh, faces, insetFraction);
    });
}

/**
 **/
Modelled mergeVertices(const boost::shared_ptr<scene::Scene>& scene) {
    boost::shared_ptr<scene::item::Mesh> item;
    std::vector<v3d::brep::Index> vertices;
    if (!selectedVertices(*scene, &item, &vertices)) {
        return v3d::type::fail("the vertices are in different meshes");
    }
    if (vertices.size() < 2) {
        return v3d::type::fail("it needs at least two vertices selected, and " + std::to_string(vertices.size()) + " are");
    }

    const boost::shared_ptr<v3d::brep::BRep>& owner = item->geometry();
    const v3d::brep::BRep::Snapshot before = owner->snapshot();
    const std::expected<v3d::brep::Index, v3d::type::Failure> merged = v3d::brep::mergeVertices(*owner, vertices);
    if (!merged) {
        return std::unexpected(merged.error());
    }
    const Topology::Change change{.mesh = owner, .before = before, .after = owner->snapshot()};
    // the merge renumbers the mesh, so the merged vertex is all that is selected after it
    reselect(scene.get(), *item, scene::item::Component::Vertex, { *merged });
    return boost::make_shared<Topology>(scene, std::vector<Topology::Change>{change}, "merge vertices");
}

};  // namespace v3d::editor::command
