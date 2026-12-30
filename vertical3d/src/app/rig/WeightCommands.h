/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/Index.h>
#include <api/type/Failure.h>
#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/Reporter.h>
#include <vertical3d/src/app/Tools.h>
#include <vertical3d/src/command/weight/Change.h>
#include <vertical3d/src/command/weight/Points.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/document/Outcome.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/script/Arguments.h>

#include <expected>
#include <functional>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::app::rig {

/**
 * The commands that change a mesh's weight groups and the weights of its points, and those that
 * select points by their groups.
 *
 * Each acts on one mesh item, which is the one named, or the one selected mesh. A change to weights
 * acts on the points of the parts it names. With none named it takes those of the selected parts,
 * and with none selected every point of the mesh.
 **/
class WeightCommands final {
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

    explicit WeightCommands(const Parts& parts);

    /**
     * Register the commands.
     **/
    void registerCommands(CommandTable* table) const;

 private:
    using Meshed = std::expected<boost::shared_ptr<scene::item::Mesh>, v3d::type::Failure>;
    using Subject = command::weight::Change::Subject;
    using Made = command::weight::Change::Made;

    /**
     * What a command does to a mesh.
     **/
    using Edit = std::function<Made(const Subject& subject)>;

    /**
     * What a command does to the weights of a mesh's points.
     **/
    using Weigh = std::function<Made(const Subject& subject, const command::weight::Points& points)>;

    /**
     * What a command does to one group of a mesh.
     **/
    using GroupEdit = std::function<Made(const Subject& subject, const std::string& group)>;

    /**
     * What a command does to the weights of a mesh's points in one group, by a number.
     **/
    using Number = std::function<Made(const Subject& subject, const command::weight::Points& points, const std::string& group, float number)>;

    /**
     * Whether a point is one a command selects.
     **/
    using Wanted = std::function<bool(const v3d::brep::BRep& mesh, v3d::brep::Index point)>;

    void registerGroups(CommandTable* table) const;
    void registerWeights(CommandTable* table) const;
    void registerSurfaces(CommandTable* table) const;
    void registerSelections(CommandTable* table) const;

    /**
     * Register a command that changes points' weights in one group by a number it needs.
     * @param number what the number's parameter is called
     **/
    void byNumber(CommandTable* table, const std::string& name, const std::string& number, const std::string& what, const Number& edit) const;

    /**
     * Run a change on the mesh a command names.
     * @param what what the command is called, which begins a refusal
     **/
    [[nodiscard]] Ran changed(script::Arguments* arguments, const std::string& what, const Edit& edit) const;

    /**
     * Run a change on a group of the mesh a command names.
     **/
    [[nodiscard]] Ran grouped(script::Arguments* arguments, const std::string& what, const GroupEdit& edit) const;

    /**
     * Run a change on the weights of the points a command names.
     **/
    [[nodiscard]] Ran weighed(script::Arguments* arguments, const std::string& what, const Weigh& edit) const;

    /**
     * Select the points of a mesh that are wanted, and nothing else, under the vertex mask.
     * @param where what they are said to be, such as "in arm"
     **/
    [[nodiscard]] document::Outcome select(const boost::shared_ptr<scene::item::Mesh>& mesh, const std::string& where, const Wanted& wanted) const;

    /**
     * The mesh item a command names, or that its parts are of, or the one selected mesh, which then
     * fills the parameter.
     **/
    [[nodiscard]] Meshed mesh(script::Arguments* arguments, const std::string& what) const;

    /**
     * The points a command names, rising, each once, with the groups it locks and whether it keeps
     * the points' weights whole.
     **/
    [[nodiscard]] std::expected<command::weight::Points, v3d::type::Failure> points(const scene::item::Mesh& mesh, script::Arguments* arguments,
        const std::string& what) const;

    Parts parts_;
};

};  // namespace v3d::editor::app::rig
