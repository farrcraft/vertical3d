/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Stay.h"

#include <api/type/Failure.h>
#include <vertical3d/src/command/figure/bone/Carry.h>
#include <vertical3d/src/command/figure/Held.h>
#include <vertical3d/src/command/figure/mesh/Seams.h>
#include <vertical3d/src/command/Placement.h>
#include <vertical3d/src/command/skin/Held.h>
#include <vertical3d/src/scene/deform/Skinning.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/evaluation/Placed.h>
#include <vertical3d/src/scene/Figures.h>
#include <vertical3d/src/scene/item/Bone.h>
#include <vertical3d/src/scene/item/flat/Binds.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Joint.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <cstdint>
#include <expected>
#include <map>
#include <optional>
#include <ranges>
#include <string>
#include <utility>
#include <vector>

#include "Walk.h"

#include <boost/shared_ptr.hpp>
#include <glm/mat3x3.hpp>
#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>

namespace v3d::editor::command::chain {

/**
 **/
Stay::Stay(const boost::shared_ptr<scene::Scene>& scene, const std::string& name) :
    scene_(scene),
    name_(name) {
}

/**
 **/
Stay::Made Stay::displace(const boost::shared_ptr<scene::Scene>& scene, const std::vector<Move>& moves, const std::string& name) {
    scene::Items items;
    for (const Move& each : moves) {
        items.push_back(each.item);
    }
    Walk walk(*scene, moves);
    for (const boost::shared_ptr<scene::item::Item>& top : scene->uppermost(items)) {
        if (const std::expected<void, v3d::type::Failure> walked = walk.from(top); !walked) {
            return v3d::type::fail(name + ": " + walked.error().reason);
        }
    }
    // the constructor is private, so boost::make_shared cannot reach it
    boost::shared_ptr<Stay> made(new Stay(scene, name));
    made->entries_ = walk.entries();
    if (const std::expected<void, v3d::type::Failure> followed = made->follow(walk.moved()); !followed) {
        return v3d::type::fail(name + ": " + followed.error().reason);
    }
    return made;
}

/**
 **/
Stay::Made Stay::hand(const boost::shared_ptr<scene::Scene>& scene, const Hand& hand, const std::string& name) {
    const scene::evaluation::Evaluation shown = scene->evaluate();
    boost::shared_ptr<Stay> made(new Stay(scene, name));
    const Walk::Moved moved{ .from = hand.from, .to = hand.to, .before = shown.placed(hand.from->id()), .after = shown.placed(hand.to->id()) };
    if (const std::expected<void, v3d::type::Failure> followed = made->follow({ moved }); !followed) {
        return v3d::type::fail(name + ": " + followed.error().reason);
    }
    return made;
}

/**
 **/
std::expected<void, v3d::type::Failure> Stay::follow(const std::vector<Walk::Moved>& moved) {
    std::map<std::int64_t, Walk::Moved> solid;
    std::vector<Walk::Moved> flat;
    for (const Walk::Moved& each : moved) {
        if (each.after.flat) {
            flat.push_back(each);
        } else if (Walk::whole(each.after.world)) {
            solid[each.from->documentId()] = each;
        } else {
            return v3d::type::fail("what follows " + each.from->name() + " cannot stay, since a joint is scaled to nothing");
        }
    }
    followSkins(solid);
    return followFigures(flat);
}

/**
 **/
void Stay::followSkins(const std::map<std::int64_t, Walk::Moved>& joints) {
    scene::Meshes meshes;
    for (const boost::shared_ptr<scene::item::Item>& item : scene_->items()) {
        if (const boost::shared_ptr<scene::item::Mesh> mesh = scene::item::as<scene::item::Mesh>(item)) {
            meshes.push_back(mesh);
        }
    }
    meshes_ = skin::edited(meshes, [&joints](scene::deform::Skinning* skinning) {
        const std::vector<scene::deform::Skinning::Bind> held = skinning->binds;
        for (scene::deform::Skinning::Bind& bind : skinning->binds) {
            const auto found = joints.find(bind.joint);
            if (found == joints.end()) {
                continue;
            }
            const Walk::Moved& each = found->second;
            bind.joint = each.to->documentId();
            bind.matrix = glm::mat4(glm::inverse(glm::dmat4(each.after.world)) * glm::dmat4(each.before.world) * glm::dmat4(bind.matrix));
            // the joint's own bind is the same place but for rounding when neither is posed
            const auto own = std::ranges::find(held, bind.joint, &scene::deform::Skinning::Bind::joint);
            if (own != held.end() && each.to != each.from && Walk::matching(own->matrix, bind.matrix)) {
                bind.matrix = own->matrix;
            }
        }
    });
}

/**
 **/
std::expected<void, v3d::type::Failure> Stay::followFigures(const std::vector<Walk::Moved>& joints) {
    std::map<boost::shared_ptr<scene::item::flat::Figure>, std::vector<figure::bone::Shift>> shifts;
    for (const Walk::Moved& each : joints) {
        const boost::shared_ptr<scene::item::flat::Figure> figure = scene::figureWith(*scene_, each.from);
        if (!figure || !each.before.flat || !each.after.flat) {
            continue;
        }
        const glm::mat3 by = scene::item::flat::undone(each.after.flat->joint) * each.before.flat->joint;
        if (!scene::item::flat::placing(by)) {
            return v3d::type::fail("what follows " + each.from->name() + " cannot stay, since a joint is scaled to nothing");
        }
        shifts[figure].push_back({ .from = each.from->documentId(), .to = each.to->documentId(), .by = by });
    }
    for (const auto& [figure, each] : shifts) {
        figure::Held held{ .figure = figure, .before = figure->setup(), .after = figure->setup() };
        const std::expected<bool, v3d::type::Failure> kept = figure::bone::carry(&held.after, each);
        if (!kept) {
            return std::unexpected(kept.error());
        }
        if (const auto welded = figure::mesh::applyWelds(held.before, &held.after); !welded) {
            return std::unexpected(welded.error());
        }
        exact_ = *kept && exact_;
        if (held.after != held.before) {
            figures_.push_back(held);
        }
    }
    return {};
}

/**
 **/
void Stay::give(scene::item::Item* item, const Stand& stand, const Walk::Shape& shape) {
    command::stand(item, stand);
    if (shape.axis) {
        static_cast<scene::item::Joint*>(item)->axis(*shape.axis);
    }
    if (shape.length) {
        static_cast<scene::item::Bone*>(item)->length(*shape.length);
    }
}

/**
 **/
void Stay::redo() {
    for (const Walk::Entry& each : entries_) {
        give(each.item.get(), each.after, each.becomes);
    }
    for (const skin::Held& each : meshes_) {
        skin::give(scene_.get(), *each.mesh, each.after);
    }
    for (const figure::Held& each : figures_) {
        figure::give(scene_.get(), *each.figure, each.after);
    }
}

/**
 **/
void Stay::undo() {
    for (const figure::Held& each : figures_) {
        figure::give(scene_.get(), *each.figure, each.before);
    }
    for (const skin::Held& each : meshes_) {
        skin::give(scene_.get(), *each.mesh, each.before);
    }
    for (const Walk::Entry& each : std::views::reverse(entries_)) {
        give(each.item.get(), each.before, each.was);
    }
}

/**
 **/
std::string Stay::name() const {
    return name_;
}

/**
 **/
bool Stay::empty() const noexcept {
    return entries_.empty() && meshes_.empty() && figures_.empty();
}

/**
 **/
bool Stay::exact() const noexcept {
    return exact_;
}

};  // namespace v3d::editor::command::chain
