/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Scene.h"

#include <api/animation/Curve.h>
#include <api/brep/BRep.h>
#include <api/material/Id.h>
#include <api/material/Material.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/constraint/List.h>
#include <vertical3d/src/scene/deform/Blend.h>
#include <vertical3d/src/scene/deform/Kinds.h>
#include <vertical3d/src/scene/deform/Lattice.h>
#include <vertical3d/src/scene/deform/Skin.h>
#include <vertical3d/src/scene/deform/Stack.h>
#include <vertical3d/src/scene/deform/wrap/Wrap.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/evaluation/Placed.h>
#include <vertical3d/src/scene/image/File.h>
#include <vertical3d/src/scene/image/Part.h>
#include <vertical3d/src/scene/item/Camera.h>
#include <vertical3d/src/scene/item/Components.h>
#include <vertical3d/src/scene/item/Curve.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/Placement.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/Group.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Joint.h>
#include <vertical3d/src/scene/item/lattice/Lattice.h>
#include <vertical3d/src/scene/item/Light.h>
#include <vertical3d/src/scene/item/Mesh.h>

#include "Figures.h"
#include "Properties.h"
#include "RenderSettings.h"
#include "RigNames.h"
#include "Timeline.h"
#include "Units.h"
#include "Visitor.h"

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <iterator>
#include <map>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <glm/ext/quaternion_float.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::scene {

/**
 **/
void Scene::walk(const Walk& walk, const boost::shared_ptr<item::Item>& item) {
    const item::Item::Shown& shown = item->shown();
    if ((walk.showing == Showing::Views && !shown.views) || (walk.showing == Showing::Renders && !shown.renders) ||
        walk.leftOut.contains(item->documentId())) {
        return;
    }
    Visitor* visitor = walk.visitor;
    const evaluation::Evaluation& evaluation = walk.evaluation;
    const evaluation::Placed placed = evaluation.placed(item->id());
    switch (item->kind()) {
        case item::Item::Kind::Mesh:
            visitor->visit(boost::static_pointer_cast<item::Mesh>(item), placed, evaluation.shape(static_cast<const item::Mesh&>(*item)));
            break;
        case item::Item::Kind::Camera:
            visitor->visit(boost::static_pointer_cast<item::Camera>(item), placed, evaluation.pose(*item).lens);
            break;
        case item::Item::Kind::Light:
            visitor->visit(boost::static_pointer_cast<item::Light>(item), placed, evaluation.pose(*item).emission);
            break;
        case item::Item::Kind::Group:
            visitor->visit(boost::static_pointer_cast<item::Group>(item), placed);
            break;
        case item::Item::Kind::Curve:
            visitor->visit(boost::static_pointer_cast<item::Curve>(item), placed);
            break;
        case item::Item::Kind::Joint:
            visitor->visit(boost::static_pointer_cast<item::Joint>(item), placed);
            break;
        case item::Item::Kind::Joint2D:
            visitor->visit(boost::static_pointer_cast<item::flat::Joint>(item), placed);
            break;
        case item::Item::Kind::Figure:
            visitor->visit(boost::static_pointer_cast<item::flat::Figure>(item), placed);
            break;
        case item::Item::Kind::Lattice: {
            const Pose pose = evaluation.pose(*item);
            visitor->visit(boost::static_pointer_cast<item::lattice::Lattice>(item), placed, *pose.cage);
            break;
        }
    }
    const auto beneath = walk.tree.find(item->documentId());
    if (beneath != walk.tree.end()) {
        for (const boost::shared_ptr<item::Item>& child : beneath->second) {
            Scene::walk(walk, child);
        }
    }
    visitor->leave(item);
}

/**
 **/
Scene::Scene() {
    kinds_.add(boost::make_shared<deform::Skin>());
    kinds_.add(boost::make_shared<deform::Blend>());
    kinds_.add(boost::make_shared<deform::Lattice>());
    kinds_.add(boost::make_shared<deform::wrap::Wrap>());
    revise();
}

/**
 **/
void Scene::revise() noexcept {
    static std::atomic<std::uint64_t> counted{ 0 };  // process-wide: a run-unique count, so no two scenes share a revision
    changes_ = ++counted;
}

/**
 **/
Scene::Revision Scene::revision() const noexcept {
    Revision revision{ .scene = changes_ };
    for (const boost::shared_ptr<item::Item>& each : items_) {
        revision.items += each->revision();
    }
    return revision;
}

/**
 **/
unsigned int Scene::add(const boost::shared_ptr<item::Item>& item) {
    return add(item, items_.size());
}

/**
 **/
unsigned int Scene::add(const boost::shared_ptr<item::Item>& item, std::size_t place) {
    if (!item || ids_.contains(item->id())) {
        return item ? item->id() : 0;
    }
    if (item->documentId() == 0) {
        item->documentId(nextDocumentId_++);
    }
    const boost::shared_ptr<item::flat::Figure> figure = as<item::flat::Figure>(item);
    if (figure && figure->setup().skins.front().id == 0) {
        item::flat::Setup given = figure->setup();
        given.skins.front().id = nextDocumentId_++;
        put(figure.get(), given);
    }
    const std::string name = available(item->name(), *item);
    if (name != item->name()) {
        item->name(name);
    }
    items_.insert(items_.begin() + static_cast<std::ptrdiff_t>(std::min(place, items_.size())), item);
    ids_[item->id()] = item;
    documents_[item->documentId()] = item;
    settle(*item);
    evaluator_.add(*item);
    revise();
    return item->id();
}

/**
 **/
bool Scene::remove(unsigned int id) {
    const boost::shared_ptr<item::Item> top = item(id);
    if (!top) {
        return false;
    }
    // every link has both ends in the scene, so the items beneath are found by following the
    // links down from the top one
    std::unordered_set<std::int64_t> gone{ top->documentId() };
    std::vector<std::int64_t> open{ top->documentId() };
    while (!open.empty()) {
        const std::int64_t above = open.back();
        open.pop_back();
        for (const auto& [child, parent] : parents_) {
            if (parent == above && gone.insert(child).second) {
                open.push_back(child);
            }
        }
    }
    // a slot goes with its joint, unless the figure that holds it goes too
    if (const boost::shared_ptr<item::flat::Figure> figure = figureWith(*this, top); figure && !gone.contains(figure->documentId())) {
        item::flat::Setup left = figure->setup();
        left.withoutJoints(std::set<std::int64_t>(gone.begin(), gone.end()));
        if (left != figure->setup()) {
            put(figure.get(), left);
        }
    }
    unconstrain(gone);
    for (const std::int64_t each : gone) {
        const auto found = documents_.find(each);
        if (found != documents_.end()) {
            components_.clear(found->second->id());
            evaluator_.remove(found->second->id());
            ids_.erase(found->second->id());
            documents_.erase(found);
        }
    }
    std::erase_if(items_, [&gone](const boost::shared_ptr<item::Item>& each) { return gone.contains(each->documentId()); });
    std::erase_if(parents_, [&gone](const auto& link) { return gone.contains(link.first); });
    std::erase_if(curves_, [&gone](const auto& owned) { return gone.contains(owned.first); });
    std::erase_if(settled_, [&gone](const auto& held) { return gone.contains(held.first); });
    revise();
    return true;
}

/**
 **/
bool Scene::parent(unsigned int child, unsigned int parent) {
    const boost::shared_ptr<item::Item> below = item(child);
    if (!below) {
        return false;
    }
    const boost::shared_ptr<item::Item> above = item(parent);
    if ((parent != 0 && !above) || !cutOff(*this, below, above).empty() || !parentable(child, parent) || !evaluator_.parent(child, parent)) {
        return false;
    }
    if (above) {
        parents_[below->documentId()] = above->documentId();
    } else {
        parents_.erase(below->documentId());
    }
    revise();
    return true;
}

/**
 **/
boost::shared_ptr<item::Item> Scene::parent(unsigned int child) const {
    const boost::shared_ptr<item::Item> below = item(child);
    if (!below) {
        return boost::shared_ptr<item::Item>();
    }
    const auto link = parents_.find(below->documentId());
    if (link == parents_.end()) {
        return boost::shared_ptr<item::Item>();
    }
    return document(link->second);
}

/**
 **/
Items Scene::children(unsigned int id) const {
    std::int64_t above = 0;
    if (id != 0) {
        const boost::shared_ptr<item::Item> found = item(id);
        if (!found) {
            return Items();
        }
        above = found->documentId();
    }
    Items beneath;
    for (const boost::shared_ptr<item::Item>& each : items_) {
        const auto link = parents_.find(each->documentId());
        if ((link == parents_.end() ? 0 : link->second) == above) {
            beneath.push_back(each);
        }
    }
    return beneath;
}

/**
 **/
Items Scene::ancestors(unsigned int id) const {
    Items above;
    for (boost::shared_ptr<item::Item> at = parent(id); at; at = parent(at->id())) {
        above.push_back(at);
    }
    return above;
}

/**
 **/
Items Scene::uppermost(const Items& items) const {
    Items top;
    for (const boost::shared_ptr<item::Item>& each : items) {
        if (!each) {
            continue;
        }
        const Items over = ancestors(each->id());
        const bool under = std::any_of(over.begin(), over.end(),
            [&items](const boost::shared_ptr<item::Item>& above) { return std::find(items.begin(), items.end(), above) != items.end(); });
        if (!under) {
            top.push_back(each);
        }
    }
    return top;
}

/**
 **/
Curves Scene::curves(unsigned int id) const {
    const boost::shared_ptr<item::Item> found = item(id);
    if (!found) {
        return Curves();
    }
    const auto owned = curves_.find(found->documentId());
    return owned == curves_.end() ? Curves() : owned->second;
}

/**
 **/
bool Scene::curve(unsigned int id, const std::string& path, const v3d::animation::Curve& curve) {
    const boost::shared_ptr<item::Item> found = item(id);
    if (!found || !declares(*found, path)) {
        return false;
    }
    Curves& owned = curves_[found->documentId()];
    if (curve.empty()) {
        owned.erase(path);
    } else {
        owned[path] = curve;
    }
    evaluator_.curves(id, owned);
    if (owned.empty()) {
        curves_.erase(found->documentId());
    }
    revise();
    return true;
}

/**
 **/
bool Scene::order(unsigned int id, item::Item::Order order, const glm::quat& rotation) {
    const boost::shared_ptr<item::Item> found = item(id);
    if (!found || found->kind() == item::Item::Kind::Joint2D) {
        return false;
    }
    const bool pending = edited(*found).contains("rotation.x");
    found->order(order);
    found->rotation(rotation);
    // the angles settled are read in the item's order, so they are read again in the new one
    const auto settled = settled_.find(found->documentId());
    if (!pending && settled != settled_.end()) {
        const std::map<std::string, float> now = values(*found, glm::vec3(0.0F));
        for (const char* path : { "rotation.x", "rotation.y", "rotation.z" }) {
            settled->second[path] = now.at(path);
        }
    }
    return true;
}

/**
 **/
std::optional<Scene::Resting> Scene::resting(unsigned int id) const {
    const boost::shared_ptr<item::Item> found = item(id);
    if (!found) {
        return std::nullopt;
    }
    const Pose held = pose(*found);
    if (!held.rest && !held.flat) {
        return std::nullopt;
    }
    return Resting{ .rest = held.rest.value_or(v3d::type::Transform()), .placement = held.placement, .flat = held.flat,
        .settled = settled_.at(found->documentId()) };
}

/**
 **/
bool Scene::rest(unsigned int id, const Resting& resting) {
    const boost::shared_ptr<item::Item> found = item(id);
    if (const boost::shared_ptr<item::Joint> joint = item::as<item::Joint>(found)) {
        if (!item::Joint::valid(resting.rest)) {
            return false;
        }
        joint->rest(resting.rest);
        joint->placement(resting.placement);
    } else if (const boost::shared_ptr<item::flat::Joint> flat = item::as<item::flat::Joint>(found)) {
        if (!resting.flat || !item::flat::valid(resting.flat->rest)) {
            return false;
        }
        flat->pose(*resting.flat);
    } else {
        return false;
    }
    settled_[found->documentId()] = resting.settled ? *resting.settled : values(*found, glm::vec3(0.0F));
    return true;
}

/**
 **/
bool Scene::deformers(unsigned int id, const deform::Stack& deformers) {
    if (!bendable(id, deformers)) {
        return false;
    }
    const boost::shared_ptr<item::Mesh> found = mesh(id);
    found->deformers(deformers);
    std::map<std::string, float>& settled = settled_[found->documentId()];
    for (const auto& [path, number] : deformers.numbers()) {
        settled.try_emplace(path, number);
    }
    const auto owned = curves_.find(found->documentId());
    if (owned != curves_.end()) {
        std::erase_if(owned->second, [&found](const auto& driven) { return !declares(*found, driven.first); });
        evaluator_.curves(id, owned->second);
        if (owned->second.empty()) {
            curves_.erase(owned);
        }
    }
    // the evaluator has them now, so the next item's are checked against them
    evaluator_.update(*found, edited(*found));
    revise();
    return true;
}

/**
 **/
std::expected<void, v3d::type::Failure> Scene::bendable(unsigned int id, const deform::Stack& deformers) const {
    const boost::shared_ptr<item::Mesh> found = mesh(id);
    if (!found) {
        return v3d::type::fail("the scene has no mesh of that id");
    }
    const std::vector<unsigned int> cycle = evaluator_.cycle(id, deformers);
    if (cycle.empty()) {
        return {};
    }
    std::string reason = "the shape of " + found->name() + " would be made from itself";
    for (std::size_t each = 1; each < cycle.size(); each++) {
        reason += (each == 1 ? ", through " : " and ") + item(cycle[each])->name();
    }
    return v3d::type::fail(reason);
}

/**
 **/
Scene::Imaged Scene::hold(const image::File& file) {
    boost::shared_ptr<image::File> held = boost::make_shared<image::File>(file);
    std::int64_t next = nextDocumentId_;
    for (image::Part& part : held->parts) {
        if (part.id == 0) {
            part.id = next++;
        }
        const boost::shared_ptr<const image::File> other = imageOf(part.id);
        if ((other && other->id != file.id) || part.id >= next) {
            return v3d::type::fail("its part '" + part.name + "' has another's id, or one the document has not given");
        }
    }
    if (auto checked = held->check(); !checked) {
        return std::unexpected(std::move(checked.error()));
    }
    if (held->id.nil()) {
        held->id = v3d::material::Id::make();
    }
    std::erase_if(images_, [&held](const boost::shared_ptr<const image::File>& each) { return each->id == held->id; });
    std::unordered_set<std::string> taken;
    for (const boost::shared_ptr<const image::File>& other : images_) {
        taken.insert(other->name);
    }
    held->name = unused(held->name.empty() ? "Image" : held->name, taken);
    images_.insert(std::ranges::find_if(images_, [&held](const boost::shared_ptr<const image::File>& each) { return each->name > held->name; }), held);
    for (const image::Part& part : held->parts) {
        if (part.layer) {
            layersNamed_.insert(part.layer->image);
        }
    }
    nextDocumentId_ = next;
    revise();
    return held;
}

/**
 **/
const deform::Kinds& Scene::kinds() const noexcept {
    return kinds_;
}

/**
 **/
deform::Kinds& Scene::kinds() noexcept {
    return kinds_;
}

/**
 **/
std::vector<float> Scene::keyedFrames(const Items& items) const {
    std::vector<float> frames;
    for (const boost::shared_ptr<item::Item>& each : items) {
        if (!each || item(each->id()) != each) {
            continue;
        }
        const auto owned = curves_.find(each->documentId());
        if (owned == curves_.end()) {
            continue;
        }
        for (const auto& [path, curve] : owned->second) {
            for (const v3d::animation::Curve::Key& key : curve.keys()) {
                frames.push_back(key.frame);
            }
        }
    }
    std::sort(frames.begin(), frames.end());
    frames.erase(std::unique(frames.begin(), frames.end(),
        [](float first, float second) { return second - first <= v3d::animation::Curve::SAME_FRAME; }), frames.end());
    return frames;
}

/**
 **/
void Scene::frame(int frame) {
    timeline_.frame = frame;
    for (const boost::shared_ptr<item::Item>& each : items_) {
        settle(*each);
    }
    revise();
}

/**
 **/
const Timeline& Scene::timeline() const noexcept {
    return timeline_;
}

/**
 **/
void Scene::timeline(const Timeline& timeline) noexcept {
    timeline_ = timeline;
    revise();
}

/**
 **/
v3d::animation::Curve::Interpolation Scene::keying() const noexcept {
    return keying_;
}

/**
 **/
void Scene::keying(v3d::animation::Curve::Interpolation interpolation) noexcept {
    keying_ = interpolation;
}

/**
 **/
const RenderSettings& Scene::renderSettings() const noexcept {
    return renderSettings_;
}

/**
 **/
void Scene::renderSettings(const RenderSettings& settings) noexcept {
    renderSettings_ = settings;
    revise();
}

/**
 **/
Length Scene::length() const noexcept {
    return length_;
}

/**
 **/
void Scene::length(Length unit) noexcept {
    length_ = unit;
    revise();
}

/**
 **/
evaluation::Evaluation Scene::evaluate() const {
    return evaluated(static_cast<float>(timeline_.frame), true);
}

/**
 **/
evaluation::Evaluation Scene::evaluate(float frame) const {
    return evaluated(frame, false);
}

/**
 **/
evaluation::Evaluation Scene::evaluated(float frame, bool pending) const {
    const Revision now = revision();
    if (!evaluated_ || evaluated_->revision != now || evaluated_->frame != frame || evaluated_->pending != pending) {
        tell(now);
        const evaluation::Evaluator::Edits edits = pending ? evaluation::Evaluator::Edits::Shown : evaluation::Evaluator::Edits::LeftOut;
        evaluated_ = Evaluated{ .revision = now, .frame = frame, .pending = pending, .evaluation = evaluator_.evaluate(frame, edits) };
    }
    return evaluated_->evaluation;
}

/**
 **/
void Scene::ahead() const {
    tell(revision());
    evaluator_.ahead(timeline_);
}

/**
 **/
std::vector<float> Scene::keptFrames() const {
    tell(revision());
    evaluator_.collect();
    return evaluator_.frames();
}

/**
 **/
void Scene::tell(const Revision& now) const {
    if (told_ == now) {
        return;
    }
    for (const boost::shared_ptr<item::Item>& each : items_) {
        evaluator_.update(*each, curves_.contains(each->documentId()) ? edited(*each) : std::set<std::string>());
    }
    told_ = now;
}

/**
 **/
boost::shared_ptr<item::Item> Scene::item(unsigned int id) const {
    const auto found = ids_.find(id);
    return found == ids_.end() ? boost::shared_ptr<item::Item>() : found->second;
}

/**
 **/
boost::shared_ptr<item::Item> Scene::named(const std::string& name) const {
    const auto found = std::find_if(items_.begin(), items_.end(),
        [&name](const boost::shared_ptr<item::Item>& item) { return item->name() == name; });
    return found == items_.end() ? boost::shared_ptr<item::Item>() : *found;
}

/**
 **/
std::string Scene::available(const std::string& wanted, const item::Item& item) const {
    std::unordered_set<std::string> taken;
    for (const boost::shared_ptr<item::Item>& other : items_) {
        if (other.get() != &item) {
            taken.insert(other->name());
        }
    }
    const boost::shared_ptr<item::flat::Joint> joint = item::as<item::flat::Joint>(this->item(item.id()));
    if (joint && joint->givenName().empty()) {
        for (const boost::shared_ptr<item::flat::Joint>& other : figureOf(*this, joint)) {
            if (other != joint) {
                taken.insert(other->rigName());
            }
        }
    }
    return unused(wanted.empty() ? item::name(item.kind()) : wanted, taken);
}

/**
 **/
std::string Scene::available(const std::string& wanted, const v3d::material::Id& id) const {
    std::unordered_set<std::string> taken;
    for (const boost::shared_ptr<const v3d::material::Material>& other : materials_) {
        if (other->id != id) {
            taken.insert(other->name);
        }
    }
    return unused(wanted.empty() ? "Material" : wanted, taken);
}

/**
 **/
std::string Scene::unused(const std::string& wanted, const std::unordered_set<std::string>& taken) {
    if (!taken.contains(wanted)) {
        return wanted;
    }
    std::string stem = wanted;
    const std::size_t dot = wanted.rfind('.');
    if (dot != std::string::npos && wanted.size() - dot > 3 &&
        std::all_of(wanted.begin() + static_cast<std::ptrdiff_t>(dot) + 1, wanted.end(), [](char letter) { return letter >= '0' && letter <= '9'; })) {
        stem = wanted.substr(0, dot);
    }
    for (std::size_t number = 1;; ++number) {
        std::string digits = std::to_string(number);
        if (digits.size() < 3) {
            digits.insert(0, 3 - digits.size(), '0');
        }
        std::string candidate = stem;
        candidate += '.';
        candidate += digits;
        if (!taken.contains(candidate)) {
            return candidate;
        }
    }
}

/**
 **/
const Materials& Scene::materials() const noexcept {
    return materials_;
}

/**
 **/
boost::shared_ptr<const v3d::material::Material> Scene::material(const v3d::material::Id& id) const {
    const auto found = std::ranges::find_if(materials_, [&id](const boost::shared_ptr<const v3d::material::Material>& each) { return each->id == id; });
    return found == materials_.end() ? boost::shared_ptr<const v3d::material::Material>() : *found;
}

/**
 **/
boost::shared_ptr<const v3d::material::Material> Scene::materialNamed(const std::string& name) const {
    const auto found = std::ranges::find_if(materials_, [&name](const boost::shared_ptr<const v3d::material::Material>& each) { return each->name == name; });
    return found == materials_.end() ? boost::shared_ptr<const v3d::material::Material>() : *found;
}

/**
 **/
boost::shared_ptr<const v3d::material::Material> Scene::add(const v3d::material::Material& material) {
    if (this->material(material.id)) {
        return boost::shared_ptr<const v3d::material::Material>();
    }
    return hold(boost::make_shared<v3d::material::Material>(material));
}

/**
 **/
boost::shared_ptr<const v3d::material::Material> Scene::replace(const v3d::material::Material& material) {
    // the material given may be the one the scene holds, which the removal can free
    const boost::shared_ptr<v3d::material::Material> held = boost::make_shared<v3d::material::Material>(material);
    if (!take(held->id)) {
        return boost::shared_ptr<const v3d::material::Material>();
    }
    return hold(held);
}

/**
 **/
bool Scene::remove(const v3d::material::Id& id) {
    // the id given may be the held material's own, which the removal can free
    const v3d::material::Id gone = id;
    if (!take(gone)) {
        return false;
    }
    for (const Worn& each : wearing(gone)) {
        item::Mesh::Mapping left = each.mesh->materials();
        left.erase(each.slot);
        each.mesh->materials(left);
    }
    return true;
}

/**
 **/
std::vector<Scene::Worn> Scene::wearing(const v3d::material::Id& id) const {
    std::vector<Worn> found;
    for (const boost::shared_ptr<item::Item>& each : items_) {
        const boost::shared_ptr<item::Mesh> mesh = as<item::Mesh>(each);
        if (!mesh) {
            continue;
        }
        for (const auto& [slot, material] : mesh->materials()) {
            if (material == id) {
                found.push_back({ .mesh = mesh, .slot = slot });
            }
        }
    }
    return found;
}

/**
 **/
bool Scene::take(const v3d::material::Id& id) {
    const auto matches = [&id](const boost::shared_ptr<const v3d::material::Material>& each) { return each->id == id; };
    if (std::erase_if(materials_, matches) == 0) {
        return false;
    }
    revise();
    return true;
}

/**
 **/
boost::shared_ptr<const v3d::material::Material> Scene::hold(const boost::shared_ptr<v3d::material::Material>& held) {
    if (held->id.nil()) {
        held->id = v3d::material::Id::make();
    }
    held->name = available(held->name, held->id);
    const auto place = std::ranges::find_if(materials_,
        [&held](const boost::shared_ptr<const v3d::material::Material>& each) { return each->name > held->name; });
    materials_.insert(place, held);
    revise();
    return held;
}

/**
 **/
boost::shared_ptr<item::Mesh> Scene::mesh(unsigned int id) const {
    return as<item::Mesh>(item(id));
}

/**
 **/
Meshes Scene::sharing(const v3d::brep::BRep* geometry) const {
    Meshes found;
    for (const boost::shared_ptr<item::Item>& each : items_) {
        const boost::shared_ptr<item::Mesh> mesh = as<item::Mesh>(each);
        if (mesh && mesh->geometry().get() == geometry) {
            found.push_back(mesh);
        }
    }
    return found;
}

/**
 **/
Items Scene::selection() const {
    Items selected;
    std::copy_if(items_.begin(), items_.end(), std::back_inserter(selected),
        [](const boost::shared_ptr<item::Item>& item) { return item->selected(); });
    return selected;
}

/**
 **/
std::size_t Scene::count() const noexcept {
    return items_.size();
}

/**
 **/
void Scene::clear() noexcept {
    items_.clear();
    ids_.clear();
    documents_.clear();
    parents_.clear();
    curves_.clear();
    constraints_ = constraint::List();
    settled_.clear();
    components_.clear();
    evaluator_.clear();
    materials_.clear();
    images_.clear();
    layersNamed_.clear();
    timeline_ = Timeline();
    renderSettings_ = RenderSettings();
    nextDocumentId_ = 1;
    told_.reset();
    evaluated_.reset();
    revise();
}

/**
 **/
std::int64_t Scene::nextDocumentId() const noexcept {
    return nextDocumentId_;
}

/**
 **/
void Scene::nextDocumentId(std::int64_t id) noexcept {
    nextDocumentId_ = id;
    revise();
}

/**
 **/
const Items& Scene::items() const noexcept {
    return items_;
}

/**
 **/
item::Item::Shown Scene::shown(unsigned int id) const {
    const boost::shared_ptr<item::Item> found = item(id);
    if (!found) {
        return { .views = false, .renders = false };
    }
    item::Item::Shown shown = found->shown();
    // the document ids of the item and of what is above it, as far as the loop has come
    std::set<std::int64_t> path{ found->documentId() };
    for (const boost::shared_ptr<item::Item>& above : ancestors(id)) {
        shown.views = shown.views && above->shown().views;
        shown.renders = shown.renders && above->shown().renders;
        path.insert(above->documentId());
        if (const boost::shared_ptr<item::flat::Figure> figure = as<item::flat::Figure>(above)) {
            const std::set<std::int64_t> leftOut = figure->setup().leftOut();
            const bool beneath = std::ranges::any_of(leftOut, [&path](std::int64_t joint) { return path.contains(joint); });
            if (beneath) {
                return { .views = false, .renders = false };
            }
        }
    }
    return shown;
}

/**
 **/
void Scene::accept(Visitor* visitor, Showing showing) const {
    accept(visitor, evaluate(), showing);
}

/**
 **/
void Scene::accept(Visitor* visitor, const evaluation::Evaluation& evaluation, Showing showing) const {
    if (visitor == nullptr) {
        return;
    }
    Tree tree;
    for (const boost::shared_ptr<item::Item>& each : items_) {
        const auto link = parents_.find(each->documentId());
        tree[link == parents_.end() ? 0 : link->second].push_back(each);
    }
    const auto roots = tree.find(0);
    if (roots == tree.end()) {
        return;
    }
    Walk walking{ .visitor = visitor, .evaluation = evaluation, .tree = tree, .showing = showing, .leftOut = {} };
    for (const boost::shared_ptr<item::Item>& each : items_) {
        const boost::shared_ptr<item::flat::Figure> figure = as<item::flat::Figure>(each);
        if (figure && showing != Showing::Every) {
            walking.leftOut.merge(figure->setup().leftOut());
        }
    }
    for (const boost::shared_ptr<item::Item>& each : roots->second) {
        walk(walking, each);
    }
}

/**
 **/
boost::shared_ptr<item::Item> Scene::document(std::int64_t id) const {
    const auto found = documents_.find(id);
    return found == documents_.end() ? boost::shared_ptr<item::Item>() : found->second;
}

/**
 **/
std::set<std::string> Scene::edited(const item::Item& item) const {
    const auto settled = settled_.find(item.documentId());
    if (settled == settled_.end()) {
        return std::set<std::string>();
    }
    return changed(settled->second, values(item, glm::vec3(0.0F)));
}

/**
 **/
void Scene::settle(const item::Item& item) {
    settled_[item.documentId()] = values(item, glm::vec3(0.0F));
}

/**
 **/
void Scene::deselect() noexcept {
    for (const boost::shared_ptr<item::Item>& item : items_) {
        item->selected(false);
    }
    deselectComponents();
}

/**
 **/
void Scene::deselectComponents() noexcept {
    components_.clear();
}

/**
 **/
void Scene::deselectComponents(const v3d::brep::BRep* geometry) noexcept {
    for (const boost::shared_ptr<item::Item>& item : items_) {
        const boost::shared_ptr<item::Mesh> mesh = as<item::Mesh>(item);
        if (mesh && mesh->geometry().get() == geometry) {
            components_.clear(mesh->id());
        }
    }
}

/**
 **/
item::Components& Scene::components() noexcept {
    return components_;
}

/**
 **/
const item::Components& Scene::components() const noexcept {
    return components_;
}

};  // namespace v3d::editor::scene
