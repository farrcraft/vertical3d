/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/ui/Immediate.h>

#include <optional>
#include <string>

namespace v3d::editor::control::shading {

/**
 * A field that edits the name of something the scene holds. The name is not changed as it is
 * typed. The field gives the new one back when the typing ends, so a rename is one change.
 **/
class NameField final {
 public:
    /**
     * What is named: an id that no other thing the field names has, and its name now.
     **/
    struct Named final {
        std::string id;
        std::string name;
    };

    /**
     * Draw the field at the pen.
     *
     * @param label drawn in the field, before the name
     * @return the name typed, on the frame the typing ends, when it is not empty and is another
     **/
    std::optional<std::string> draw(v3d::ui::Immediate* ui, const std::string& label, const Named& named);

 private:
    // what is being typed, and the id of what it names
    std::optional<Named> typed_;
};

};  // namespace v3d::editor::control::shading
