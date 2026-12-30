/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <string>

#include "Change.h"
#include "outline/Drawing.h"
#include "outline/Ending.h"
#include "outline/Following.h"

#include <glm/vec2.hpp>

namespace v3d::editor::command::figure {

/*
 * What a slot can show that has no image. Each function that adds one adds it to the skin the
 * subject names, or the default one, and a slot that shows nothing shows it. Without a name it is
 * called after its kind, and a name the slot has in the skin takes a number, as Scene::unused()
 * gives it.
 */

/**
 * Add a clip to a slot: a polygon that shows the parts drawn after it only on one side.
 *
 * It is refused for fewer than three points, for one that is not finite, and for an end slot that
 * is the clip's own or is not there.
 *
 * @param subject the figure and the slot
 **/
[[nodiscard]] Change::Made addClip(const Change::Subject& subject, const outline::Drawing& drawing, const outline::Ending& ending, const std::string& name);

/**
 * Add a bounding box, a polygon of at least three points, to a slot.
 **/
[[nodiscard]] Change::Made addBox(const Change::Subject& subject, const outline::Drawing& drawing, const std::string& name);

/**
 * Add a point to a slot.
 * @param rotation in degrees
 **/
[[nodiscard]] Change::Made addPoint(const Change::Subject& subject, const glm::vec2& translation, float rotation, const std::string& name);

/**
 * Add a path of at least two points to a slot. It is refused for handles that are not two for each
 * point.
 **/
[[nodiscard]] Change::Made addPath(const Change::Subject& subject, const outline::Drawing& drawing, const outline::Following& following, const std::string& name);

/**
 * Give a clip, a bounding box or a path other points. As many as it has are weighted as the ones in
 * their places were. Another number of them unbinds it.
 **/
[[nodiscard]] Change::Made drawRegion(const Change::Subject& subject, const outline::Drawing& drawing);

/**
 * Set where a clip ends and which side of it shows.
 **/
[[nodiscard]] Change::Made endClip(const Change::Subject& subject, const outline::Ending& ending);

/**
 * Set whether a path is closed and how distances along it are measured.
 **/
[[nodiscard]] Change::Made changePath(const Change::Subject& subject, const outline::Following& following);

};  // namespace v3d::editor::command::figure
