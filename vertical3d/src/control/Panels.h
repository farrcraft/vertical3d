/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/control/Panel.h>

#include <cstddef>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::control {

/**
 * The kinds of editor an area can show, and the panel that draws each.
 *
 * The list of kinds is fixed, so the commands that change an area's editor can be registered
 * before any panel is made. A viewport is drawn by the renderer, and has no panel. Every other
 * kind is given its panel once the editor has built it. An editor of a kind with no panel draws
 * nothing.
 **/
class Panels final {
 public:
    /**
     * A kind of editor, and what the Editor menu calls it.
     **/
    struct Kind final {
        std::string kind;
        std::string label;
    };

    /**
     * @return the kinds of editor an area can be changed to show, in the Editor menu's order
     **/
    static const std::vector<Kind>& kinds();

    /**
     * Give a kind the panel that draws it.
     * @return false, changing nothing, when the kind is not listed, is a viewport, or has a panel
     **/
    bool add(std::string_view kind, const boost::shared_ptr<Panel>& panel);

    /**
     * @return each listed kind but a viewport that has no panel
     **/
    std::vector<std::string> missing() const;

    /**
     * Draw an editor with its kind's panel. An editor of a kind with none draws nothing.
     **/
    void draw(const Panel::Drawn& drawn) const;

    /**
     * Tell every panel of each editor that was held at the last call and is not now, because it
     * has closed. An editor in a tab that is not chosen is held, and keeps what its panel holds.
     *
     * @param held the id of every editor the layouts hold
     **/
    void hold(const std::vector<std::size_t>& held);

 private:
    std::map<std::string, boost::shared_ptr<Panel>, std::less<>> panels_;
    // the editors the layouts held at the last call to hold()
    std::set<std::size_t> held_;
};

};  // namespace v3d::editor::control
