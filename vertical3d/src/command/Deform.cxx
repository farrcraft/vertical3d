/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Deform.h"

#include <api/type/Failure.h>
#include <vertical3d/src/scene/deform/Deformer.h>
#include <vertical3d/src/scene/deform/Kind.h>
#include <vertical3d/src/scene/deform/Split.h>
#include <vertical3d/src/scene/deform/Stack.h>
#include <vertical3d/src/scene/deform/wrap/Binding.h>
#include <vertical3d/src/scene/deform/wrap/Wrap.h>
#include <vertical3d/src/scene/evaluation/Beneath.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <string>
#include <unordered_set>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::command {

namespace {

using scene::deform::wrap::Binding;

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

/**
 * The mesh item of a document id, or null when the scene has none.
 **/
boost::shared_ptr<scene::item::Mesh> meshOf(const scene::Scene& scene, std::int64_t document) {
    const auto found = std::ranges::find(scene.items(), document, [](const boost::shared_ptr<scene::item::Item>& each) { return each->documentId(); });
    return found == scene.items().end() ? nullptr : scene::item::as<scene::item::Mesh>(*found);
}

/**
 * Bind the points that a place in a mesh's stack is given to the surface of another, as both show.
 **/
std::expected<boost::shared_ptr<const Binding>, v3d::type::Failure> bound(const scene::Scene& scene, const scene::item::Mesh& mesh, std::size_t place,
    const scene::item::Mesh& surface) {
    const scene::evaluation::Evaluation shown = scene.evaluate();
    const glm::dmat4 world(shown.placed(mesh.id()).world);
    const glm::dmat4 matrix = glm::inverse(world) * glm::dmat4(shown.placed(surface.id()).world);
    if (!scene::deform::finite(matrix) || !scene::deform::finite(glm::inverse(matrix))) {
        return v3d::type::fail(mesh.name() + " cannot be bound where it or " + surface.name() + " is scaled to nothing");
    }
    const std::vector<glm::vec3> points = scene::evaluation::beneath(scene, shown, mesh, mesh.deformers(), place);
    return scene::deform::wrap::bind({ .mesh = *mesh.geometry(), .points = points, .surface = *shown.shape(surface).geometry, .matrix = matrix })
        .transform([](const Binding& made) -> boost::shared_ptr<const Binding> { return boost::make_shared<Binding>(made); });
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
    const std::int64_t id = scene->nextDocumentId();
    made->after_.add({ .id = id, .name = unique, .kind = known });
    if (known->blends()) {
        const std::vector<scene::deform::Deformer>& others = made->before_.deformers();
        const auto place = std::ranges::find_if(others, [](const scene::deform::Deformer& each) { return !each.kind->blends(); });
        made->after_.move(id, static_cast<std::size_t>(place - others.begin()));
    }
    scene->nextDocumentId(id + 1);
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
Deform::Made Deform::bind(const Subject& subject, const boost::shared_ptr<scene::item::Mesh>& surface) {
    const std::string name = "bind wrap";
    if (!subject.scene || !subject.mesh || subject.scene->mesh(subject.mesh->id()) != subject.mesh) {
        return v3d::type::fail(name + ": a mesh of the scene is given");
    }
    const scene::item::Mesh& mesh = *subject.mesh;
    const scene::deform::Stack& stack = mesh.deformers();
    const scene::deform::Deformer* wrap = subject.deformer.empty() ? nullptr : stack.named(subject.deformer);
    if (!subject.deformer.empty() && wrap == nullptr) {
        return v3d::type::fail(name + ": " + mesh.name() + " has no deformer called " + subject.deformer);
    }
    if (wrap != nullptr && !wrap->kind->wraps()) {
        return v3d::type::fail(name + ": " + subject.deformer + " is not a wrap");
    }
    const boost::shared_ptr<scene::item::Mesh> followed = surface ? surface : meshOf(*subject.scene, wrap == nullptr ? 0 : wrap->item);
    if (!followed) {
        return v3d::type::fail(name + ": name the mesh that " + mesh.name() + " is to follow, as the surface");
    }
    if (followed == subject.mesh) {
        return v3d::type::fail(name + ": " + mesh.name() + " cannot follow itself");
    }
    if (subject.scene->mesh(followed->id()) != followed) {
        return v3d::type::fail(name + ": " + followed->name() + " is not a mesh of the scene");
    }
    if (wrap == nullptr) {
        const auto found = std::ranges::find_if(stack.deformers(),
            [&followed](const scene::deform::Deformer& each) { return each.kind->wraps() && each.item == followed->documentId(); });
        wrap = found == stack.deformers().end() ? nullptr : &*found;
    }

    boost::shared_ptr<Deform> made(new Deform(subject, name));
    const std::size_t place = wrap == nullptr ? stack.deformers().size() : static_cast<std::size_t>(wrap - stack.deformers().data());
    const std::int64_t id = wrap == nullptr ? subject.scene->nextDocumentId() : wrap->id;
    if (wrap == nullptr) {
        made->after_.add({ .id = id, .name = available(stack, "Wrap"), .kind = subject.scene->kinds().named(scene::deform::wrap::Wrap::NAME) });
    }
    made->after_.refer(id, followed->documentId());
    const std::expected<boost::shared_ptr<const Binding>, v3d::type::Failure> binding = bound(*subject.scene, mesh, place, *followed);
    if (!binding) {
        return v3d::type::fail(name + ": " + binding.error().reason);
    }
    // a wrap bound as it was keeps the binding it has, so that nothing changes
    const bool same = wrap != nullptr && wrap->binding && *wrap->binding == **binding;
    made->after_.bind(id, same ? wrap->binding : *binding);
    if (const auto bendable = subject.scene->bendable(mesh.id(), made->after_); !bendable) {
        return v3d::type::fail(name + ": " + bendable.error().reason);
    }
    subject.scene->nextDocumentId(std::max(subject.scene->nextDocumentId(), id + 1));
    made->said_ = made->empty() ? name + ": " + mesh.name() + " is bound to " + followed->name() + " there already" :
        "bound " + mesh.name() + " to the surface of " + followed->name();
    return made;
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
