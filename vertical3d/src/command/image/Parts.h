/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/scene/image/Area.h>
#include <vertical3d/src/scene/image/Part.h>

#include <optional>
#include <string>
#include <vector>

#include "Change.h"

namespace v3d::editor::command::image {

/**
 * Set every part of an image file's record, with the layers of those that are one. A part that
 * keeps its id is still shown by what showed it, and one with an id of 0 takes a new one.
 **/
[[nodiscard]] Change::Made setParts(const Change::Subject& subject, const std::vector<scene::image::Part>& parts);

/**
 * Add a part after the others.
 *
 * @param name what it is called, or empty for the record's name. A name the record has takes a
 *        number, as Scene::unused() gives it
 * @param area the rectangle of the image it is, or nothing for the whole of it
 **/
[[nodiscard]] Change::Made addPart(const Change::Subject& subject, const std::string& name, const std::optional<scene::image::Area>& area);

/**
 * Give the part a subject names a name, made unique in its record as addPart() makes it. A layer
 * keeps the name its painted file has for it.
 **/
[[nodiscard]] Change::Made renamePart(const Change::Subject& subject, const std::string& name);

/**
 * Set the rectangle the part a subject names is, or have it be the whole image. What shows it keeps
 * its size. It is refused for a layer, whose place is its frame's.
 **/
[[nodiscard]] Change::Made placePart(const Change::Subject& subject, const std::optional<scene::image::Area>& area);

/**
 * Take out the part a subject names. It is refused when a figure shows it.
 **/
[[nodiscard]] Change::Made removePart(const Change::Subject& subject);

};  // namespace v3d::editor::command::image
