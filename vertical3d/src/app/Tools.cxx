/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Tools.h"

#include <api/log/Logger.h>
#include <vertical3d/src/command/figure/Change.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/document/Outcome.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/selection/SelectMask.h>
#include <vertical3d/src/store/Paths.h>
#include <vertical3d/src/store/Project.h>
#include <vertical3d/src/tool/CameraControl.h>
#include <vertical3d/src/tool/JointDraw.h>
#include <vertical3d/src/tool/MeshEdit.h>
#include <vertical3d/src/tool/Previews.h>
#include <vertical3d/src/tool/Router.h>
#include <vertical3d/src/tool/Select.h>
#include <vertical3d/src/tool/Transform.h>
#include <vertical3d/src/tool/WeightBrush.h>
#include <vertical3d/src/view/figure/Figures.h>

#include <string>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::editor::app {

/**
 **/
boost::shared_ptr<tool::Router> Tools::make(const boost::shared_ptr<document::Document>& document, const boost::shared_ptr<v3d::log::Logger>& logger,
    const Refuse& refuse) {
    const boost::shared_ptr<scene::Scene>& scene = document->scene();
    camera = boost::make_shared<tool::CameraControl>();
    select = boost::make_shared<tool::Select>(scene, logger);
    figures = boost::make_shared<view::figure::Figures>(
        [document](const std::string& path) { return store::fileOf(path, document->project()->directory()); }, refuse);
    select->figures(figures);
    select->slots(slots);
    transform = boost::make_shared<tool::Transform>(scene, logger);
    transform->commands(document->history());
    transform->meshes(meshSettings);
    brush = boost::make_shared<tool::WeightBrush>(tool::WeightBrush::Parts{ .scene = scene, .commands = document->history(), .shown = weights, .refuse = refuse,
        .figures = figures, .slots = slots });
    joints = boost::make_shared<tool::JointDraw>(tool::JointDraw::Parts{ .scene = scene, .commands = document->history(), .refuse = refuse });
    const auto change = [document, refuse](const command::figure::Change::Made& made) {
        if (const document::Outcome outcome = document->figure(made); !outcome) {
            refuse(outcome.error().reason);
        }
    };
    mesh = boost::make_shared<tool::MeshEdit>(tool::MeshEdit::Parts{ .scene = scene, .figures = figures, .change = change, .refuse = refuse });
    const boost::shared_ptr<tool::Router> router = boost::make_shared<tool::Router>();
    router->add(camera);
    router->add(brush);
    router->add(joints);
    router->add(mesh);
    router->add(transform);
    router->add(select);
    return router;
}

/**
 **/
void Tools::paint() const {
    camera->unlatch();
    joints->on(false);
    mesh->mode(tool::MeshEdit::Mode::None);
    transform->mode(tool::Transform::Mode::None);
    brush->on(true);
}

/**
 **/
void Tools::drawJoints() const {
    camera->unlatch();
    brush->on(false);
    mesh->mode(tool::MeshEdit::Mode::None);
    transform->mode(tool::Transform::Mode::None);
    joints->on(true);
}

/**
 **/
void Tools::editMesh(tool::MeshEdit::Mode mode) const {
    camera->unlatch();
    brush->on(false);
    joints->on(false);
    transform->mode(tool::Transform::Mode::None);
    selectMask(selection::SelectMask::Vertex);
    mesh->mode(mode);
}

/**
 **/
void Tools::transformMode(tool::Transform::Mode mode) const {
    camera->unlatch();
    brush->on(false);
    joints->on(false);
    mesh->mode(tool::MeshEdit::Mode::None);
    transform->mode(mode);
}

/**
 **/
bool Tools::selecting() const {
    return !brush->on() && !joints->on() && mesh->mode() == tool::MeshEdit::Mode::None;
}

/**
 **/
bool Tools::escape() const {
    return brush && (brush->cancel() || joints->cancel() || mesh->cancel());
}

/**
 **/
void Tools::update() const {
    brush->update();
    joints->update();
    mesh->update();
}

/**
 **/
void Tools::cancel() const {
    transform->cancel();
    brush->cancel();
    joints->drop();
    mesh->drop();
}

/**
 **/
void Tools::selectMask(selection::SelectMask mask) const {
    select->mask(mask);
    transform->mask(mask);
    if (mesh && mask != selection::SelectMask::Vertex && mask != selection::SelectMask::Edge) {
        mesh->mode(tool::MeshEdit::Mode::None);
    }
}

/**
 **/
tool::Previews Tools::previews() const {
    return { .brush = brush, .joints = joints, .mesh = mesh };
}

};  // namespace v3d::editor::app
