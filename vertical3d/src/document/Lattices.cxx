/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Document.h"

#include "Outcome.h"

#include <vertical3d/src/command/lattice/Change.h>
#include <vertical3d/src/scene/item/lattice/Cage.h>
#include <vertical3d/src/scene/item/lattice/Lattice.h>

#include <expected>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::editor::document {

Outcome Document::createLattice(const scene::item::lattice::Cage& cage) {
    const boost::shared_ptr<scene::item::lattice::Lattice> lattice = boost::make_shared<scene::item::lattice::Lattice>();
    lattice->cage(cage);
    return create(lattice, "lattice");
}

Outcome Document::deform(const command::lattice::Made& made) {
    if (!made) {
        return std::unexpected(made.error());
    }
    if (!made->command) {
        return Done{ .message = made->said, .undoable = false };
    }
    return commit(made->command, made->said);
}

};  // namespace v3d::editor::document
