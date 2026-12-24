/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/material/Id.h>
#include <api/material/Input.h>
#include <api/material/Material.h>
#include <vertical3d/src/command/Material.h>
#include <vertical3d/src/document/Document.h>

#include <cstddef>
#include <optional>
#include <string>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::control::shading {

/**
 * An edit of one input of a material that is made as it happens, as a drag of a slider is, and is
 * one change in the history when it ends.
 **/
class InputEdit final {
 public:
    explicit InputEdit(const boost::shared_ptr<document::Document>& document);

    /**
     * Set an input in the scene now, which the views and a render follow, and begin an edit when
     * none is under way. An edit of another input that has not ended is recorded first. A value
     * that would give the material a new fault is not set.
     **/
    void write(const v3d::material::Id& material, const command::Material::Address& address, const v3d::material::Input& input);

    /**
     * Record the edit under way, if it changed anything. An edit begun before the history was
     * cleared, as opening a project clears it, was made to the scene that was replaced, and is
     * dropped.
     **/
    void finish();

    /**
     * @return the material being edited, or the nil id when none is
     **/
    v3d::material::Id material() const;

 private:
    /**
     * The material before the edit, the input edited, what the change is called, and how many times
     * the history had been cleared then.
     **/
    struct Pending final {
        boost::shared_ptr<const v3d::material::Material> before;
        command::Material::Address address;
        std::string what;
        std::size_t clears = 0;
    };

    boost::shared_ptr<document::Document> document_;
    std::optional<Pending> pending_;
};

};  // namespace v3d::editor::control::shading
