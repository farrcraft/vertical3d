/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/ui/Image.h>
#include <api/ui/Immediate.h>
#include <vertical3d/src/command/constraint/Change.h>
#include <vertical3d/src/control/deform/Parts.h>
#include <vertical3d/src/control/shading/NameField.h>
#include <vertical3d/src/scene/constraint/Constraint.h>
#include <vertical3d/src/scene/constraint/Kind.h>
#include <vertical3d/src/scene/constraint/Order.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>

/**
 * The rows the properties editor shows of the constraints that join an item to others.
 **/
namespace v3d::editor::control::constraint {

/**
 * The rows of the constraints that pose an item, then of those that follow it, each in the order
 * they are solved, and the lists that have the item follow another.
 *
 * A row has its kind's icon, its name, and an eye that switches it on and off. A click on the row
 * folds what is under it. That is its name, its place in the order, what it joins, its numbers with
 * a count of their keys, and buttons that move it and take it out. The rows of those that follow
 * the item start folded. A constraint that is solved too early says so. Every change is one of the
 * document's operations.
 **/
class ConstraintRows final {
 public:
    /**
     * What gives the image an icon's source resolves to.
     **/
    using Icons = std::function<v3d::ui::Image(const std::string& source)>;

    /**
     * Draws numbers of the item that holds them, by their paths, and writes what is dragged or
     * typed into them. That item is the first a constraint poses, which may not be the one shown.
     **/
    using Numbers = std::function<void(const boost::shared_ptr<scene::item::Item>& holder, const std::vector<std::string>& paths)>;

    explicit ConstraintRows(const deform::Parts& parts);

    /**
     * Resolve the rows' icons and eyes through this. With none, no row has either.
     **/
    void icons(const Icons& resolve);

    /**
     * Draw the constraints of an item.
     *
     * @param editor the editor's id, which keeps its folds apart from another's
     **/
    void draw(v3d::ui::Immediate* ui, std::size_t editor, const boost::shared_ptr<scene::item::Item>& item, const Numbers& numbers);

    /**
     * Drop which rows an editor has folded.
     **/
    void forget(std::size_t editor);

    /**
     * @return the document ids of the items that hold the numbers of the constraints shown for an
     *         item
     **/
    static std::set<std::int64_t> holders(const scene::Scene& scene, const scene::item::Item& item);

    /**
     * @return the source of a kind's icon
     **/
    static std::string iconOf(const scene::constraint::Kind& kind);

 private:
    using Constraint = scene::constraint::Constraint;
    using Subject = command::constraint::Change::Subject;

    /**
     * What one editor keeps between frames.
     **/
    struct State final {
        std::set<std::int64_t> flipped;                     /**< the ids of the constraints whose rows are not as they start **/
        std::map<std::int64_t, shading::NameField> names;   /**< the name field of each constraint drawn, by its id **/
        bool snap = false;                                  /**< whether what is added goes to its target **/
    };

    /**
     * A constraint and where it is in the scene's list.
     **/
    struct Placed final {
        const Constraint& constraint;
        bool poses = false;     /**< whether it poses the item shown, rather than follows it **/
        std::size_t place = 0;
        std::size_t count = 0;  /**< how many constraints the scene has **/
        const scene::constraint::Order& order;
    };

    /**
     * Draw one constraint.
     **/
    void row(v3d::ui::Immediate* ui, const Placed& placed, const Numbers& numbers, State* state) const;

    /**
     * Draw where a constraint is in the order, and what poses an item after it that it reads.
     **/
    void place(v3d::ui::Immediate* ui, const Placed& placed) const;

    /**
     * Draw the lists of what a constraint joins: where its chain starts, its target and its pole.
     * @return whether one was changed
     **/
    bool joins(v3d::ui::Immediate* ui, const Subject& subject, const Constraint& constraint) const;

    /**
     * Draw the list of the joints a chain can start from, down to its last.
     * @return whether one was chosen
     **/
    bool chain(v3d::ui::Immediate* ui, const Subject& subject, const Constraint& constraint) const;

    /**
     * Draw a constraint's numbers, each group with a count of its keys.
     **/
    void settings(v3d::ui::Immediate* ui, const Constraint& constraint, const Numbers& numbers) const;

    /**
     * Draw the buttons that move a constraint in the order and take it out.
     **/
    void buttons(v3d::ui::Immediate* ui, const Subject& subject, const Placed& placed) const;

    /**
     * Draw the lists that have the item follow another. An ik bends the joint shown and the one
     * above it.
     **/
    void add(v3d::ui::Immediate* ui, const boost::shared_ptr<scene::item::Item>& item, State* state) const;

    /**
     * End the edit of a number under way, and do a change made from what it left.
     **/
    void change(const std::function<command::constraint::Change::Made()>& make) const;

    deform::Parts parts_;
    Icons icons_;
    std::map<std::size_t, State> states_;
};

};  // namespace v3d::editor::control::constraint
