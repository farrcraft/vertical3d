/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>

#include "Made.h"

#include <boost/shared_ptr.hpp>

namespace v3d::editor::command::chain {

/**
 * Pose joints at their rests, by making their own placements nothing. What they place moves with
 * them. It is keyed at the current frame while auto key is on.
 *
 * @param whole whether every joint of their skeletons is posed so
 **/
[[nodiscard]] Made toRest(const boost::shared_ptr<scene::Scene>& scene, const scene::Items& items, bool whole);

/**
 * Pose joints as they stood when a skin was bound to them, each beneath the joint above it as that
 * one stands now. A mesh whose joints are all so is shown as it was modelled. It is keyed at the
 * current frame while auto key is on.
 *
 * A joint is posed by its own numbers, and keeps its rest. One whose parent the skin does not
 * follow goes to where it was beside the mesh.
 *
 * @param items 3D joints, since only they are bound with a pose that is not their rest
 * @param mesh whose skins say where the joints stood, or an empty pointer for every mesh. It is
 *        refused when two of them say otherwise
 * @param whole whether every joint of their skeletons that a skin follows is posed so
 **/
[[nodiscard]] Made toBind(const boost::shared_ptr<scene::Scene>& scene, const scene::Items& items, const boost::shared_ptr<scene::item::Mesh>& mesh,
    bool whole);

};  // namespace v3d::editor::command::chain
