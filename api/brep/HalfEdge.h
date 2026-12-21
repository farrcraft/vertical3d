/*
 * Vertical3D
 * Copyright(c) 2023 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include "Index.h"

namespace v3d::brep {

/**
 * One side of an edge. It names the vertex it ends at, the face to its left, the half edge
 * running the other way, and the next half edge around its face.
 *
 * It also names the numbered edge it is one side of, which its pair names too, so an attribute
 * on edges has one value for both sides. A half edge stands for a corner as well: the corner of
 * its face at the vertex it ends at.
 **/
class HalfEdge {
 public:
    HalfEdge();
    explicit HalfEdge(Index vert);
    explicit HalfEdge(const HalfEdge & other);
    ~HalfEdge();

    // const, because C++20's reversed candidate for a non-const operator== makes every
    // a == b ambiguous with the b == a it synthesizes
    bool operator == (const HalfEdge & other) const;
    HalfEdge & operator = (const HalfEdge & other);

    Index vertex(void) const;
    Index face(void) const;
    Index pair(void) const;
    Index next(void) const;
    Index fullEdge(void) const;

    void vertex(Index vert);
    void face(Index faceIndex);
    void pair(Index pairIndex);
    void next(Index nextIndex);
    void fullEdge(Index edgeIndex);

 private:
    Index vertex_;  // vertex at end of half edge
    Index face_;  // face to left of edge
    Index pair_;  // the opposite half edge of the same edge
    Index next_;  // next CCW half edge
    Index fullEdge_;  // the numbered edge this half edge and its pair are the sides of
};

};  // namespace v3d::brep
