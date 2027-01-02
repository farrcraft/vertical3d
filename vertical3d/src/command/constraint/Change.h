/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>
#include <vertical3d/src/command/Command.h>
#include <vertical3d/src/scene/constraint/Constraint.h>
#include <vertical3d/src/scene/constraint/List.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>

#include <cstddef>
#include <expected>
#include <string>
#include <vector>

#include "Held.h"

#include <boost/shared_ptr.hpp>

namespace v3d::editor::command::constraint {

/**
 * A change to a scene's constraints. Some are added, or all of them are put in order. Or one is
 * taken out, renamed, switched on or off, moved in the order they are solved, or given other items,
 * another target, another pole or other numbers.
 *
 * It holds the whole list from before the change and from after it, and undo and redo give the
 * scene either. A constraint taken out takes the curves of its numbers with it, and undo puts them
 * back.
 *
 * Each function that makes a change leaves the scene as it is, and redo() makes the change. A
 * constraint is named by its name, which no other in the scene has. A change the scene refuses is a
 * failure that names the items.
 **/
class Change final : public Command {
 public:
    /**
     * A change to make, or why there is none. A change that changes nothing is empty().
     **/
    using Made = std::expected<boost::shared_ptr<Change>, v3d::type::Failure>;

    /**
     * Which constraint of a scene a change is to.
     **/
    struct Subject final {
        boost::shared_ptr<scene::Scene> scene;
        std::string constraint;
    };

    /**
     * Add a constraint to be solved after the others. It is given the document's next id when this
     * is called.
     *
     * @param wanted what to add, with its kind and its items. Its id is not read. An empty name is
     *        its kind's title, and a name another has takes the lowest free number after a dot. A
     *        number it does not hold is its kind's initial one
     **/
    [[nodiscard]] static Made add(const boost::shared_ptr<scene::Scene>& scene, const scene::constraint::Constraint& wanted);

    /**
     * Add several constraints as one change, in the order given, each as one alone is added.
     **/
    [[nodiscard]] static Made add(const boost::shared_ptr<scene::Scene>& scene, const std::vector<scene::constraint::Constraint>& wanted);

    [[nodiscard]] static Made remove(const Subject& subject);

    /**
     * Take out every constraint that poses an item, which is then free to go.
     *
     * @return the change, which is empty() when no constraint poses it. said() is the sentence
     *         went() gives, or nothing
     **/
    static boost::shared_ptr<Change> release(const boost::shared_ptr<scene::Scene>& scene, const scene::item::Item& item);

    /**
     * Give a constraint a name, made unique as add() makes one.
     **/
    [[nodiscard]] static Made rename(const Subject& subject, const std::string& name);

    /**
     * Switch a constraint on or off. One that is off keeps its place, its numbers and its curves.
     **/
    [[nodiscard]] static Made enable(const Subject& subject, bool on);

    /**
     * Move a constraint to a place in the order, 0 for the first to be solved.
     *
     * @return the change, or why there is none: the scene has no such place
     **/
    [[nodiscard]] static Made reorder(const Subject& subject, std::size_t place);

    /**
     * Put every constraint after those it reads, as scene::constraint::Order suggests.
     **/
    [[nodiscard]] static Made order(const boost::shared_ptr<scene::Scene>& scene);

    /**
     * Give a constraint other items, another target, another pole or other numbers.
     *
     * @param wanted the constraint as it is to be. Its id, its name, its kind and its switch are
     *        not read
     **/
    [[nodiscard]] static Made set(const Subject& subject, const scene::constraint::Constraint& wanted);

    void undo() override;
    void redo() override;
    std::string name() const override;

    /**
     * @return whether the change changes nothing
     **/
    bool empty() const;

    /**
     * @return what the change did, in words, or that it changes nothing
     **/
    const std::string& said() const noexcept;

 private:
    Change(const Subject& subject, const std::string& name);

    /**
     * The start of a change to the constraint a subject names.
     *
     * @param name what the change is called, which begins a refusal
     **/
    static Made begun(const Subject& subject, const std::string& name);

    /**
     * @return the constraint the change is to, as it was before
     **/
    const scene::constraint::Constraint& constraint() const;

    /**
     * @return a change made ready, or why the scene refuses it
     **/
    static Made checked(const boost::shared_ptr<Change>& made);

    Subject subject_;
    std::string name_;
    std::string said_;
    Held before_;
    scene::constraint::List after_;
};

};  // namespace v3d::editor::command::constraint
