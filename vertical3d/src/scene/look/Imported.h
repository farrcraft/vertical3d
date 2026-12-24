/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/interchange/Scene.h>
#include <api/material/Material.h>

#include <string>
#include <vector>

/**
 * What the materials of a scene need of the meshes that wear them: the inputs a material sets, and
 * a file's materials made to read the layers an import names.
 **/
namespace v3d::editor::scene::look {

/**
 * The materials an interchange scene becomes, in its order, each with a new id.
 *
 * An import names a mesh's first UV set uv and its first colour color, whatever the file calls
 * them. A material reads them by those names, as the meshes that wear it have them:
 *
 * - a texture that names a mesh's first UV set, or a set the mesh does not have, reads the first,
 *   and so does an attribute that gives a texture its place;
 * - an attribute that names a mesh's first UV set or its first colour reads that layer;
 * - any other name is kept.
 *
 * A name that meshes with the same material would each have read differently is kept, with a note.
 *
 * A material with neither a surface nor a volume is given OpenPBR Surface with no input set, so
 * that it can be edited and rendered. An input whose value a scene document could not hold, such
 * as a number that is not finite, is left out with a note.
 *
 * @param notes receives a line for each of those
 **/
std::vector<v3d::material::Material> importMaterials(const v3d::interchange::Scene& scene, std::vector<std::string>* notes);

};  // namespace v3d::editor::scene::look
