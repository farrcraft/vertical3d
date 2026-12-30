/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Document.h"

#include "Counted.h"
#include "Outcome.h"

#include <api/type/Failure.h>
#include <vertical3d/src/command/Command.h>
#include <vertical3d/src/command/Deform.h>
#include <vertical3d/src/command/Together.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>

#include <expected>
#include <string>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::editor::document {

Outcome Document::addDeformer(const scene::Meshes& meshes, const std::string& kind, const std::string& name) {
    if (meshes.empty()) {
        return v3d::type::fail("add deformer: a mesh is given or selected");
    }
    std::vector<boost::shared_ptr<command::Command>> each;
    std::string said;
    for (const boost::shared_ptr<scene::item::Mesh>& mesh : meshes) {
        const command::Deform::Made made = command::Deform::add(scene_, mesh, kind, name);
        if (!made) {
            return std::unexpected(made.error());
        }
        each.push_back(*made);
        said = (*made)->said();
    }
    if (meshes.size() > 1) {
        said = "added " + name + " to " + counted(meshes.size(), "mesh", "meshes");
    }
    return commit(boost::make_shared<command::Together>("add deformer", each), said);
}

};  // namespace v3d::editor::document
