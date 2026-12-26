/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/Event.h>
#include <api/animation/rig/Image.h>
#include <api/animation/rig/Joint.h>
#include <api/animation/rig/Skin.h>
#include <api/animation/rig/Slot.h>
#include <api/animation/rig/attachment/BoundingBox.h>
#include <api/animation/rig/attachment/Clipping.h>
#include <api/animation/rig/attachment/LinkedMesh.h>
#include <api/animation/rig/attachment/Mesh.h>
#include <api/animation/rig/attachment/Path.h>
#include <api/animation/rig/attachment/Point.h>
#include <api/animation/rig/attachment/Region.h>
#include <api/animation/rig/constraint/Solver.h>

#include <string>
#include <variant>
#include <vector>

#include <boost/shared_ptr.hpp>

/**
 * Cut-out rigs: painted parts on 2D joints, shown through slots, swapped by skins and keyed by
 * clips. The library reads no file and draws nothing.
 **/
namespace v3d::animation::rig {

/**
 * One of the things a slot can show.
 **/
using Attachment = std::variant<attachment::Region, attachment::Mesh, attachment::LinkedMesh, attachment::Clipping, attachment::BoundingBox, attachment::Point, attachment::Path>;

/**
 * A figure's joints, slots and attachments in their setup pose. It holds no state of a figure
 * being played, so any number of figures can share one.
 **/
struct Rig final {
    std::string name;
    std::vector<Joint> joints;  /**< each parent before its children **/
    std::vector<Slot> slots;    /**< in the setup draw order, the back first **/
    std::vector<Image> images;
    std::vector<Attachment> attachments;

    /**
     * The first is the default skin. A slot name the shown skin gives no attachment falls back
     * to the default skin's.
     **/
    std::vector<Skin> skins;

    std::vector<Event> events{};  /**< what its clips' event keys name, each by a name of its own **/

    /**
     * What poses the figure after its clips have, in the order they solve. None is null.
     **/
    std::vector<boost::shared_ptr<const constraint::Solver>> constraints{};

    /**
     * Whether a scene's lights light the figure. Otherwise it shows its own colours. Nothing here
     * uses it. Whoever draws the rig may.
     **/
    bool lit{ false };
};

};  // namespace v3d::animation::rig
