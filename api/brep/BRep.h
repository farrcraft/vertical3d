/*
 * Vertical3D
 * Copyright(c) 2023 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>
#include <api/type/geometry/AABBox.h>

#include <cstdint>
#include <expected>
#include <string>
#include <vector>

#include "Attributes.h"
#include "Vertex.h"
#include "HalfEdge.h"
#include "Face.h"

#include <boost/shared_ptr.hpp>

/**
 * Boundary representation meshes: faces, half-edges and vertices with their topology, and the
 * operations the editor models with.
 **/
namespace v3d::brep {

/**
 * A boundary representation mesh.
 *
 * It is geometry alone: it has no id and no placement, and is described about its own origin.
 * Whatever holds it gives it both, and whatever selects its parts keeps the selection. A copy
 * is a separate mesh with the same parts.
 *
 * It counts its changes. Adding a part and restoring a snapshot each add one to changes(), and
 * so does every function in Operations.h, which work through them. A part changed in place,
 * through the pointer vertex(), edge() or face() returns, is not counted, so the code changing
 * it calls touch(). Code that changes an attribute's values through attributes() calls it too.
 *
 * Its edges are numbered. Both half edges of a pair name one numbered edge, and a half edge
 * with no pair names one of its own. An attribute on edges holds a value for each number.
 *
 * Its attributes are named values on its points, edges, faces and corners. Adding a part gives
 * every attribute on that part's domain the type's zero, which the operation adding it replaces
 * where it has a better value.
 *
 * It has a list of named material slots. A face is in the slot whose place in the list the
 * MATERIAL attribute holds for it. A face whose number is no slot's is in none, and so is every
 * face of a mesh with no such attribute. The mesh does not hold a slot's material: each item that
 * shows the mesh does. Slots.h has the functions that change the list and keep the faces' numbers
 * with it.
 *
 * It has a list of named weight groups. The WEIGHTS attribute holds which of them each point is in,
 * by place in the list, and the point's weight in each. The mesh does not say what a group stands
 * for. weight/Groups.h has the functions that change the list and keep the points' numbers with it.
 **/
class BRep {
 public:
        BRep();
        ~BRep();

        static const Index INVALID_ID;

        /**
         * A component by index, or null when the mesh holds no such one. faceLoop() in
         * Topology.h lists the half edges of a face.
         **/
        HalfEdge * edge(Index index);
        Face * face(Index index);
        Vertex * vertex(Index vert);
        const HalfEdge * edge(Index index) const;
        const Face * face(Index index) const;
        const Vertex * vertex(Index vert) const;

        /**
         * Whether every reference the mesh holds is to something it holds. A half edge's
         * vertex and numbered edge, and a face's edge, must always be valid. A half edge's face,
         * pair and next may also be INVALID_ID. A next chain that does not close is allowed:
         * an unfinished modelling operation leaves one, and faceLoop() stops on it. Every
         * attribute must hold one value for each part of its domain, and every slot must have a
         * name that no other has. A face's slot number may name no slot. Every weight group must
         * have a name that no other has too, and a point may be in no group the mesh does not hold.
         *
         * @return nothing, or what is wrong, for a caller to report
         **/
        [[nodiscard]] std::expected<void, v3d::type::Failure> validate(void) const;

        /**
         * Whether the mesh is sound enough for an operation that changes its topology to be
         * checked against. It checks everything validate() checks. It also checks that every
         * pair is mutual and names one numbered edge, which no other half edge names, and that
         * every face's next chain closes. Every half edge in a face's loop
         * must name that face, and no two half edges of one face may run between the same two
         * vertices. An edge with no pair is allowed, because an open mesh has a boundary.
         *
         * @return nothing, or what is wrong, naming the part
         **/
        [[nodiscard]] std::expected<void, v3d::type::Failure> validateStrict(void) const;

        v3d::type::geometry::AABBox bound(void) const;

        /**
         * The mesh's parts, attributes, slots and weight groups as they stand. A topology command
         * keeps one from before an operation and one from after it, and puts either back whole. An
         * undo therefore restores the numbering, the attributes, the slots and the groups as well
         * as the shape.
         **/
        struct Snapshot {
            std::vector<Vertex> vertices;
            std::vector<HalfEdge> edges;
            std::vector<Face> faces;
            std::size_t fullEdges = 0;
            Attributes attributes;
            std::vector<std::string> slots;
            std::vector<std::string> groups;
        };

        Snapshot snapshot(void) const;

        /**
         * Replace the parts, the attributes, the slots and the groups with a snapshot's.
         **/
        void restore(const Snapshot & snapshot);

        /**
         * @return how many times the mesh has been changed. It never goes down
         **/
        std::uint64_t changes(void) const noexcept;

        /**
         * Count a change made to a part in place.
         **/
        void touch(void) noexcept;

        size_t vertexCount(void) const;
        size_t edgeCount(void) const;
        size_t faceCount(void) const;

        /**
         * @return how many numbered edges there are
         **/
        size_t fullEdgeCount(void) const;

        /**
         * How many parts each attribute domain has, for Attributes::add() and validate().
         **/
        Attributes::Counts counts(void) const;

        Index addVertex(const Vertex & v);
        Index addFace(const Face & newFace);

        /**
         * Add a half edge. One that names no numbered edge is given a new one.
         **/
        Index addEdge(const HalfEdge & newEdge);

        /**
         * Add a numbered edge for half edges to name.
         **/
        Index addFullEdge(void);

        /**
         * Number the edges from the pairs alone, one number for each pair and for each half
         * edge without one, in the order of their half edges. It is for a mesh whose numbering
         * was not kept, and gives every attribute on edges the type's zero. A pair the mesh does
         * not hold counts as none.
         **/
        void numberEdges(void);

        const Attributes & attributes(void) const noexcept;
        Attributes & attributes(void) noexcept;

        /**
         * The names of the material slots, in order. Code that changes them through this calls
         * touch().
         **/
        const std::vector<std::string> & slots(void) const noexcept;
        std::vector<std::string> & slots(void) noexcept;

        /**
         * The names of the weight groups, in order. Code that changes them through this calls
         * touch().
         **/
        const std::vector<std::string> & groups(void) const noexcept;
        std::vector<std::string> & groups(void) noexcept;

 private:
        /**
         * Whether every name of a list is there and is its own.
         *
         * @param kind what the names are of, for the reason
         **/
        static std::expected<void, v3d::type::Failure> namesSound(const std::vector<std::string> & names, const std::string & kind);

        /**
         * Whether every point's list names weight groups the mesh holds.
         **/
        std::expected<void, v3d::type::Failure> groupsHeld(void) const;

        /**
         * Whether a reference is to something there are this many of, or is the sentinel where one
         * may be absent.
         **/
        static bool refers(Index reference, std::size_t count, bool optional);

        /**
         * Whether every half edge that has a pair is that pair's pair, and not its own, and the
         * two name one numbered edge that no other half edge names.
         **/
        static std::expected<void, v3d::type::Failure> pairsMutual(const BRep & mesh);

        /**
         * Whether a face's next chain closes, every half edge on it names the face, and no two of
         * them run between the same two vertices. The mesh has passed validate(), so every index it
         * holds is in range or INVALID_ID.
         **/
        static std::expected<void, v3d::type::Failure> loopSound(const BRep & mesh, Index face);

        std::vector<Vertex> vertices_;
        std::vector<Face> faces_;
        std::vector<HalfEdge> edges_;
        std::size_t fullEdges_ = 0;
        Attributes attributes_;
        std::vector<std::string> slots_;
        std::vector<std::string> groups_;
        std::uint64_t changes_ = 0;
};


};  // namespace v3d::brep
