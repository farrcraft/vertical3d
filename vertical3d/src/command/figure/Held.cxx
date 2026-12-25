/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Held.h"

#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/Scene.h>

#include <stdexcept>

namespace v3d::editor::command::figure {

/**
 **/
void give(scene::Scene* scene, const scene::item::flat::Figure& figure, const scene::item::flat::Setup& setup) {
    if (const auto given = scene->setup(figure.id(), setup); !given) {
        throw std::logic_error("a figure's kept records are refused: " + given.error().reason);
    }
}

};  // namespace v3d::editor::command::figure
