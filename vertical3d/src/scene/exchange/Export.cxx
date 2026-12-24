/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Export.h"

#include <vertical3d/src/scene/exchange/Exporter.h>
#include <vertical3d/src/scene/Scene.h>

namespace v3d::editor::scene::exchange {

Export exportScene(const Scene& scene) {
    return Exporter(scene).run();
}

};  // namespace v3d::editor::scene::exchange
