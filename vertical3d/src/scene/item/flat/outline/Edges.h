/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Setup.h>

#include <array>
#include <cstddef>
#include <vector>

namespace v3d::editor::scene::item::flat::outline {

/*
 * A figure's edges are those of its meshes. They are numbered from zero across the attachments in
 * their order, whichever of them the slots show. A mesh numbers its edges as its geometry does, so
 * the two sides of an edge have one number. A linked mesh has none of its own, since it shows its
 * source's.
 */

/**
 * The two vertices an edge joins, the lower first.
 **/
using Ends = std::array<v3d::brep::Index, 2>;

/**
 * One edge of a mesh of a figure.
 **/
struct Edge final {
    std::size_t attachment = 0;     /**< an index into the setup's attachments **/
    Ends ends{};                    /**< vertices of the mesh **/

    bool operator==(const Edge& other) const = default;
};

/**
 * @return how many edges an attachment has that are numbered, which is none for any but a mesh
 **/
std::size_t edgeCount(const Attachment& attachment);

/**
 * @return the number of an attachment's first edge, whether or not it has one
 **/
v3d::brep::Index firstEdge(const Setup& setup, std::size_t attachment);

/**
 * @return what each numbered edge of a geometry joins, in the order of their numbers
 **/
std::vector<Ends> endsOf(const v3d::brep::BRep& geometry);

/**
 * @return whether a number names an edge of the figure
 **/
bool hasEdge(const Setup& setup, v3d::brep::Index part);

/**
 * @return the edge each number names, in their order. A number that names none is left out
 **/
std::vector<Edge> edgesAt(const Setup& setup, const std::vector<v3d::brep::Index>& parts);

/**
 * The numbers some edges have in another setup of the figure, where cutting a mesh again has
 * numbered its edges anew. An edge is the one that joins the same two points of the same
 * attachment.
 *
 * @param was the setup the edges are numbered in
 * @param now one whose points sameNumbers() finds are those of the first
 * @return the numbers, rising. An edge that is no longer there is left out
 **/
std::vector<v3d::brep::Index> carried(const Setup& was, const Setup& now, const std::vector<v3d::brep::Index>& parts);

};  // namespace v3d::editor::scene::item::flat::outline
