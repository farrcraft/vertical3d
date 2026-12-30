/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Change.h"

#include <api/brep/BRep.h>
#include <api/brep/HalfEdge.h>
#include <api/brep/Index.h>
#include <api/type/Failure.h>
#include <vertical3d/src/command/skin/Held.h>
#include <vertical3d/src/scene/deform/Blend.h>
#include <vertical3d/src/scene/deform/Deformer.h>
#include <vertical3d/src/scene/deform/Points.h>
#include <vertical3d/src/scene/deform/Stack.h>
#include <vertical3d/src/scene/deform/Targets.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <string>
#include <unordered_set>
#include <utility>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::command::blend {

namespace {

using scene::deform::PerPoint;

/**
 * How far each point is from where it was, or nothing when no point has moved.
 **/
PerPoint between(const PerPoint& from, const PerPoint& to) {
    if (from == to) {
        return {};
    }
    PerPoint offsets;
    offsets.reserve(from.size());
    for (std::size_t point = 0; point < from.size(); point++) {
        offsets.push_back(to[point] - from[point]);
    }
    return offsets;
}

/**
 * Whether two meshes have the same faces, of the same points under the same numbers.
 **/
bool numberedAlike(const v3d::brep::BRep& one, const v3d::brep::BRep& other) {
    if (one.vertexCount() != other.vertexCount() || one.edgeCount() != other.edgeCount() || one.faceCount() != other.faceCount()) {
        return false;
    }
    for (v3d::brep::Index id = 0; id < one.edgeCount(); id++) {
        const v3d::brep::HalfEdge& edge = *one.edge(id);
        const v3d::brep::HalfEdge& same = *other.edge(id);
        if (edge.vertex() != same.vertex() || edge.face() != same.face() || edge.next() != same.next()) {
            return false;
        }
    }
    return true;
}

/**
 * A name for a target that no other target of the geometry has. A new target is renamed from an
 * empty name.
 **/
std::string available(const v3d::brep::BRep& mesh, const Change::Renaming& renaming) {
    std::unordered_set<std::string> taken;
    for (const std::string& each : scene::deform::targetsOf(mesh.attributes())) {
        taken.insert(each);
    }
    taken.erase(renaming.target);
    return scene::Scene::unused(renaming.name, taken);
}

};  // namespace

/**
 **/
Change::Change(const Subject& subject, const std::string& name) :
    subject_(subject),
    mesh_(subject.mesh->geometry()),
    name_(name) {
}

/**
 **/
Change::Made Change::begun(const Subject& subject, const std::string& name) {
    if (!subject.scene || !subject.mesh || subject.scene->mesh(subject.mesh->id()) != subject.mesh) {
        return v3d::type::fail(name + ": a mesh of the scene is given");
    }
    return boost::shared_ptr<Change>(new Change(subject, name));
}

/**
 **/
std::unexpected<v3d::type::Failure> Change::refuse(const std::string& reason) const {
    return v3d::type::fail(name_ + ": " + reason);
}

/**
 **/
void Change::leave(const v3d::brep::BRep& mesh) {
    shapes_ = Shapes{ .before = mesh_->snapshot(), .after = mesh.snapshot() };
}

/**
 **/
void Change::addBlend(const std::string& target, float weight) {
    skin::Held held{ .mesh = subject_.mesh, .before = subject_.mesh->deformers(), .after = subject_.mesh->deformers() };
    const std::vector<scene::deform::Deformer>& others = held.before.deformers();
    std::unordered_set<std::string> taken;
    for (const scene::deform::Deformer& each : others) {
        taken.insert(each.name);
    }
    const auto place = std::ranges::find_if(others, [](const scene::deform::Deformer& each) { return !each.kind->blends(); });
    const std::int64_t id = subject_.scene->nextDocumentId();
    held.after.add({ .id = id, .name = scene::Scene::unused(target, taken), .kind = subject_.scene->kinds().named(scene::deform::Blend::NAME),
        .numbers = { { scene::deform::Blend::WEIGHT, weight } }, .target = target });
    held.after.move(id, static_cast<std::size_t>(place - others.begin()));
    subject_.scene->nextDocumentId(id + 1);
    items_.push_back({ .stack = held });
}

/**
 **/
std::expected<void, v3d::type::Failure> Change::addTarget(v3d::brep::BRep* mesh, const std::string& wanted, const PerPoint& offsets, float weight) {
    const std::string unique = available(*mesh, { .target = "", .name = wanted });
    if (const auto added = scene::deform::addTarget(mesh, unique, offsets); !added) {
        return refuse(added.error().reason);
    }
    leave(*mesh);
    addBlend(unique, weight);
    said_ = "added the blend shape target " + unique + " to " + subject_.mesh->name();
    return {};
}

/**
 **/
void Change::change(const std::string& target, const std::function<void(scene::deform::Stack* stack, const scene::deform::Deformer& blend)>& edit) {
    for (const boost::shared_ptr<scene::item::Mesh>& mesh : subject_.scene->sharing(mesh_.get())) {
        Bent bent{ .stack = { .mesh = mesh, .before = mesh->deformers(), .after = mesh->deformers() } };
        for (const scene::deform::Deformer& each : bent.stack.before.deformers()) {
            if (each.kind->blends() && each.target == target) {
                edit(&bent.stack.after, each);
            }
        }
        if (bent.stack.after == bent.stack.before) {
            continue;
        }
        const std::vector<std::pair<std::string, float>> left = bent.stack.after.numbers();
        for (const auto& [path, curve] : subject_.scene->curves(mesh->id())) {
            if (scene::deform::Stack::owns(path) && std::ranges::find(left, path, &std::pair<std::string, float>::first) == left.end()) {
                bent.curves.emplace(path, curve);
            }
        }
        items_.push_back(bent);
    }
}

/**
 **/
Change::Made Change::hold(const Subject& subject) {
    return begun(subject, "hold shape").and_then([&subject](const boost::shared_ptr<Change>& made) -> Made {
        const PerPoint* const held = scene::deform::heldShape(made->mesh_->attributes());
        if (held != nullptr && *held == scene::deform::pointsOf(*made->mesh_)) {
            made->said_ = "hold shape: " + subject.mesh->name() + " holds this shape already";
            return made;
        }
        v3d::brep::BRep copy = *made->mesh_;
        if (const auto done = scene::deform::holdShape(&copy); !done) {
            return made->refuse(done.error().reason);
        }
        made->leave(copy);
        made->said_ = "held the shape of " + subject.mesh->name() + ", to make a blend shape target of the next edit";
        return made;
    });
}

/**
 **/
Change::Made Change::release(const Subject& subject) {
    return begun(subject, "release shape").and_then([&subject](const boost::shared_ptr<Change>& made) -> Made {
        v3d::brep::BRep copy = *made->mesh_;
        if (!scene::deform::releaseShape(&copy.attributes())) {
            return made->refuse(subject.mesh->name() + " holds no shape");
        }
        made->leave(copy);
        made->said_ = "let go of the held shape of " + subject.mesh->name();
        return made;
    });
}

/**
 **/
Change::Made Change::add(const Subject& subject, const std::string& name) {
    return begun(subject, "add blend shape target").and_then([&](const boost::shared_ptr<Change>& made) -> Made {
        const PerPoint* const held = scene::deform::heldShape(made->mesh_->attributes());
        if (held == nullptr) {
            return made->refuse("hold the shape of " + subject.mesh->name() + " before the edit, or name a mesh to copy");
        }
        const PerPoint offsets = between(*held, scene::deform::pointsOf(*made->mesh_));
        if (offsets.empty()) {
            return made->refuse("no vertex of " + subject.mesh->name() + " has moved since its shape was held");
        }
        // the faces turn back with their points
        const v3d::brep::BRep::Snapshot back = scene::deform::moved(*made->mesh_, *held)->snapshot();
        v3d::brep::BRep::Snapshot parts = made->mesh_->snapshot();
        parts.vertices = back.vertices;
        parts.faces = back.faces;
        v3d::brep::BRep copy;
        copy.restore(parts);
        scene::deform::releaseShape(&copy.attributes());
        return made->addTarget(&copy, name.empty() ? "Target" : name, offsets, 1.0F).transform([&made]() { return made; });
    });
}

/**
 **/
Change::Made Change::from(const Subject& subject, const boost::shared_ptr<scene::item::Mesh>& source, const std::string& name) {
    return begun(subject, "add blend shape target").and_then([&](const boost::shared_ptr<Change>& made) -> Made {
        if (!source || subject.scene->mesh(source->id()) != source) {
            return made->refuse("the mesh to copy is one of the scene");
        }
        const boost::shared_ptr<const v3d::brep::BRep> shape = subject.scene->evaluate().shape(*source).geometry;
        if (!numberedAlike(*made->mesh_, *shape)) {
            return made->refuse(source->name() + " does not have the same vertices and faces as " + subject.mesh->name());
        }
        const PerPoint offsets = between(scene::deform::pointsOf(*made->mesh_), scene::deform::pointsOf(*shape));
        if (offsets.empty()) {
            return made->refuse(source->name() + " has the shape of " + subject.mesh->name() + " already");
        }
        v3d::brep::BRep copy = *made->mesh_;
        return made->addTarget(&copy, name.empty() ? source->name() : name, offsets, 0.0F).transform([&made]() { return made; });
    });
}

/**
 **/
Change::Made Change::use(const Subject& subject, const std::string& target) {
    return begun(subject, "use blend shape target").and_then([&](const boost::shared_ptr<Change>& made) -> Made {
        const std::string& item = subject.mesh->name();
        if (scene::deform::targetNamed(made->mesh_->attributes(), target) == nullptr) {
            return made->refuse(item + " has no blend shape target called " + target);
        }
        if (subject.deformer.empty()) {
            made->addBlend(target, 0.0F);
            made->said_ = "gave " + item + " a blend shape of " + target;
            return made;
        }
        const scene::deform::Deformer* const named = subject.mesh->deformers().named(subject.deformer);
        if (named == nullptr) {
            return made->refuse(item + " has no deformer called " + subject.deformer);
        }
        if (!named->kind->blends()) {
            return made->refuse(subject.deformer + " is not a blend shape");
        }
        if (named->target == target) {
            made->said_ = made->name_ + ": " + subject.deformer + " adds " + target + " already";
            return made;
        }
        skin::Held held{ .mesh = subject.mesh, .before = subject.mesh->deformers(), .after = subject.mesh->deformers() };
        held.after.aim(named->id, target);
        made->items_.push_back({ .stack = held });
        made->said_ = subject.deformer + " of " + item + " adds " + target;
        return made;
    });
}

/**
 **/
Change::Made Change::rename(const Subject& subject, const Renaming& renaming) {
    return begun(subject, "rename blend shape target").and_then([&](const boost::shared_ptr<Change>& made) -> Made {
        const std::string& item = subject.mesh->name();
        if (scene::deform::targetNamed(made->mesh_->attributes(), renaming.target) == nullptr) {
            return made->refuse(item + " has no blend shape target called " + renaming.target);
        }
        if (renaming.name.empty()) {
            return made->refuse("a name is given");
        }
        const std::string unique = available(*made->mesh_, renaming);
        if (unique == renaming.target) {
            made->said_ = made->name_ + ": " + unique + " has that name already";
            return made;
        }
        v3d::brep::BRep copy = *made->mesh_;
        scene::deform::renameTarget(&copy.attributes(), renaming.target, unique);
        made->leave(copy);
        made->change(renaming.target, [&unique](scene::deform::Stack* stack, const scene::deform::Deformer& blend) { stack->aim(blend.id, unique); });
        made->said_ = "renamed the blend shape target " + renaming.target + " of " + item + " to " + unique;
        return made;
    });
}

/**
 **/
Change::Made Change::remove(const Subject& subject, const std::string& target) {
    return begun(subject, "remove blend shape target").and_then([&](const boost::shared_ptr<Change>& made) -> Made {
        v3d::brep::BRep copy = *made->mesh_;
        if (!scene::deform::removeTarget(&copy.attributes(), target)) {
            return made->refuse(subject.mesh->name() + " has no blend shape target called " + target);
        }
        made->leave(copy);
        made->change(target, [](scene::deform::Stack* stack, const scene::deform::Deformer& blend) { stack->remove(blend.id); });
        made->said_ = "removed the blend shape target " + target + " from " + subject.mesh->name();
        return made;
    });
}

/**
 **/
void Change::undo() {
    if (shapes_) {
        mesh_->restore(shapes_->before);
    }
    for (const Bent& each : items_) {
        skin::give(subject_.scene.get(), *each.stack.mesh, each.stack.before);
        for (const auto& [path, curve] : each.curves) {
            subject_.scene->curve(each.stack.mesh->id(), path, curve);
        }
    }
}

/**
 **/
void Change::redo() {
    if (shapes_) {
        mesh_->restore(shapes_->after);
    }
    for (const Bent& each : items_) {
        skin::give(subject_.scene.get(), *each.stack.mesh, each.stack.after);
    }
}

/**
 **/
std::string Change::name() const {
    return name_;
}

/**
 **/
bool Change::empty() const {
    return !shapes_ && items_.empty();
}

/**
 **/
const std::string& Change::said() const noexcept {
    return said_;
}

};  // namespace v3d::editor::command::blend
