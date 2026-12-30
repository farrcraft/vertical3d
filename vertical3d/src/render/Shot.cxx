/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Shot.h"

#include <api/rib/Handler.h>
#include <api/rib/Writer.h>
#include <api/type/Failure.h>
#include <api/type/camera/Camera.h>
#include <api/type/camera/Profile.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/figure/Rendered.h>
#include <vertical3d/src/scene/figure/Surfaces.h>
#include <vertical3d/src/scene/item/Camera.h>
#include <vertical3d/src/scene/item/CreateItem.h>
#include <vertical3d/src/scene/RenderSettings.h>
#include <vertical3d/src/scene/Scene.h>

#include <expected>
#include <ostream>

#include "Looks.h"
#include "RIBExportVisitor.h"

#include <boost/shared_ptr.hpp>

namespace v3d::editor::render {

/**
 **/
v3d::type::camera::Profile shotFrom(const scene::evaluation::Evaluation& evaluation, const boost::shared_ptr<scene::item::Camera>& camera,
    const v3d::type::camera::Profile& view) {
    if (!camera) {
        return view;
    }
    return profile_of(evaluation.pose(*camera).lens, evaluation.placed(camera->id()).world, view);
}

/**
 **/
v3d::type::camera::Camera shotCamera(const v3d::type::camera::Profile& from, const scene::RenderSettings& settings) {
    v3d::type::camera::Profile profile = scene::item::rightHanded(from);
    profile.size(settings.size);
    profile.pixelAspect(static_cast<float>(settings.size.x) / static_cast<float>(settings.size.y));
    v3d::type::camera::Camera camera(profile);
    camera.createProjection();
    camera.createView();
    return camera;
}

/**
 **/
std::expected<void, v3d::type::Failure> shoot(v3d::rib::Handler* handler, const scene::Scene& scene, const scene::evaluation::Evaluation& evaluation,
    const v3d::type::camera::Profile& from, const RIBExportVisitor::Output& output, scene::figure::Rendered* figures) {
    if (handler == nullptr) {
        return {};
    }
    RIBExportVisitor visitor(handler);
    scene::figure::Rendered plain;
    scene::figure::Rendered* const making = figures != nullptr ? figures : &plain;
    const scene::figure::Surfaces::Made& surfaces = making->of(scene, evaluation);
    Looks looks = Looks::of(scene, evaluation);
    looks.add(surfaces);
    visitor.looks(looks);
    visitor.figures(making, surfaces);
    visitor.begin(shotCamera(from, output.settings), output);
    scene.accept(&visitor, evaluation, scene::Scene::Showing::Renders);
    return visitor.end();
}

/**
 **/
std::expected<void, v3d::type::Failure> writeShot(std::ostream* stream, const scene::Scene& scene, const scene::evaluation::Evaluation& evaluation,
    const v3d::type::camera::Profile& from, const RIBExportVisitor::Output& output, scene::figure::Rendered* figures) {
    if (stream == nullptr) {
        return {};
    }
    *stream << "##RenderMan RIB-Structure 1.1" << "\n" << "##Creator Vertical3D" << "\n";
    v3d::rib::Writer writer(stream);
    return shoot(&writer, scene, evaluation, from, output, figures);
}

};  // namespace v3d::editor::render
