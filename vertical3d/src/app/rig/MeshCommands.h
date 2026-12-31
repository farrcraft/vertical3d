/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/Index.h>
#include <api/type/Failure.h>
#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/Reporter.h>
#include <vertical3d/src/command/figure/Change.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/document/Outcome.h>
#include <vertical3d/src/scene/item/flat/outline/Edges.h>
#include <vertical3d/src/script/Arguments.h>
#include <vertical3d/src/script/Parameter.h>
#include <vertical3d/src/selection/ChosenSlots.h>

#include <expected>
#include <functional>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::app::rig {

/**
 * The commands of a figure's meshes: make a region a mesh or trace it, link one to it, change its
 * points and fixed edges, bind it to joints and weigh its points. The last two take a clip, a
 * bounding box and a path as well.
 *
 * Each acts on the region of a slot, which it finds as the other commands of a region do.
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
        // the slots chosen in the outliner and the views, which a command left without one acts on
        const boost::shared_ptr<selection::ChosenSlots>& slots;
    };

    explicit MeshCommands(const Parts& parts);

    void registerCommands(CommandTable* table) const;

 private:
    using Subject = command::figure::Change::Subject;
    using Ends = scene::item::flat::outline::Ends;
    using Made = std::function<document::Outcome(const Subject& subject, script::Arguments* arguments)>;

    /**
     * Registers a command of a region, which also takes what says which region it is.
     * @param what what the command does, which begins a refusal
     **/
    using Register = std::function<void(const std::string& name, std::vector<script::Parameter> taken, const std::string& what, const Made& made)>;

    /**
     * How far along an edge a point goes when nothing says.
     **/
    static constexpr double MIDDLE = 0.5;

    /**
     * Register the commands that trace a mesh, and change its points and fixed edges.
     **/
    void registerEdits(const Register& region) const;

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

    [[nodiscard]] document::Outcome bind(const Subject& subject, script::Arguments* arguments) const;

    /**
     * Give points of a mesh a weight on a joint.
     **/
    [[nodiscard]] document::Outcome weigh(const Subject& subject, script::Arguments* arguments) const;

    Parts parts_;
};

};  // namespace v3d::editor::app::rig
