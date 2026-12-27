/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/weight/Spread.h>
#include <api/type/Failure.h>
#include <api/type/camera/Profile.h>
#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/Places.h>
#include <vertical3d/src/app/Reporter.h>
#include <vertical3d/src/app/Tools.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/document/Outcome.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/scene/item/Components.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/FrameKey.h>
#include <vertical3d/src/script/Arguments.h>
#include <vertical3d/src/script/Parameter.h>
#include <vertical3d/src/selection/SelectMask.h>

#include <cstdint>
#include <expected>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::app {

/**
 * The items a command's parameter names, or the selected items when it names none, which then
 * fill it. A name no item has is refused.
 * @param what what the command does, which begins the refusal
 * @return the items, or why one was refused, which it has not reported
 **/
[[nodiscard]] std::expected<scene::Items, v3d::type::Failure> items(const scene::Scene& scene, script::Arguments* arguments,
    std::string_view parameter, const std::string& what);

/**
 * The mesh item a command's "item" names, or the one selected mesh, which then fills it.
 * @param what what the command does, which begins the refusal
 * @param changed what the command changes one mesh's of, such as "a deformer"
 * @return the item, or why there is none, which it has not reported
 **/
[[nodiscard]] std::expected<boost::shared_ptr<scene::item::Mesh>, v3d::type::Failure> mesh(const scene::Scene& scene,
    script::Arguments* arguments, const std::string& what, std::string_view changed);

/**
 * The skin a command's "deformer" names, or the item's only one, which then fills it.
 * @return its name, or nothing when the command names none and the item does not have one alone
 **/
[[nodiscard]] std::string skin(const scene::item::Mesh& item, script::Arguments* arguments);

/**
 * How a command's joints weigh points, from its "resolution" and "falloff". One left out is what
 * the library gives it, and fills nothing.
 **/
[[nodiscard]] v3d::brep::weight::Spread spread(script::Arguments* arguments);

/**
 * Run an operation on the parts a command's "parts" names. They must all be of the kind the
 * mask selects. The mask is chosen and they are selected first, as script::select() does. When
 * it names none, the operation runs on the selected parts if the select mask selects the kind
 * it works on, and they fill the parameter. Under any other mask it says so and does nothing.
 * @param mask a mask that selects a kind of part
 * @return nothing, or why it refused
 **/
Ran masked(const Reporter& reporter, const Tools& tools, scene::Scene* scene, script::Arguments* arguments,
    selection::SelectMask mask, const std::string& name, const std::function<document::Outcome()>& operation);

/**
 * Run an operation that works on more than one kind of part, as masked() runs one that works
 * on one. The parts a command names are of the kind the first of them names, and must all be of
 * it. When it names none, the select mask in force must be one of the masks, and the operation
 * runs on the parts it selects.
 * @param masks the masks that select the kinds it works on, the first the kind a refusal names
 * @param operation given the kind of part it runs on
 * @return nothing, or why it refused
 **/
Ran masked(const Reporter& reporter, const Tools& tools, scene::Scene* scene, script::Arguments* arguments,
    const std::vector<selection::SelectMask>& masks, const std::string& name,
    const std::function<document::Outcome(scene::item::Component kind)>& operation);

/**
 * The keys a command's "keys" names, or those fill gives when it names none, which then fill
 * it. A key the scene does not hold is refused.
 * @param what what the command does, which begins the refusal
 * @return the keys, or why one was refused, which it has not reported
 **/
[[nodiscard]] std::expected<std::vector<scene::FrameKey>, v3d::type::Failure> keys(const scene::Scene& scene, script::Arguments* arguments,
    const std::function<std::vector<scene::FrameKey>()>& fill, const std::string& what);

/**
 * How much of a view a command takes. A light takes where the view is and the way it faces. A
 * camera takes the view's lens as well, and a render its projection too.
 **/
enum class Seen : std::uint8_t { Placement, Lens, Projection };

/**
 * @return the parameters a command takes for what it sees of a view. Translation and rotation
 *         are vectors, the rotation in degrees about x, y and z as the properties editor shows
 *         an item's. A lens adds fov, extent, near and far, and a projection adds orthographic
 **/
std::vector<script::Parameter> viewed(Seen seen);

/**
 * The view a command's parameters describe. Each it leaves out is filled from the active view's
 * camera, so its line sees from the same place again without one.
 * @param seen the parameters the command takes, as viewed() lists them
 * @param what what the command does, which begins the refusal
 * @return the view, with the active view's size and pixel aspect, or why there is none: a
 *         parameter left out with no active view to fill it. The refusal is not reported
 **/
[[nodiscard]] std::expected<v3d::type::camera::Profile, v3d::type::Failure> viewpoint(const Places& places, script::Arguments* arguments,
    Seen seen, const std::string& what);

};  // namespace v3d::editor::app
