/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Change.h"

#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/Vertex.h>
#include <api/brep/weight/Edit.h>
#include <api/brep/weight/Groups.h>
#include <api/brep/weight/Influence.h>
#include <api/type/Failure.h>
#include <vertical3d/src/command/weight/Change.h>
#include <vertical3d/src/document/Counted.h>
#include <vertical3d/src/scene/deform/Deformer.h>
#include <vertical3d/src/scene/deform/Skinning.h>
#include <vertical3d/src/scene/deform/Split.h>
#include <vertical3d/src/scene/deform/Stack.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/item/Joint.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <limits>
#include <string>
#include <unordered_set>
#include <vector>

#include "Bones.h"
#include "Held.h"

#include <boost/shared_ptr.hpp>
#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::command::skin {

namespace {

using scene::deform::Skinning;
using v3d::brep::weight::Influence;
using v3d::brep::weight::Influences;

/**
 * What an edit of the weights did, in words, or why it was refused.
 **/
using Said = std::expected<std::string, v3d::type::Failure>;

/**
 * The matrix from a mesh's own space to a joint's, as both stand, or why there is none.
 **/
std::expected<glm::mat4, v3d::type::Failure> standing(const scene::evaluation::Evaluation& evaluation, const scene::item::Mesh& mesh,
    const scene::item::Joint& joint) {
    const glm::dmat4 placed(evaluation.placed(mesh.id()).world);
    glm::dmat4 matrix = glm::inverse(glm::dmat4(evaluation.placed(joint.id()).world)) * placed;
    if (!scene::deform::finite(matrix) || !scene::deform::finite(glm::inverse(placed))) {
        return v3d::type::fail(mesh.name() + " cannot be bound where it or " + joint.name() + " is scaled to nothing");
    }
    // the inverse of a matrix that only places can leave a little in its last row
    for (int column = 0; column < 4; column++) {
        matrix[column][3] = column == 3 ? 1.0 : 0.0;
    }
    return glm::mat4(matrix);
}

/**
 * What a skin is to follow: each joint as it stands, with the groups it has in the skin, or the
 * group of its name.
 **/
std::expected<Skinning, v3d::type::Failure> bound(const scene::Scene& scene, const scene::item::Mesh& mesh, const Skinning& held,
    const Change::Joints& joints) {
    const scene::evaluation::Evaluation evaluation = scene.evaluate();
    std::unordered_set<std::string> taken;
    for (const Skinning::Bind& bind : held.binds) {
        taken.insert(bind.group);
    }
    Skinning made{ .method = held.method };
    std::unordered_set<std::int64_t> done;
    for (const boost::shared_ptr<scene::item::Joint>& joint : joints) {
        if (!joint || scene.item(joint->id()) != joint) {
            return v3d::type::fail((joint ? joint->name() : std::string("what was given")) + " is not a joint of the scene");
        }
        if (!done.insert(joint->documentId()).second) {
            continue;
        }
        const std::expected<glm::mat4, v3d::type::Failure> matrix = standing(evaluation, mesh, *joint);
        if (!matrix) {
            return std::unexpected(matrix.error());
        }
        const std::size_t before = made.binds.size();
        for (const Skinning::Bind& bind : held.binds) {
            if (bind.joint == joint->documentId()) {
                made.binds.push_back({ .group = bind.group, .joint = bind.joint, .matrix = *matrix });
            }
        }
        if (made.binds.size() == before) {
            const std::string group = scene::Scene::unused(joint->name(), taken);
            taken.insert(group);
            made.binds.push_back({ .group = group, .joint = joint->documentId(), .matrix = *matrix });
        }
    }
    return made;
}

/**
 * Add the groups of a skin's binds that a geometry does not have.
 * @return the place of each bind's group, or why one could not be added
 **/
std::expected<std::vector<v3d::brep::Index>, v3d::type::Failure> grouped(v3d::brep::BRep* geometry, const Skinning& skinning) {
    std::vector<v3d::brep::Index> places;
    for (const Skinning::Bind& bind : skinning.binds) {
        const auto place = v3d::brep::weight::groupNamed(*geometry, bind.group);
        const std::expected<v3d::brep::Index, v3d::type::Failure> added = place ? *place : v3d::brep::weight::addGroup(*geometry, bind.group);
        if (!added) {
            return std::unexpected(added.error());
        }
        places.push_back(*added);
    }
    return places;
}

/**
 * Put each point that is in none of some groups wholly in the one whose bones are nearest.
 *
 * @param bones one for each group, where the first of two as near is taken
 * @param world the matrix that takes the geometry's points to where they are in the scene
 * @return how many points there were, or why they could not be put there
 **/
std::expected<std::size_t, v3d::type::Failure> assign(v3d::brep::BRep* geometry, const std::vector<v3d::brep::Index>& groups,
    const std::vector<Bones>& bones, const glm::mat4& world) {
    const auto* const weights = geometry->attributes().values<Influences>(v3d::brep::Attributes::WEIGHTS);
    const auto follows = [&groups](const Influence& each) { return std::ranges::find(groups, each.group) != groups.end(); };
    std::vector<std::vector<v3d::brep::Index>> given(groups.size());
    std::size_t count = 0;
    for (v3d::brep::Index id = 0; id < geometry->vertexCount(); id++) {
        if (weights != nullptr && std::ranges::any_of((*weights)[id], follows)) {
            continue;
        }
        const glm::vec3 point(world * glm::vec4(geometry->vertex(id)->point(), 1.0F));
        std::size_t nearest = 0;
        float least = std::numeric_limits<float>::infinity();
        for (std::size_t each = 0; each < bones.size(); each++) {
            if (const float far = bones[each].distance(point); far < least) {
                nearest = each;
                least = far;
            }
        }
        given[nearest].push_back(id);
        count++;
    }
    for (std::size_t each = 0; each < given.size(); each++) {
        if (given[each].empty()) {
            continue;
        }
        if (const auto set = v3d::brep::weight::set(*geometry, given[each], groups[each], 1.0F, {}); !set) {
            return std::unexpected(set.error());
        }
    }
    return count;
}

};  // namespace

/**
 **/
Change::Change(const Subject& subject, const std::string& name) :
    scene_(subject.scene),
    deformer_(subject.deformer),
    name_(name),
    held_({ .mesh = subject.mesh, .before = subject.mesh->deformers(), .after = subject.mesh->deformers() }) {
}

/**
 **/
Change::Made Change::begun(const Subject& subject, const std::string& name, bool adds) {
    if (!subject.scene || !subject.mesh || subject.scene->mesh(subject.mesh->id()) != subject.mesh) {
        return v3d::type::fail(name + ": a mesh of the scene is given");
    }
    const scene::deform::Stack& stack = subject.mesh->deformers();
    boost::shared_ptr<Change> made(new Change(subject, name));
    if (subject.deformer.empty()) {
        const auto skins = [](const scene::deform::Deformer& each) { return each.kind->binds(); };
        const auto count = std::ranges::count_if(stack.deformers(), skins);
        if (count == 0 && adds) {
            made->addSkin();
            return made;
        }
        if (count != 1) {
            return v3d::type::fail(name + ": " + subject.mesh->name() + (count == 0 ? " has no skin" : " has several skins, so name one"));
        }
        made->deformer_ = std::ranges::find_if(stack.deformers(), skins)->name;
        return made;
    }
    const scene::deform::Deformer* const named = stack.named(subject.deformer);
    if (named == nullptr) {
        return v3d::type::fail(name + ": " + subject.mesh->name() + " has no deformer called " + subject.deformer);
    }
    if (!named->kind->binds()) {
        return v3d::type::fail(name + ": " + subject.deformer + " is not a skin");
    }
    return made;
}

/**
 **/
const scene::deform::Deformer& Change::skin() const {
    return *held_.after.named(deformer_);
}

/**
 **/
void Change::follow(const Skinning& skinning, const std::string& said) {
    held_.after.follow(skin().id, skinning);
    said_ = said;
}

/**
 **/
void Change::addSkin() {
    std::unordered_set<std::string> taken;
    for (const scene::deform::Deformer& each : held_.before.deformers()) {
        taken.insert(each.name);
    }
    deformer_ = scene::Scene::unused("Skin", taken);
    held_.after.add({ .id = scene_->nextDocumentId(), .name = deformer_, .kind = scene_->kinds().named("skin") });
}

/**
 **/
Change::Made Change::bind(const Subject& subject, const Joints& joints) {
    const std::string name = "bind skin";
    if (joints.empty()) {
        return v3d::type::fail(name + ": joints to follow are named or selected, and there were none");
    }
    Made made = begun(subject, name, true);
    if (!made) {
        return made;
    }
    Change& change = **made;
    const scene::item::Mesh& mesh = *subject.mesh;
    const std::expected<Skinning, v3d::type::Failure> skinning = bound(*subject.scene, mesh, change.skin().skinning, joints);
    if (!skinning) {
        return v3d::type::fail(name + ": " + skinning.error().reason);
    }

    const scene::evaluation::Evaluation evaluation = subject.scene->evaluate();
    std::vector<Bones> bones;
    std::unordered_set<std::int64_t> followed;
    for (const Skinning::Bind& bind : skinning->binds) {
        followed.insert(bind.joint);
        const auto joint = std::ranges::find_if(joints, [&bind](const auto& each) { return each->documentId() == bind.joint; });
        bones.emplace_back(*subject.scene, evaluation, **joint);
    }
    std::string said = "bound " + mesh.name() + " to " + document::counted(followed.size(), "joint", "joints");
    const weight::Change::Made weights = weight::Change::make({ .scene = subject.scene, .mesh = subject.mesh }, name, [&](v3d::brep::BRep* geometry) -> Said {
        return grouped(geometry, *skinning).and_then([&](const std::vector<v3d::brep::Index>& groups) {
            return assign(geometry, groups, bones, evaluation.placed(mesh.id()).world);
        }).transform([&said](std::size_t count) {
            said += count == 0 ? "" : ", and gave " + document::counted(count, "vertex", "vertices") + " to the nearest";
            return said;
        });
    });
    if (!weights) {
        return std::unexpected(weights.error());
    }
    if (!(*weights)->empty()) {
        change.weights_ = *weights;
    }
    // a skin that was added takes the id it was given
    subject.scene->nextDocumentId(std::max(subject.scene->nextDocumentId(), change.skin().id + 1));
    change.follow(*skinning, said);
    if (change.empty()) {
        change.said_ = name + ": " + mesh.name() + " is bound to them there already";
    }
    return made;
}

/**
 **/
Change::Made Change::unbind(const Subject& subject) {
    return begun(subject, "unbind skin", false).transform([&subject](const boost::shared_ptr<Change>& made) {
        const Skinning& held = made->skin().skinning;
        const std::string whose = made->deformer_ + " of " + subject.mesh->name();
        made->follow({ .method = held.method }, held.binds.empty() ? "unbind skin: " + whose + " follows no joint already" : "unbound " + whose);
        return made;
    });
}

/**
 **/
Change::Made Change::map(const Subject& subject, const std::string& group, const boost::shared_ptr<scene::item::Joint>& joint) {
    const std::string name = "map skin group";
    return begun(subject, name, false).and_then([&](const boost::shared_ptr<Change>& made) -> Made {
        if (const auto place = weight::Change::placeOf(*subject.mesh, group); !place) {
            return v3d::type::fail(name + ": " + place.error().reason);
        }
        if (joint && subject.scene->item(joint->id()) != joint) {
            return v3d::type::fail(name + ": " + joint->name() + " is not a joint of the scene");
        }
        Skinning skinning = made->skin().skinning;
        const auto held = std::ranges::find(skinning.binds, group, &Skinning::Bind::group);
        const std::int64_t follows = held == skinning.binds.end() ? 0 : held->joint;
        const std::string what = "the weight group " + group + " of " + subject.mesh->name();
        if (follows == (joint ? joint->documentId() : 0)) {
            made->said_ = name + ": " + what + " follows " + (joint ? joint->name() : "no joint") + " already";
            return made;
        }
        if (!joint) {
            skinning.binds.erase(held);
            made->follow(skinning, what + " follows no joint");
            return made;
        }
        const auto same = std::ranges::find(skinning.binds, joint->documentId(), &Skinning::Bind::joint);
        const std::expected<glm::mat4, v3d::type::Failure> matrix = same == skinning.binds.end() ?
            standing(subject.scene->evaluate(), *subject.mesh, *joint) : same->matrix;
        if (!matrix) {
            return v3d::type::fail(name + ": " + matrix.error().reason);
        }
        const Skinning::Bind bind{ .group = group, .joint = joint->documentId(), .matrix = *matrix };
        if (held == skinning.binds.end()) {
            skinning.binds.push_back(bind);
        } else {
            *held = bind;
        }
        made->follow(skinning, what + " follows " + joint->name());
        return made;
    });
}

/**
 **/
Change::Made Change::blend(const Subject& subject, Skinning::Method method) {
    return begun(subject, "set skin method", false).transform([&](const boost::shared_ptr<Change>& made) {
        Skinning skinning = made->skin().skinning;
        const std::string named(scene::deform::name(method));
        const std::string whose = made->deformer_ + " of " + subject.mesh->name();
        const bool same = skinning.method == method;
        skinning.method = method;
        made->follow(skinning, same ? "set skin method: " + whose + " is " + named + " already" : "set the method of " + whose + " to " + named);
        return made;
    });
}

/**
 **/
void Change::undo() {
    give(scene_.get(), *held_.mesh, held_.before);
    if (weights_) {
        weights_->undo();
    }
}

/**
 **/
void Change::redo() {
    if (weights_) {
        weights_->redo();
    }
    give(scene_.get(), *held_.mesh, held_.after);
}

/**
 **/
std::string Change::name() const {
    return name_;
}

/**
 **/
bool Change::empty() const {
    return held_.before == held_.after && !weights_;
}

/**
 **/
const std::string& Change::said() const noexcept {
    return said_;
}

};  // namespace v3d::editor::command::skin
