/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Pass.h"

#include <api/animation/rig/Image.h>
#include <api/render/realtime/DeviceContext.h>
#include <api/render/realtime/frame/Pass.h>
#include <api/render/realtime/renderer/World.h>
#include <api/render/realtime/resource/Handle.h>
#include <api/render/realtime/resource/Textures.h>
#include <api/type/camera/Camera.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/view/weight/FigurePass.h>
#include <vertical3d/src/view/weight/Shown.h>

#include <cstddef>
#include <expected>
#include <string>
#include <vector>

#include "Depth.h"
#include "DepthPass.h"
#include "Figures.h"
#include "Images.h"
#include "Posed.h"

#include <boost/shared_ptr.hpp>
#include <glm/mat4x4.hpp>

namespace v3d::editor::view::figure {

/**
 **/
Pass::Pass(const boost::shared_ptr<v3d::render::realtime::DeviceContext>& context, const Images::Report& report) :
    context_(context),
    report_(report) {
}

/**
 **/
Pass::~Pass() {
    for (const auto& [path, upload] : uploads_) {
        release(upload);
    }
}

/**
 **/
void Pass::submit(Figures* figures, const scene::Scene& scene, const v3d::type::camera::Camera& camera, v3d::render::realtime::frame::Pass* pass,
    Depth depth, const weight::Shown* weights) {
    const std::vector<Posed>& posed = figures->of(scene);
    if (posed.empty()) {
        return;
    }
    const glm::mat4 nearer = toward(camera, PARTS);
    canvas_.clear();
    for (const std::size_t index : backToFront(posed, camera)) {
        const Posed& each = posed[index];
        textures_.clear();
        for (const v3d::animation::rig::Image& image : each.rig->rig.images) {
            textures_.push_back(texture(image.texture, &figures->images()));
        }
        figure_.draw(each.parts, textures_, nearer * each.world, &canvas_);
        if (weights != nullptr) {
            // over this figure's parts, and under those of a nearer one
            flush(pass, depth);
            if (!weights_) {
                weights_.emplace(context_);
            }
            weights_->submit(each, scene.revision(), *weights, nearer * each.world, pass);
        }
    }
    flush(pass, depth);
}

/**
 **/
void Pass::flush(v3d::render::realtime::frame::Pass* pass, Depth depth) {
    if (canvas_.empty()) {
        return;
    }
    context_->worldQuads()->submit(canvas_, pass);
    if (depth == Depth::Written) {
        if (!depth_) {
            depth_.emplace(context_);
        }
        depth_->submit(canvas_, pass);
    }
    canvas_.clear();
}

/**
 **/
v3d::render::realtime::resource::TextureHandle Pass::texture(const std::string& path, Images* images) {
    const Images::Held& held = images->of(path);
    Upload& upload = uploads_[path];
    upload.drawn = true;
    if (upload.revision == held.revision) {
        return upload.texture;
    }
    release(upload);
    upload.texture = {};
    upload.revision = held.revision;
    if (held.pixels) {
        const std::expected<v3d::render::realtime::resource::TextureHandle, v3d::type::Failure> made = context_->textures()->texture(held.pixels);
        if (made) {
            upload.texture = *made;
            uploaded_++;
        } else {
            report_("the image " + path + " cannot be drawn: " + made.error().describe());
        }
    }
    return upload.texture;
}

/**
 **/
void Pass::collect() {
    std::erase_if(uploads_, [this](auto& each) {
        Upload& upload = each.second;
        if (!upload.drawn) {
            release(upload);
            return true;
        }
        upload.drawn = false;
        return false;
    });
    if (weights_) {
        weights_->collect();
    }
}

/**
 **/
std::size_t Pass::uploads() const noexcept {
    return uploaded_;
}

/**
 **/
std::size_t Pass::weightUploads() const noexcept {
    return weights_ ? weights_->uploads() : 0;
}

/**
 **/
void Pass::release(const Upload& upload) {
    if (upload.texture.valid()) {
        context_->textures()->release(upload.texture);
    }
}

};  // namespace v3d::editor::view::figure
