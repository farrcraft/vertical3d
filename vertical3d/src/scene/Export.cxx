/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Export.h"

#include <vertical3d/src/scene/Exporter.h>

#include "Scene.h"

namespace v3d::editor::scene {

Export exportScene(const Scene& scene) {
    return Exporter(scene).run();
}

};  // namespace v3d::editor::scene
