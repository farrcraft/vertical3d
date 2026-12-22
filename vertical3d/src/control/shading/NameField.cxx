/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "NameField.h"

#include <api/ui/Image.h>
#include <api/ui/Immediate.h>

#include <optional>
#include <string>

namespace v3d::editor::control::shading {

/**
 **/
std::optional<std::string> NameField::draw(v3d::ui::Immediate* ui, const std::string& label, const Named& named) {
    std::string name = typed_ && typed_->id == named.id ? typed_->name : named.name;
    ui->pushId(named.id);
    const bool changed = ui->textField(label, &name, v3d::ui::Immediate::FieldLook{ .icon = v3d::ui::Image(), .labelled = true, .limit = 0 });
    ui->popId();
    if (changed) {
        typed_ = Named{ .id = named.id, .name = name };
    }
    // a field that has given up the keyboard shows the name the scene holds again
    if (!ui->itemTyping()) {
        typed_.reset();
    }
    if (ui->itemFinished() && !name.empty() && name != named.name) {
        return name;
    }
    return std::nullopt;
}

};  // namespace v3d::editor::control::shading
