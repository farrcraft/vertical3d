/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Deform.h"

#include <api/type/Failure.h>
#include <vertical3d/src/scene/deform/Deformer.h>
#include <vertical3d/src/scene/deform/Kind.h>
#include <vertical3d/src/scene/deform/Stack.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>

#include <cstddef>
#include <expected>
#include <string>
#include <unordered_set>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::command {

namespace {

/**
 * A name no deformer of a stack has. The stack is without the deformer the name is for.
 **/
std::string available(const scene::deform::Stack& others, const std::string& wanted) {
    std::unordered_set<std::string> taken;
    for (const scene::deform::Deformer& each : others.deformers()) {
        taken.insert(each.name);
    }
    return scene::Scene::unused(wanted, taken);
}

};  // namespace

/**
 **/
Deform::Deform(const Subject& subject, const std::string& name) :
    subject_(subject),
    name_(name),
    before_(subject.mesh->deformers()),
    after_(before_) {
}

/**
 **/
Deform::Made Deform::begun(const Subject& subject, const std::string& name) {
    if (!subject.scene || !subject.mesh) {
        return v3d::type::fail(name + ": a mesh is given");
    }
    if (subject.mesh->deformers().named(subject.deformer) == nullptr) {
        return v3d::type::fail(name + ": " + subject.mesh->name() + " has no deformer called " + subject.deformer);
    }
    return boost::shared_ptr<Deform>(new Deform(subject, name));
}

/**
 **/
const scene::deform::Deformer& Deform::deformer() const {
    return *before_.named(subject_.deformer);
}

/**
 **/
Deform::Made Deform::add(const boost::shared_ptr<scene::Scene>& scene, const boost::shared_ptr<scene::item::Mesh>& mesh,
    const std::string& kind, const std::string& name) {
    if (!scene || !mesh) {
        return v3d::type::fail("add deformer: a mesh is given");
    }
    const boost::shared_ptr<const scene::deform::Kind> known = scene->kinds().named(kind);
    if (!known) {
        return v3d::type::fail("add deformer: there is no kind of deformer called " + kind);
    }
    std::string wanted = name.empty() ? kind : name;
    if (name.empty() && wanted.front() >= 'a' && wanted.front() <= 'z') {
        wanted.front() = static_cast<char>(wanted.front() - 'a' + 'A');
    }
    boost::shared_ptr<Deform> made(new Deform({ .scene = scene, .mesh = mesh }, "add deformer"));
    const std::string unique = available(made->before_, wanted);
    made->after_.add({ .id = scene->nextDocumentId(), .name = unique, .kind = known });
    scene->nextDocumentId(scene->nextDocumentId() + 1);
    made->said_ = "added " + unique + " to " + mesh->name();
    return made;
}

/**
 **/
Deform::Made Deform::remove(const Subject& subject) {
    return begun(subject, "remove deformer").transform([&subject](const boost::shared_ptr<Deform>& made) {
        made->after_.remove(made->deformer().id);
        scene::deform::Stack gone;
        gone.add(made->deformer());
        const scene::Curves curves = subject.scene->curves(subject.mesh->id());
        for (const auto& [path, number] : gone.numbers()) {
            const auto found = curves.find(path);
            if (found != curves.end()) {
                made->curves_.insert(*found);
            }
        }
        made->said_ = "removed " + subject.deformer + " from " + subject.mesh->name();
        return made;
    });
}

/**
 **/
Deform::Made Deform::rename(const Subject& subject, const std::string& name) {
    if (name.empty()) {
        return v3d::type::fail("rename deformer: a name is given");
    }
    return begun(subject, "rename deformer").transform([&subject, &name](const boost::shared_ptr<Deform>& made) {
        scene::deform::Stack others = made->before_;
        others.remove(made->deformer().id);
        const std::string unique = available(others, name);
        made->after_.rename(made->deformer().id, unique);
        made->said_ = made->empty() ? "rename deformer: " + unique + " has that name already" : "renamed " + subject.deformer + " to " + unique;
        return made;
    });
}

/**
 **/
Deform::Made Deform::enable(const Subject& subject, bool on) {
    return begun(subject, on ? "enable deformer" : "disable deformer").transform([&subject, on](const boost::shared_ptr<Deform>& made) {
        made->after_.enable(made->deformer().id, on);
        const std::string state = on ? "on" : "off";
        made->said_ = made->empty() ? made->name_ + ": " + subject.deformer + " is " + state + " already" : "switched " + subject.deformer + " " + state;
        return made;
    });
}

/**
 **/
Deform::Made Deform::reorder(const Subject& subject, std::size_t place) {
    return begun(subject, "reorder deformer").and_then([&subject, place](const boost::shared_ptr<Deform>& made) -> Made {
        const std::size_t count = made->before_.deformers().size();
        if (place >= count) {
            return v3d::type::fail("reorder deformer: " + subject.mesh->name() + " has no place " + std::to_string(place) + ", and its last is " +
                std::to_string(count - 1));
        }
        made->after_.move(made->deformer().id, place);
        made->said_ = made->empty() ? "reorder deformer: " + subject.deformer + " is there already" :
            "moved " + subject.deformer + " to place " + std::to_string(place);
        return made;
    });
}

/**
 **/
void Deform::undo() {
    subject_.scene->deformers(subject_.mesh->id(), before_);
    for (const auto& [path, curve] : curves_) {
        subject_.scene->curve(subject_.mesh->id(), path, curve);
    }
}

/**
 **/
void Deform::redo() {
    subject_.scene->deformers(subject_.mesh->id(), after_);
}

/**
 **/
std::string Deform::name() const {
    return name_;
}

/**
 **/
bool Deform::empty() const {
    return before_ == after_;
}

/**
 **/
const std::string& Deform::said() const noexcept {
    return said_;
}

};  // namespace v3d::editor::command
