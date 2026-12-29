/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "ViewPort.h"

#include <api/render/realtime/canvas/Line.h>
#include <api/type/Checked.h>
#include <api/type/camera/Camera.h>
#include <api/type/camera/Profile.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/item/CreateItem.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/selection/SelectMask.h>
#include <vertical3d/src/view/figure/Depth.h>

#include "ConstructionPlane.h"
#include "Shading.h"
#include "WireframeVisitor.h"

#include <cstdint>
#include <limits>
#include <optional>
#include <string>

#include <boost/make_shared.hpp>

namespace v3d::editor::view {

/**
 **/
ViewPort::ViewPort(const std::string& name, const v3d::type::camera::Profile& profile) :
    name_(name),
    region_(0.0F, 0.0F, 0.0F, 0.0F),
    showFlags_(SHOW_GRID | SHOW_MESH | SHOW_CAMERA | SHOW_LIGHT | SHOW_HANDLE | SHOW_JOINT | JOINT_IN_FRONT | SHOW_FIGURE | SHOW_OUTLINE) {
    camera_ = boost::make_shared<v3d::type::camera::Camera>(scene::item::rightHanded(profile));
}

/**
 **/
boost::shared_ptr<v3d::type::camera::Camera> ViewPort::camera() const {
    return camera_;
}

/**
 **/
const std::string& ViewPort::name() const noexcept {
    return name_;
}

/**
 **/
void ViewPort::resize(const glm::vec4& region) {
    region_ = region;

    // a region that is negative, NaN or too large to count gives a size of zero
    const uint32_t width = v3d::type::toCount(region.z, std::numeric_limits<uint32_t>::max()).value_or(0U);
    const uint32_t height = v3d::type::toCount(region.w, std::numeric_limits<uint32_t>::max()).value_or(0U);
    camera_->profile().size(glm::uvec2(width, height));
    if (height > 0) {
        camera_->profile().pixelAspect(static_cast<float>(width) / static_cast<float>(height));
    }
}

/**
 **/
void ViewPort::look(const v3d::type::camera::Profile& profile) {
    camera_->profile() = scene::item::rightHanded(profile);
    resize(region_);
}

/**
 **/
const glm::vec4& ViewPort::region() const noexcept {
    return region_;
}

/**
 **/
const ViewPort::Through& ViewPort::through() const noexcept {
    return through_;
}

/**
 **/
void ViewPort::through(const Through& through) noexcept {
    through_ = through;
    if (free()) {
        looking_ = 0;
        frame_.reset();
    }
}

/**
 **/
std::int64_t ViewPort::looking() const noexcept {
    return looking_;
}

/**
 **/
void ViewPort::looking(std::int64_t camera) noexcept {
    looking_ = camera;
}

/**
 **/
bool ViewPort::free() const noexcept {
    return through_.camera == 0 && !through_.scene;
}

/**
 **/
void ViewPort::letGo() {
    through_ = Through{};
    looking_ = 0;
    frame_.reset();
    camera_->profile().name(std::string(FREE_VIEW));
}

/**
 **/
const std::optional<glm::vec4>& ViewPort::frame() const noexcept {
    return frame_;
}

/**
 **/
void ViewPort::frame(const std::optional<glm::vec4>& frame) noexcept {
    frame_ = frame;
}

/**
 **/
void ViewPort::show(unsigned int flags) noexcept {
    showFlags_ = flags;
}

/**
 **/
unsigned int ViewPort::show() const noexcept {
    return showFlags_;
}

/**
 **/
void ViewPort::show(VisibleFilter filter, bool visible) noexcept {
    if (visible) {
        showFlags_ |= static_cast<unsigned int>(filter);
    } else {
        showFlags_ &= ~static_cast<unsigned int>(filter);
    }
}

/**
 **/
bool ViewPort::shows(VisibleFilter filter) const noexcept {
    return (showFlags_ & static_cast<unsigned int>(filter)) != 0;
}

/**
 **/
ViewPort::Visible ViewPort::visible(selection::SelectMask mask) const noexcept {
    // a curve's control points are shown while they can be picked
    const bool controls = mask == selection::SelectMask::Vertex || mask == selection::SelectMask::Handle;
    const bool parts = mask == selection::SelectMask::Vertex || mask == selection::SelectMask::Edge || mask == selection::SelectMask::Face;
    return Visible{ .meshes = shows(SHOW_MESH), .cameras = shows(SHOW_CAMERA), .lights = shows(SHOW_LIGHT), .joints = shows(SHOW_JOINT),
        .jointsInFront = shows(JOINT_IN_FRONT), .figures = shows(SHOW_FIGURE) && display_.shading != Shading::Rendered, .outlines = shows(SHOW_OUTLINE),
        .weights = shows(SHOW_WEIGHTS) && display_.shading != Shading::Rendered,
        .gameSkins = shows(SHOW_GAME_SKINS) && display_.shading != Shading::Rendered, .controls = controls, .handles = controls && shows(SHOW_HANDLE),
        .marked = mask == selection::SelectMask::Edge, .parts = parts, .manipulator = shows(SHOW_HANDLE),
        .through = looking_ };
}

/**
 **/
const ViewPort::Display& ViewPort::display() const noexcept {
    return display_;
}

/**
 **/
ViewPort::Display& ViewPort::display() noexcept {
    return display_;
}

/**
 **/
ConstructionPlane& ViewPort::grid() noexcept {
    return grid_;
}

/**
 **/
void ViewPort::draw(const scene::Scene& scene, v3d::render::realtime::canvas::Line* canvas, selection::SelectMask mask,
    v3d::render::realtime::canvas::Line* over, const scene::evaluation::Evaluation* evaluation) {
    if (canvas == nullptr) {
        return;
    }
    canvas->clear();
    if (over != nullptr) {
        over->clear();
    }

    // the matrices are rebuilt once a frame rather than on every camera move, so a
    // frame sees one consistent view however many moves went into it
    camera_->createProjection();
    camera_->createView();

    if (shows(SHOW_GRID)) {
        grid_.draw(*camera_, canvas);
    }

    WireframeVisitor wireframe(canvas, visible(mask), &scene.components(), over, figure::toward(*camera_, figure::OVER_PARTS));
    if (evaluation != nullptr) {
        scene.accept(&wireframe, *evaluation, scene::Scene::Showing::Views);
    } else {
        scene.accept(&wireframe, scene::Scene::Showing::Views);
    }
}

/**
 **/
bool ViewPort::Visible::item(const scene::item::Item& item) const noexcept {
    switch (item.kind()) {
    case scene::item::Item::Kind::Mesh:
        return meshes;
    case scene::item::Item::Kind::Camera:
        return cameras && (through == 0 || item.documentId() != through);
    case scene::item::Item::Kind::Light:
        return lights;
    case scene::item::Item::Kind::Joint:
    case scene::item::Item::Kind::Joint2D:
        return joints;
    case scene::item::Item::Kind::Group:
    case scene::item::Item::Kind::Curve:
    case scene::item::Item::Kind::Figure:
    case scene::item::Item::Kind::Lattice:
        return true;
    }
    return false;
}

};  // namespace v3d::editor::view
