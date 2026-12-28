/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/scene/item/flat/Joint.h>

#include <cstddef>
#include <string>
#include <vector>

#include "Change.h"

#include <boost/shared_ptr.hpp>

namespace v3d::editor::command::figure {

/*
 * The subject's skin is the one a function changes, and empty it is the one the figure shows.
 */

/**
 * Add a skin that holds nothing and owns no joint, after the others.
 *
 * @param subject the figure, whose skin is not read
 * @param name what it is called, or empty for "skin". A name another skin has takes a number, as
 *        Scene::unused() gives it
 **/
[[nodiscard]] Change::Made addSkin(const Change::Subject& subject, const std::string& name);

/**
 * Take a skin out, with the attachments no other skin holds and the meshes linked to them. The
 * joints it alone owned are there with every skin, and a figure that wears it shows the default
 * one. It is refused for the default skin.
 **/
[[nodiscard]] Change::Made removeSkin(const Change::Subject& subject);

/**
 * Add a skin directly after another that holds the same attachments and owns the same joints.
 * @param name what it is called, made unique as addSkin() makes it, or empty for the other's name
 **/
[[nodiscard]] Change::Made duplicateSkin(const Change::Subject& subject, const std::string& name);

/**
 * Give a skin a name, made unique as addSkin() makes it.
 **/
[[nodiscard]] Change::Made renameSkin(const Change::Subject& subject, const std::string& name);

/**
 * Move a skin among the others. The default skin stays the first, so it is refused for that skin
 * and for its place.
 * @param place its place once it has moved, from 1
 **/
[[nodiscard]] Change::Made reorderSkin(const Change::Subject& subject, std::size_t place);

/**
 * Have the figure wear a skin.
 * @param subject the figure and the skin, which is the default one when it is empty
 **/
[[nodiscard]] Change::Made wearSkin(const Change::Subject& subject);

/**
 * Put an attachment into a skin as well. It is refused when the skin holds another of its slot and
 * its name.
 *
 * @param subject the attachment, with the skin to find it in as a region's change takes it
 * @param into the name of the skin that takes it
 **/
[[nodiscard]] Change::Made putInSkin(const Change::Subject& subject, const std::string& into);

/**
 * Take an attachment out of a skin. It is refused when no other skin holds it, since nothing could
 * show it any more.
 **/
[[nodiscard]] Change::Made takeFromSkin(const Change::Subject& subject);

/**
 * Give a skin joints to own, or take them from it. It is refused for a joint of another figure.
 **/
[[nodiscard]] Change::Made ownJoints(const Change::Subject& subject, const std::vector<boost::shared_ptr<scene::item::flat::Joint>>& joints);
[[nodiscard]] Change::Made disownJoints(const Change::Subject& subject, const std::vector<boost::shared_ptr<scene::item::flat::Joint>>& joints);

};  // namespace v3d::editor::command::figure
