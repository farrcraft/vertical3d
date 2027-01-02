/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Change.h"

#include <api/type/Failure.h>
#include <vertical3d/src/scene/constraint/Constraint.h>
#include <vertical3d/src/scene/constraint/List.h>
#include <vertical3d/src/scene/constraint/Order.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <string>
#include <vector>

#include "Held.h"
#include "Names.h"

#include <boost/shared_ptr.hpp>

namespace v3d::editor::command::constraint {

/**
 **/
Change::Change(const Subject& subject, const std::string& name) :
    subject_(subject),
    name_(name),
    before_(*subject.scene),
    after_(before_.list()) {
}

/**
 **/
Change::Made Change::begun(const Subject& subject, const std::string& name) {
    if (!subject.scene) {
        return v3d::type::fail(name + ": a scene is given");
    }
    if (subject.scene->constraints().named(subject.constraint) == nullptr) {
        return v3d::type::fail(name + ": the scene has no constraint called " + subject.constraint);
    }
    return boost::shared_ptr<Change>(new Change(subject, name));
}

/**
 **/
const scene::constraint::Constraint& Change::constraint() const {
    return *before_.list().named(subject_.constraint);
}

/**
 **/
Change::Made Change::checked(const boost::shared_ptr<Change>& made) {
    if (const auto allowed = made->subject_.scene->constrainable(made->after_); !allowed) {
        return v3d::type::fail(made->name_ + ": " + allowed.error().reason);
    }
    return made;
}

/**
 **/
Change::Made Change::add(const boost::shared_ptr<scene::Scene>& scene, const scene::constraint::Constraint& wanted) {
    return add(scene, std::vector<scene::constraint::Constraint>{ wanted });
}

/**
 **/
Change::Made Change::add(const boost::shared_ptr<scene::Scene>& scene, const std::vector<scene::constraint::Constraint>& wanted) {
    const std::string name = "add constraint";
    const bool kinds = std::ranges::all_of(wanted, [](const scene::constraint::Constraint& each) { return each.kind != nullptr; });
    if (!scene || wanted.empty() || !kinds) {
        return v3d::type::fail(name + ": a scene and a kind are given");
    }
    const boost::shared_ptr<Change> made(new Change({ .scene = scene, .constraint = {} }, name));
    std::int64_t next = scene->nextDocumentId();
    std::string names;
    for (const scene::constraint::Constraint& each : wanted) {
        scene::constraint::Constraint added = each;
        added.id = next++;
        added.name = available(made->after_, each.name.empty() ? each.kind->title() : each.name);
        made->after_.add(added);
        names += (names.empty() ? "" : ", ") + added.name;
    }
    made->said_ = (wanted.size() == 1 ? "added the constraint " : "added the constraints ") + names;
    return checked(made).transform([&](const boost::shared_ptr<Change>& ready) {
        scene->nextDocumentId(next);
        return ready;
    });
}

/**
 **/
Change::Made Change::remove(const Subject& subject) {
    return begun(subject, "remove constraint").transform([&subject](const boost::shared_ptr<Change>& made) {
        made->after_.remove(made->constraint().id);
        made->said_ = "removed the constraint " + subject.constraint;
        return made;
    });
}

/**
 **/
boost::shared_ptr<Change> Change::release(const boost::shared_ptr<scene::Scene>& scene, const scene::item::Item& item) {
    boost::shared_ptr<Change> made(new Change({ .scene = scene, .constraint = {} }, "remove constraint"));
    std::string names;
    for (const scene::constraint::Constraint& each : made->before_.list().constraints()) {
        if (std::ranges::find(each.items, item.documentId()) != each.items.end()) {
            made->after_.remove(each.id);
            names += (names.empty() ? "" : ", ") + each.name;
        }
    }
    made->said_ = went(names);
    return made;
}

/**
 **/
Change::Made Change::rename(const Subject& subject, const std::string& name) {
    if (name.empty()) {
        return v3d::type::fail("rename constraint: a name is given");
    }
    return begun(subject, "rename constraint").transform([&subject, &name](const boost::shared_ptr<Change>& made) {
        scene::constraint::Constraint renamed = made->constraint();
        scene::constraint::List others = made->before_.list();
        others.remove(renamed.id);
        renamed.name = available(others, name);
        made->after_.replace(renamed);
        made->said_ = made->empty() ? "rename constraint: " + renamed.name + " has that name already" :
            "renamed " + subject.constraint + " to " + renamed.name;
        return made;
    });
}

/**
 **/
Change::Made Change::enable(const Subject& subject, bool on) {
    return begun(subject, on ? "enable constraint" : "disable constraint").transform([&subject, on](const boost::shared_ptr<Change>& made) {
        scene::constraint::Constraint switched = made->constraint();
        switched.on = on;
        made->after_.replace(switched);
        const std::string state = on ? "on" : "off";
        made->said_ = made->empty() ? made->name_ + ": " + subject.constraint + " is " + state + " already" : "switched " + subject.constraint + " " + state;
        return made;
    });
}

/**
 **/
Change::Made Change::reorder(const Subject& subject, std::size_t place) {
    return begun(subject, "reorder constraint").and_then([&subject, place](const boost::shared_ptr<Change>& made) -> Made {
        const std::size_t count = made->after_.constraints().size();
        if (place >= count) {
            return v3d::type::fail("reorder constraint: there is no place " + std::to_string(place) + ", and the last is " + std::to_string(count - 1));
        }
        made->after_.reorder(made->constraint().id, place);
        made->said_ = made->empty() ? "reorder constraint: " + subject.constraint + " is there already" :
            "moved " + subject.constraint + " to place " + std::to_string(place);
        return made;
    });
}

/**
 **/
Change::Made Change::order(const boost::shared_ptr<scene::Scene>& scene) {
    boost::shared_ptr<Change> made(new Change({ .scene = scene, .constraint = {} }, "order constraints"));
    made->after_ = scene::constraint::List();
    for (const std::int64_t id : scene::constraint::Order(*scene).suggested()) {
        made->after_.add(*made->before_.list().at(id));
    }
    made->said_ = made->empty() ? "order constraints: each one is after those it reads already" : "put each constraint after those it reads";
    return made;
}

/**
 **/
Change::Made Change::set(const Subject& subject, const scene::constraint::Constraint& wanted) {
    return begun(subject, "set constraint").and_then([&](const boost::shared_ptr<Change>& made) {
        scene::constraint::Constraint given = made->constraint();
        given.items = wanted.items;
        given.target = wanted.target;
        given.pole = wanted.pole;
        given.numbers = wanted.numbers;
        made->after_.replace(given);
        made->said_ = made->empty() ? "set constraint: " + subject.constraint + " is as it was asked to be already" : "changed " + subject.constraint;
        return checked(made);
    });
}

/**
 **/
void Change::undo() {
    before_.restore(subject_.scene.get());
}

/**
 **/
void Change::redo() {
    Held::give(subject_.scene.get(), after_);
}

/**
 **/
std::string Change::name() const {
    return name_;
}

/**
 **/
bool Change::empty() const {
    return before_.list() == after_;
}

/**
 **/
const std::string& Change::said() const noexcept {
    return said_;
}

};  // namespace v3d::editor::command::constraint
