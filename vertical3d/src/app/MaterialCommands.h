/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/material/Id.h>
#include <api/material/Material.h>
#include <api/type/Failure.h>
#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/MaterialInputs.h>
#include <vertical3d/src/app/Reporter.h>
#include <vertical3d/src/app/Tools.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/document/Outcome.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/script/Arguments.h>

#include <expected>
#include <functional>
#include <string>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::app {

/**
 * The commands that make materials, edit their inputs and their patterns, assign them and read
 * texture sets into them, which a script runs. A material is named by its name. The materials
 * panel, the material editor and the pattern graph run the same operations on the document.
 **/
class MaterialCommands final {
 public:
    /**
     * What the commands act on. The document is read when a command runs, so it may be made after
     * the commands are registered.
     **/
    struct Parts final {
        const Reporter& reporter;
        const Tools& tools;
        const boost::shared_ptr<document::Document>& document;
    };

    explicit MaterialCommands(const Parts& parts);

    /**
     * Register the commands.
     **/
    void registerCommands(CommandTable* table) const;

 private:
    using Held = boost::shared_ptr<const v3d::material::Material>;

    /**
     * What a command does to the material a script names.
     **/
    using Edit = std::function<document::Outcome(const v3d::material::Material& material, script::Arguments* arguments)>;

    void registerInputs(CommandTable* table) const;
    void registerNodes(CommandTable* table) const;
    void registerAssignment(CommandTable* table) const;
    void registerSlots(CommandTable* table) const;

    /**
     * Run an edit on the material a script names, or refuse when it names none there is.
     * @param command what begins a refusal
     **/
    Ran edited(script::Arguments* arguments, const std::string& command, const Edit& edit) const;

    /**
     * The material a script names, or why there is none.
     **/
    [[nodiscard]] std::expected<Held, v3d::type::Failure> material(script::Arguments* arguments, const std::string& command) const;

    /**
     * The id of the material a script names to be worn, which is the nil id for an empty name.
     **/
    [[nodiscard]] std::expected<v3d::material::Id, v3d::type::Failure> worn(script::Arguments* arguments, const std::string& command) const;

    /**
     * The mesh item whose slot a command changes: the one named, or the one selected mesh, which
     * then fills the parameter.
     **/
    [[nodiscard]] std::expected<boost::shared_ptr<scene::item::Mesh>, v3d::type::Failure> wearer(script::Arguments* arguments,
        const std::string& command) const;

    /**
     * What a script says of an input, whose files are read from the project's directory.
     **/
    MaterialInputs inputs(script::Arguments* arguments) const;

    /**
     * Set an input to a constant or an attribute.
     **/
    [[nodiscard]] document::Outcome set(const v3d::material::Material& material, script::Arguments* arguments) const;

    /**
     * Set an input to a texture, or change some of what the texture it has says.
     **/
    [[nodiscard]] document::Outcome setTexture(const v3d::material::Material& material, script::Arguments* arguments) const;

    /**
     * Clear an input, so it takes its definition's default.
     **/
    [[nodiscard]] document::Outcome clear(const v3d::material::Material& material, script::Arguments* arguments) const;

    /**
     * Feed an input from a pattern node's output.
     **/
    [[nodiscard]] document::Outcome link(const v3d::material::Material& material, script::Arguments* arguments) const;

    /**
     * Read a texture set into a material, new or named, and give it to the items named, or to the
     * selected meshes.
     **/
    Ran readTextures(script::Arguments* arguments) const;

    Parts parts_;
};

};  // namespace v3d::editor::app
