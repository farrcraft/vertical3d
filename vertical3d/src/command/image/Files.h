/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/command/figure/Picture.h>

#include <string>

#include "Change.h"

namespace v3d::editor::command::image {

/**
 * Give an image file's record a name, made unique as Scene::unused() makes it. The file keeps its
 * own.
 **/
[[nodiscard]] Change::Made rename(const Change::Subject& subject, const std::string& name);

/**
 * Have a record name another file, or the same one with the size it has now. Everything that shows
 * the record shows that file, at the size it has already. It is refused when another record names
 * the file, or when a rectangle of the record is not within its size.
 **/
[[nodiscard]] Change::Made moveTo(const Change::Subject& subject, const figure::Picture& picture);

/**
 * Set how many of a record's pixels make a unit. What shows it keeps its size.
 * @param pixelsPerUnit a number above zero
 **/
[[nodiscard]] Change::Made scale(const Change::Subject& subject, float pixelsPerUnit);

};  // namespace v3d::editor::command::image
