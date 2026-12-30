/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/rib/Handler.h>
#include <api/type/Failure.h>
#include <api/type/camera/Profile.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/figure/Rendered.h>
#include <vertical3d/src/scene/item/Camera.h>
#include <vertical3d/src/scene/Scene.h>

#include <expected>
#include <iosfwd>

#include "RIBExportVisitor.h"

#include <boost/shared_ptr.hpp>

namespace v3d::editor::render {

/**
 * The camera a scene camera is, with the placement and the lens an evaluation of its scene
 * found, or the view when there is no camera.
 **/
v3d::type::camera::Profile shotFrom(const scene::evaluation::Evaluation& evaluation, const boost::shared_ptr<scene::item::Camera>& camera,
    const v3d::type::camera::Profile& view);

/**
 * The camera a render looks through: the camera given, seen right-handed. It takes the picture's
 * size and frame aspect from the settings, so the picture is not stretched whatever the shape of
 * the view it came from.
 **/
v3d::type::camera::Camera shotCamera(const v3d::type::camera::Profile& from, const scene::RenderSettings& settings);

/**
 * Send the scene to a RIB handler, as an evaluation of it found it, seen from a camera, as the
 * output's settings render it. An item renders do not show is left out. Geometry two or more of
 * the items it shows have in common is written once, as an object each of them places. The
 * materials they wear are written to the file RIBExportVisitor::documentOf() names.
 *
 * The camera takes the picture's size and frame aspect from the settings, so the picture is
 * not stretched whatever the shape of the view it came from.
 *
 * @param figures makes the surfaces of the scene's figures, and says after the shot which of them
 *        it left out. Without it they are made here, and every part of one is plain
 * @return the first request the handler refused, and why, or why the materials could not be written
 **/
[[nodiscard]] std::expected<void, v3d::type::Failure> shoot(v3d::rib::Handler* handler, const scene::Scene& scene, const scene::evaluation::Evaluation& evaluation,
    const v3d::type::camera::Profile& from, const RIBExportVisitor::Output& output, scene::figure::Rendered* figures = nullptr);

/**
 * Write the shot shoot() sends as a RIB file, with the structure comments that open one.
 *
 * @return why the file could not be written
 **/
[[nodiscard]] std::expected<void, v3d::type::Failure> writeShot(std::ostream* stream, const scene::Scene& scene, const scene::evaluation::Evaluation& evaluation,
    const v3d::type::camera::Profile& from, const RIBExportVisitor::Output& output, scene::figure::Rendered* figures = nullptr);

};  // namespace v3d::editor::render
