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
#include <vertical3d/src/command/figure/Change.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/document/Outcome.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/outline/Edges.h>
#include <vertical3d/src/script/Arguments.h>
#include <vertical3d/src/script/Parameter.h>

#include <cstddef>
#include <expected>
#include <functional>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::app::rig {

/**
 * The commands of a figure's meshes. They make a region a mesh or trace it, link one to it and weld
 * it to another. They change its points and fixed edges, bind it to joints and weigh its points.
 * The last two take a clip, a bounding box and a path as well. Three more turn on the tool that
 * edits a mesh in the views, to draw or to erase, and say whether an image stays under the points a
 * drag moves.
 *
 * Each of the others acts on the region of a slot, which it finds as the other commands of a region
 * do. One that acts on points or edges, and is given none, takes the selected ones of one mesh.
 **/
class MeshCommands final {
 public:
    /**
     * What the commands act on. The document is read when a command runs, so it may be made after
     * the commands are registered.
     **/
    struct Parts final {
        const Reporter& reporter;
        const boost::shared_ptr<document::Document>& document;
        // the tools that edit a mesh and its settings, and the slots chosen in the outliner and the
        // views, which a command left without one acts on
        const Tools& tools;
    };

    explicit MeshCommands(const Parts& parts);

    void registerCommands(CommandTable* table) const;

 private:
    using Subject = command::figure::Change::Subject;
    using Ends = scene::item::flat::outline::Ends;
    using Made = std::function<document::Outcome(const Subject& subject, script::Arguments* arguments)>;

    /**
     * Fills what a command was not given from what is selected, or says why it cannot.
     **/
    using Fill = std::function<std::expected<void, v3d::type::Failure>(script::Arguments* arguments)>;

    /**
     * Registers a command of a region, which also takes what says which region it is.
     * @param what what the command does, which begins a refusal
     **/
    using Register = std::function<void(const std::string& name, std::vector<script::Parameter> taken, const std::string& what, const Made& made)>;

    /**
     * What registers the two kinds of command.
     **/
    struct Registers final {
        Register region;                /**< one that is given all it takes **/
        Register chosen;                /**< one whose first parameter is the selected parts if left out **/
    };

    /**
     * Selected parts of one mesh.
     **/
    struct Chosen final {
        boost::shared_ptr<scene::item::flat::Figure> figure;
        std::size_t attachment = 0;     /**< an index into the setup's **/
        std::vector<int> numbers{};     /**< the points, or two for each edge **/
    };

    /**
     * How far along an edge a point goes when nothing says.
     **/
    static constexpr double MIDDLE = 0.5;

    /**
     * Register the commands of the tool that edits a mesh.
     **/
    void registerTool(CommandTable* table) const;

    /**
     * Register a command of a region as Register does.
     * @param fill what runs before the region is found, or nothing
     **/
    void registerOne(CommandTable* table, const std::string& name, std::vector<script::Parameter> taken, const std::string& what, const Made& made,
        const Fill& fill) const;

    /**
     * Register the commands that weld a mesh to another and take a weld away. Given no mesh, each
     * acts on the two slots that are chosen.
     **/
    void registerWelds(CommandTable* table) const;

    /**
     * Register the commands that trace a mesh, and change its points and fixed edges.
     **/
    void registerEdits(const Registers& registers) const;

    /**
     * Fill a list of points or of edges that was left out from what is selected, with the figure,
     * the slot, the region and the skin that name the mesh. Two selected points stand for the edge
     * between them when no edge is selected.
     *
     * Nothing is filled when nothing is selected, or when the command names another mesh.
     *
     * @param list the parameter, which takes points when it is "points" and edges otherwise
     * @return a failure when the selected parts are of several meshes
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> fillChosen(script::Arguments* arguments, const script::Parameter& list, const std::string& what) const;

    /**
     * Fill the mesh to weld and its source from two chosen slots of one figure, when a command
     * names neither. The first chosen is the one to weld.
     *
     * @param welded whether the two are to be welded already, so the one that is welded to the
     *        other is the first whichever was chosen first
     **/
    void fillWelded(script::Arguments* arguments, bool welded) const;

    /**
     * Add selected parts to those found, with the last when they are of the same mesh. A part of
     * what is not a mesh is left out.
     **/
    static void gather(std::vector<Chosen>* found, const Chosen& part);

    /**
     * @return the selected points of each mesh
     **/
    [[nodiscard]] std::vector<Chosen> chosenPoints() const;

    /**
     * @return the selected edges of each mesh. With none, they are the selected points when those
     *         stand for one edge or are of several meshes
     **/
    [[nodiscard]] std::vector<Chosen> chosenEdges() const;

    /**
     * The points a list of whole numbers names, or the edges, each as the two points it joins.
     **/
    static std::expected<std::vector<v3d::brep::Index>, v3d::type::Failure> pointsOf(const std::vector<int>& numbers, const std::string& what);
    static std::expected<std::vector<Ends>, v3d::type::Failure> edgesOf(const std::vector<int>& numbers, const std::string& what);

    /**
     * Trace what a region or a mesh shows, from its image file as it is now.
     **/
    [[nodiscard]] document::Outcome trace(const Subject& subject, script::Arguments* arguments) const;

    /**
     * Add a point to a mesh with a fixed edge to it from another.
     **/
    [[nodiscard]] document::Outcome drawEdge(const Subject& subject, script::Arguments* arguments) const;

    /**
     * Move points of a mesh, each to a place given for it.
     **/
    [[nodiscard]] document::Outcome movePoints(const Subject& subject, script::Arguments* arguments) const;

    /**
     * Make a region a mesh, of the points a script gives or of the region's own rectangle.
     **/
    [[nodiscard]] document::Outcome make(const Subject& subject, const script::Arguments& arguments) const;

    /**
     * Add a mesh linked to a region, in its slot or another.
     **/
    [[nodiscard]] document::Outcome link(const Subject& subject, script::Arguments* arguments) const;

    /**
     * Link a linked mesh to another.
     **/
    [[nodiscard]] document::Outcome source(const Subject& subject, script::Arguments* arguments) const;

    /**
     * Weld a mesh to another, or change the distance of its weld.
     **/
    [[nodiscard]] document::Outcome weld(const Subject& subject, script::Arguments* arguments) const;

    /**
     * Take away the weld of a mesh to another, or all of its welds when none is named.
     **/
    [[nodiscard]] document::Outcome unweld(const Subject& subject, script::Arguments* arguments) const;

    [[nodiscard]] document::Outcome bind(const Subject& subject, script::Arguments* arguments) const;

    /**
     * Give points of a mesh a weight on a joint.
     **/
    [[nodiscard]] document::Outcome weigh(const Subject& subject, script::Arguments* arguments) const;

    Parts parts_;
};

};  // namespace v3d::editor::app::rig
