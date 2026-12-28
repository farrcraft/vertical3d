/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/store/Project.h>

#include <optional>
#include <string>
#include <vector>

#include "Change.h"
#include "Picture.h"
#include "Showing.h"

#include <boost/shared_ptr.hpp>
#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::command::figure {

/*
 * A region is any attachment here, whatever its kind, unless a function says otherwise.
 */

/**
 * The numbers of a region to set. One left out stays as it is.
 **/
struct Placing final {
    std::optional<glm::vec2> translation{};
    std::optional<float> rotation{};        /**< in degrees **/
    std::optional<glm::vec2> scale{};
    std::optional<glm::vec2> size{};        /**< the width and the height before the scale **/
};

/**
 * Give each picture a slot and a region of its own on a joint, both named after the file. They are
 * in the order given: each is in front of the one before, and all are in front of the others.
 * A region has its middle at the joint, and the size of the picture at its file's pixels to a unit.
 *
 * @param subject the figure, whose slot is not read
 **/
[[nodiscard]] Change::Made addImages(const Change::Subject& subject, const boost::shared_ptr<const store::Project>& project,
    const boost::shared_ptr<scene::item::flat::Joint>& joint, const std::vector<Picture>& pictures);

/**
 * Add a region to a slot, and to the skin the subject names or the default one. It shows a sequence
 * of pictures, of which the first is shown at rest, and is sized by it. A slot that shows nothing
 * shows it.
 *
 * @param subject the figure and the slot
 * @param name what it is called, or empty for the first file's name. A name the slot has in the
 *        skin takes a number, as Scene::unused() gives it
 **/
[[nodiscard]] Change::Made addRegion(const Change::Subject& subject, const boost::shared_ptr<const store::Project>& project,
    const std::vector<Picture>& pictures, const std::string& name);

/**
 * Take a region out of its slot and of every skin. A slot that showed it shows nothing, unless
 * another skin gives it a region of that name. The meshes linked to it go with it.
 **/
[[nodiscard]] Change::Made removeRegion(const Change::Subject& subject);

/**
 * Give a region a name, made unique in its slot as addRegion() makes it. A slot that shows it goes
 * on showing it, unless another skin gives the slot a region of the old name.
 **/
[[nodiscard]] Change::Made renameRegion(const Change::Subject& subject, const std::string& name);

/**
 * Set where a region stands on its joint and how large it is, or where a point does and which way
 * it points. It is refused for any other kind, whose points say both, and for the scale or the size
 * of a point.
 **/
[[nodiscard]] Change::Made placeRegion(const Change::Subject& subject, const Placing& placing);

/**
 * Colour a region, a mesh or a linked mesh. It is refused for a kind that shows no image.
 **/
[[nodiscard]] Change::Made colourRegion(const Change::Subject& subject, const glm::vec4& colour);

/**
 * Set the pictures a region shows, which of them is shown at rest, or its size from it. A mesh has
 * no size to set, and it is refused for a kind that shows no image.
 **/
[[nodiscard]] Change::Made showImages(const Change::Subject& subject, const boost::shared_ptr<const store::Project>& project, const Showing& showing);

/**
 * Set the pixels to a unit of an image a figure shows, or of every one it shows. Each is one record
 * for the whole scene. What shows it keeps its size until it takes the size of its image.
 *
 * @param subject the figure, whose slot is not read
 * @param image the name of an image file, or empty for each that an attachment of the figure shows
 * @param pixelsPerUnit a number above zero
 **/
[[nodiscard]] Change::Made scaleImages(const Change::Subject& subject, const boost::shared_ptr<const store::Project>& project, const std::string& image,
    float pixelsPerUnit);

};  // namespace v3d::editor::command::figure
