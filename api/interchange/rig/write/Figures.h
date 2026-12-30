/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/interchange/Scene.h>

#include <cstddef>
#include <vector>

#include "Document.h"

namespace v3d::interchange::rig::write {

/**
 * Add a scene's cut-out figures to a glTF document that holds the scene's nodes, so that read()
 * gives them again.
 *
 * Each joint's node is given the joint's setup, and each attachment a node of its own. A clip is an
 * animation of its name. V3D_rig holds the rest. A tool without the extension shows each figure in
 * its setup pose with the parts it shows at rest, and plays its joints. A figure whose joints are
 * not nodes of the scene as its rig has them is left out, with a note.
 *
 * @param scene whose figures are written
 * @param textures by figure, and by image of its rig: the texture of the document that the image is
 *        part of
 * @param document what is added to. Its first nodes are the scene's
 **/
void writeFigures(const Scene& scene, const std::vector<std::vector<std::size_t>>& textures, Document* document);

};  // namespace v3d::interchange::rig::write
