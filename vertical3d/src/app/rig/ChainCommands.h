/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/Reporter.h>
#include <vertical3d/src/app/Tools.h>
#include <vertical3d/src/command/chain/Made.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/script/Arguments.h>

#include <functional>
#include <string>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::app::rig {

/**
 * The commands that change the chains joints make, and those that pose joints as they rest or were
 * bound. One more selects a skeleton, and others choose how a drag draws and moves joints.
 **/
class ChainCommands final {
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

    explicit ChainCommands(const Parts& parts);

    void registerCommands(CommandTable* table) const;

 private:
    /**
     * Put a joint between the one named and the one above it. With none named it is the selected
     * one, or the lower of the two selected.
     **/
    [[nodiscard]] Ran insert(script::Arguments* arguments) const;

    /**
     * Put a joint beneath another. With neither named, the second of two selected goes beneath the
     * first, in the scene's order.
     **/
    [[nodiscard]] Ran connect(script::Arguments* arguments) const;

    [[nodiscard]] Ran orient(script::Arguments* arguments) const;
    [[nodiscard]] Ran mirror(script::Arguments* arguments) const;
    [[nodiscard]] Ran displace(script::Arguments* arguments) const;
    [[nodiscard]] Ran toBind(script::Arguments* arguments) const;

    /**
     * Select every joint of the skeletons that the items named, or those selected, are joints of,
     * and nothing else. An item that is not a joint is passed over.
     **/
    [[nodiscard]] Ran selectSkeletons(script::Arguments* arguments) const;

    /**
     * Run a change on the joints a command's "items" names, or on those selected.
     * @param what what the command does, which begins the refusal
     **/
    [[nodiscard]] Ran change(script::Arguments* arguments, const std::string& what,
        const std::function<command::chain::Made(const boost::shared_ptr<scene::Scene>& scene, const scene::Items& items)>& make) const;

    /**
     * Put a change in the history, and say what it did.
     **/
    [[nodiscard]] Ran report(const command::chain::Made& made) const;

    /**
     * The item a parameter names.
     **/
    [[nodiscard]] boost::shared_ptr<scene::item::Item> named(const std::string& name) const;

    Parts parts_;
};

};  // namespace v3d::editor::app::rig
