/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Attribute.h"

#include <api/brep/Assign.h>
#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/HalfEdge.h>
#include <api/brep/Index.h>
#include <api/brep/Layer.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/item/Components.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>

#include <cstddef>
#include <expected>
#include <set>
#include <string>
#include <vector>

#include "Modelling.h"

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::command {

namespace {

/**
 * @return what a kind of part is called, in the plural
 **/
std::string plural(scene::item::Component kind) {
    switch (kind) {
        case scene::item::Component::Vertex:
            return "vertices";
        case scene::item::Component::Edge:
            return "edges";
        case scene::item::Component::Face:
            return "faces";
        case scene::item::Component::Handle:
            break;
    }
    return "handles";
}

/**
 * @return what a kind of part is called, in the singular
 **/
std::string singular(scene::item::Component kind) {
    switch (kind) {
        case scene::item::Component::Vertex:
            return "vertex";
        case scene::item::Component::Edge:
            return "edge";
        case scene::item::Component::Face:
            return "face";
        case scene::item::Component::Handle:
            break;
    }
    return "handle";
}

};  // namespace

/**
 **/
Attribute::Attribute(const std::vector<Change>& changes, const std::string& name) :
    changes_(changes),
    name_(name) {
}

/**
 **/
void Attribute::undo() {
    for (const Change& change : changes_) {
        change.mesh->attributes() = change.before;
        change.mesh->touch();
    }
}

/**
 **/
void Attribute::redo() {
    for (const Change& change : changes_) {
        change.mesh->attributes() = change.after;
        change.mesh->touch();
    }
}

/**
 **/
std::string Attribute::name() const {
    return name_;
}

/**
 **/
std::vector<v3d::brep::Index> attributeParts(const scene::Scene& scene, const scene::item::Mesh& item, scene::item::Component kind) {
    const v3d::brep::BRep& mesh = *item.geometry();
    if (kind != scene::item::Component::Edge) {
        const std::size_t count = kind == scene::item::Component::Vertex ? mesh.vertexCount() : mesh.faceCount();
        std::vector<v3d::brep::Index> parts = scene.components().of(item.id(), kind);
        std::erase_if(parts, [count](v3d::brep::Index index) { return index >= count; });
        return parts;
    }
    std::set<v3d::brep::Index> edges;
    for (v3d::brep::Index half = 0; half < mesh.edgeCount(); half++) {
        if (scene.components().edge(item.id(), mesh, half)) {
            edges.insert(mesh.edge(half)->fullEdge());
        }
    }
    return { edges.begin(), edges.end() };
}

/**
 **/
Assigned assign(const boost::shared_ptr<scene::Scene>& scene, scene::item::Component kind, const std::string& name, const Assignment& assignment) {
    std::vector<Attribute::Change> changes;
    bool any = false;
    for (const boost::shared_ptr<scene::item::Mesh>& item : selectedMeshes(*scene)) {
        const std::vector<v3d::brep::Index> parts = attributeParts(*scene, *item, kind);
        if (parts.empty()) {
            continue;
        }
        any = true;
        const boost::shared_ptr<v3d::brep::BRep>& mesh = item->geometry();
        Attribute::Change change{ .mesh = mesh, .before = mesh->attributes(), .after = {} };
        const std::expected<bool, v3d::type::Failure> made = assignment(mesh.get(), parts);
        if (!made) {
            for (const Attribute::Change& done : changes) {
                done.mesh->attributes() = done.before;
                done.mesh->touch();
            }
            return std::unexpected(made.error());
        }
        if (*made) {
            change.after = mesh->attributes();
            changes.push_back(change);
        }
    }
    if (!any) {
        return v3d::type::fail("no " + singular(kind) + " is selected");
    }
    if (changes.empty()) {
        return boost::shared_ptr<Attribute>();
    }
    return boost::make_shared<Attribute>(changes, name);
}

/**
 **/
Assigned shade(const boost::shared_ptr<scene::Scene>& scene, bool flat) {
    return assign(scene, scene::item::Component::Face, flat ? "shade flat" : "shade smooth",
        [flat](v3d::brep::BRep* mesh, const std::vector<v3d::brep::Index>& faces) { return v3d::brep::setFlat(*mesh, faces, flat); });
}

/**
 **/
Assigned sharpen(const boost::shared_ptr<scene::Scene>& scene, bool sharp) {
    return assign(scene, scene::item::Component::Edge, sharp ? "mark sharp" : "clear sharp",
        [sharp](v3d::brep::BRep* mesh, const std::vector<v3d::brep::Index>& edges) { return v3d::brep::setSharp(*mesh, edges, sharp); });
}

/**
 **/
Assigned crease(const boost::shared_ptr<scene::Scene>& scene, scene::item::Component kind, float sharpness) {
    if (kind != scene::item::Component::Edge && kind != scene::item::Component::Vertex) {
        return v3d::type::fail("a crease is on edges or vertices, not " + plural(kind));
    }
    const v3d::brep::Domain domain = kind == scene::item::Component::Edge ? v3d::brep::Domain::Edge : v3d::brep::Domain::Point;
    return assign(scene, kind, sharpness <= 0.0F ? "clear crease" : "crease", [domain, sharpness](v3d::brep::BRep* mesh, const std::vector<v3d::brep::Index>& parts) {
        return v3d::brep::setCrease(*mesh, domain, parts, sharpness);
    });
}

/**
 **/
Assigned colour(const boost::shared_ptr<scene::Scene>& scene, scene::item::Component kind, const glm::vec3& colour) {
    if (kind != scene::item::Component::Vertex && kind != scene::item::Component::Face) {
        return v3d::type::fail("a colour is painted on vertices or faces, not " + plural(kind));
    }
    const v3d::brep::Domain domain = kind == scene::item::Component::Vertex ? v3d::brep::Domain::Point : v3d::brep::Domain::Face;
    const glm::vec4 painted(colour, 1.0F);
    return assign(scene, kind, "color", [domain, painted](v3d::brep::BRep* mesh, const std::vector<v3d::brep::Index>& parts) {
        return v3d::brep::setColor(*mesh, domain, parts, painted);
    });
}

};  // namespace v3d::editor::command
