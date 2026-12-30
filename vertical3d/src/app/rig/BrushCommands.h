/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/weight/brush/Eye.h>
#include <api/type/Failure.h>
#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/Reporter.h>
#include <vertical3d/src/app/Tools.h>
#include <vertical3d/src/command/weight/Painting.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/script/Arguments.h>

#include <expected>
#include <optional>
#include <string>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::app::rig {

/**
 * The command that paints a mesh's weights with a brush, those that turn on the brush a drag paints
 * with and set it, and the one that chooses the weights the views show.
 **/
class BrushCommands final {
 public:
    /**
     * What the commands act on. The tools and the document are read when a command runs, so they
     * may be made after the commands are registered.
     **/
    struct Parts final {
        const Reporter& reporter;
        const Tools& tools;
        const boost::shared_ptr<document::Document>& document;
    };

    explicit BrushCommands(const Parts& parts);

    void registerCommands(CommandTable* table) const;

 private:
    /**
     * Paint a stroke, as one change.
     **/
    [[nodiscard]] Ran paint(script::Arguments* arguments) const;

    /**
     * Set the brush a drag paints with. What is left out stays as it is. The history does not hold
     * it.
     **/
    [[nodiscard]] Ran set(script::Arguments* arguments) const;

    /**
     * Choose the group whose weights the views show, how many groups a point may be in before it is
     * marked, or both. The history does not hold it.
     **/
    [[nodiscard]] Ran show(script::Arguments* arguments) const;

    /**
     * The weight group a stroke paints: the one named, or the one the views show the mesh by, which
     * then fills the parameter.
     **/
    [[nodiscard]] std::expected<std::string, v3d::type::Failure> group(const scene::item::Mesh& mesh, script::Arguments* arguments) const;

    /**
     * What a stroke paints, from every parameter but the item, the group and where the stroke goes.
     * @param held what each parameter left out is
     **/
    [[nodiscard]] static std::expected<command::weight::Painting, v3d::type::Failure> painting(const command::weight::Painting& held, script::Arguments* arguments);

    /**
     * Where a stroke is seen from, or nothing when a script gives neither of its parameters.
     **/
    [[nodiscard]] static std::expected<std::optional<v3d::brep::weight::brush::Eye>, v3d::type::Failure> eye(script::Arguments* arguments);

    Parts parts_;
};

};  // namespace v3d::editor::app::rig
