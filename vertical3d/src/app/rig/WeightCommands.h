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
 * Each acts on one mesh: a mesh item, or a mesh of a figure. A figure's is named as a command of a
 * region names one. With neither named it is the one selected mesh item, or the mesh of the chosen
 * slot, and with both of those one has to be named.
 *
 * A change to weights acts on the points it names, which are those of parts of a mesh item, or
 * numbers of a figure's mesh. With none named it takes those of the selected parts, and with none
 * selected every point of the mesh.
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
    using Subject = command::weight::Change::Subject;
    using Aimed = std::expected<Subject, v3d::type::Failure>;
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

    using Points = std::vector<v3d::brep::Index>;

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
     * Weigh points by the joints a mesh follows, as a command asks.
     **/
    [[nodiscard]] static Made automatic(const Subject& subject, const command::weight::Points& points, script::Arguments* arguments);

    /**
     * Select points of a mesh, and nothing else, under the vertex mask. The slot of a figure's mesh
     * is chosen with it.
     * @param where what they are said to be, such as "in arm"
     **/
    [[nodiscard]] document::Outcome select(const Subject& subject, const std::string& where, const Points& wanted) const;

    /**
     * The mesh a command acts on, which has a geometry. What it was not given then fills the
     * parameters that name it.
     **/
    [[nodiscard]] Aimed target(script::Arguments* arguments, const std::string& what) const;

    /**
     * The mesh item a command names, or that its parts are of, or the one selected mesh, which then
     * fills the parameter.
     **/
    [[nodiscard]] Aimed item(script::Arguments* arguments, const std::string& what) const;

    /**
     * The mesh a command copies weights from: a mesh item, or a mesh of the figure it names. The
     * slot and the region left out are the figure's only ones, and then fill the parameters.
     **/
    [[nodiscard]] Aimed source(script::Arguments* arguments, const std::string& what) const;

    /**
     * The points a command names, rising, each once, with the groups it locks and whether it keeps
     * the points' weights whole.
     **/
    [[nodiscard]] std::expected<command::weight::Points, v3d::type::Failure> points(const Subject& subject, script::Arguments* arguments,
        const std::string& what) const;

    /**
     * The points of a mesh item's parts that a command names, and the numbers of a figure's mesh.
     **/
    [[nodiscard]] std::expected<Points, v3d::type::Failure> partsOf(const Subject& subject, script::Arguments* arguments) const;
    [[nodiscard]] static std::expected<Points, v3d::type::Failure> numbersOf(const Subject& subject, script::Arguments* arguments);

    Parts parts_;
};

};  // namespace v3d::editor::app::rig
