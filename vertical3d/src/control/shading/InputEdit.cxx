/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "InputEdit.h"

#include <api/material/Id.h>
#include <api/material/Input.h>
#include <api/material/Material.h>
#include <vertical3d/src/command/Material.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/scene/Scene.h>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::editor::control::shading {

/**
 **/
InputEdit::InputEdit(const boost::shared_ptr<document::Document>& document) :
    document_(document) {
}

/**
 **/
void InputEdit::write(const v3d::material::Id& material, const command::Material::Address& address, const v3d::material::Input& input) {
    const boost::shared_ptr<scene::Scene>& scene = document_->scene();
    const command::Material::Made made = command::Material::set(scene, material, address, input);
    if (!made) {
        return;
    }
    if (pending_ && (pending_->before->id != material || pending_->address != address)) {
        finish();
    }
    if (!pending_) {
        pending_ = Pending{ .before = scene->material(material), .address = address, .what = (*made)->name(), .clears = document_->history()->clears() };
    }
    (*made)->redo();
}

/**
 **/
void InputEdit::finish() {
    if (!pending_) {
        return;
    }
    const Pending ended = *pending_;
    pending_.reset();
    const boost::shared_ptr<const v3d::material::Material> after = document_->scene()->material(ended.before->id);
    if (document_->history()->clears() != ended.clears || !after || *after == *ended.before) {
        return;
    }
    document_->history()->push(boost::make_shared<command::Material>(document_->scene(),
        command::Material::Change{ .before = ended.before, .after = after }, ended.what));
}

/**
 **/
v3d::material::Id InputEdit::material() const {
    return pending_ ? pending_->before->id : v3d::material::Id();
}

};  // namespace v3d::editor::control::shading
