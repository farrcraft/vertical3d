/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Records.h"

#include <vertical3d/src/scene/deform/Blend.h>
#include <vertical3d/src/scene/deform/Deformer.h>
#include <vertical3d/src/scene/deform/Kind.h>
#include <vertical3d/src/scene/deform/Lattice.h>
#include <vertical3d/src/scene/deform/Stack.h>
#include <vertical3d/src/scene/deform/wrap/Wrap.h>

#include <string>
#include <vector>

#include "Record.h"

namespace v3d::editor::control::deform {

/**
 **/
std::string iconOf(const scene::deform::Kind& kind) {
    if (kind.binds()) {
        return "icon:deformer-skin";
    }
    if (kind.name() == scene::deform::Blend::NAME) {
        return "icon:deformer-blend-shape";
    }
    if (kind.name() == scene::deform::Lattice::NAME) {
        return "icon:deformer-lattice";
    }
    if (kind.name() == scene::deform::wrap::Wrap::NAME) {
        return "icon:deformer-wrap";
    }
    return "icon:deformer";
}

/**
 **/
Record recordOf(const scene::deform::Deformer& deformer) {
    return { .id = deformer.id, .name = deformer.name, .icon = iconOf(*deformer.kind), .on = deformer.on };
}

/**
 **/
std::vector<Record> recordsOf(const scene::deform::Stack& stack) {
    std::vector<Record> made;
    made.reserve(stack.deformers().size());
    for (const scene::deform::Deformer& each : stack.deformers()) {
        made.push_back(recordOf(each));
    }
    return made;
}

};  // namespace v3d::editor::control::deform
