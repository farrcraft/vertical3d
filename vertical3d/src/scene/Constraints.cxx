/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Scene.h"

#include <api/type/Failure.h>
#include <vertical3d/src/scene/constraint/Constraint.h>
#include <vertical3d/src/scene/constraint/List.h>
#include <vertical3d/src/scene/constraint/Numbers.h>
#include <vertical3d/src/scene/constraint/Rules.h>
#include <vertical3d/src/scene/item/Item.h>

#include <algorithm>
#include <cstdint>
#include <expected>
#include <map>
#include <string>
#include <unordered_set>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::scene {

/**
 **/
constraint::List Scene::constraints() const {
    constraint::List list = constraints_;
    for (const constraint::Constraint& each : constraints_.constraints()) {
        const item::Item::Numbers& held = document(each.items.front())->constraints();
        for (const auto& [setting, initial] : each.numbers) {
            const std::string path = constraint::List::path(each.id, setting);
            list.set(path, held.at(path).value);
        }
    }
    return list;
}

/**
 **/
std::expected<void, v3d::type::Failure> Scene::constraints(const constraint::List& list) {
    if (list == constraints()) {
        return {};
    }
    return constrainable(list).transform([this, &list]() { constrain(list); });
}

/**
 **/
std::expected<void, v3d::type::Failure> Scene::constrainable(const constraint::List& list) const {
    const auto parentOf = [this](std::int64_t id) {
        const auto link = parents_.find(id);
        return link == parents_.end() ? 0 : link->second;
    };
    return constraint::Rules([this](std::int64_t id) { return document(id); }, parentOf).check(list);
}

/**
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - which item, then what it is to go beneath
std::expected<void, v3d::type::Failure> Scene::parentable(unsigned int child, unsigned int parent) const {
    const boost::shared_ptr<item::Item> below = item(child);
    const boost::shared_ptr<item::Item> above = item(parent);
    if (!below || (parent != 0 && !above)) {
        return v3d::type::fail("the scene has no item of that id");
    }
    const Items over = ancestors(parent);
    if (below == above || std::ranges::find(over, below) != over.end()) {
        return v3d::type::fail(below->name() + " cannot go beneath itself");
    }
    if (constraints_.empty()) {
        return {};
    }
    const auto parentOf = [&](std::int64_t id) -> std::int64_t {
        if (id == below->documentId()) {
            return above ? above->documentId() : 0;
        }
        const auto link = parents_.find(id);
        return link == parents_.end() ? 0 : link->second;
    };
    return constraint::Rules([this](std::int64_t id) { return document(id); }, parentOf).check(constraints());
}

/**
 **/
void Scene::constrain(const constraint::List& list) {
    const std::map<std::int64_t, item::Item::Numbers> numbers = constraint::numbersOf(list);
    // a number that goes to another item takes its curve along, and the value no edit is pending on
    Curves driven;
    std::map<std::string, float> settled;
    for (const boost::shared_ptr<item::Item>& each : items_) {
        const Curves owned = curves(each->id());
        for (const auto& [path, number] : each->constraints()) {
            const std::map<std::string, float>& values = settled_[each->documentId()];
            const auto kept = values.find(path);
            settled[path] = kept == values.end() ? number.value : kept->second;
            if (const auto curve = owned.find(path); curve != owned.end()) {
                driven[path] = curve->second;
            }
        }
    }
    constraints_ = list;
    evaluator_.constrain(list);
    for (const boost::shared_ptr<item::Item>& each : items_) {
        const auto found = numbers.find(each->documentId());
        const item::Item::Numbers held = found == numbers.end() ? item::Item::Numbers() : found->second;
        if (held == each->constraints()) {
            continue;
        }
        each->constraints(held);
        Curves& owned = curves_[each->documentId()];
        std::erase_if(owned, [&held](const auto& curve) { return constraint::List::owns(curve.first) && !held.contains(curve.first); });
        for (const auto& [path, number] : held) {
            const auto before = settled.find(path);
            settled_[each->documentId()][path] = before == settled.end() ? number.value : before->second;
            if (driven.contains(path)) {
                owned[path] = driven.at(path);
            }
        }
        evaluator_.curves(each->id(), owned);
        if (owned.empty()) {
            curves_.erase(each->documentId());
        }
    }
    revise();
}

/**
 **/
void Scene::unconstrain(const std::unordered_set<std::int64_t>& gone) {
    constraint::List left = constraints();
    for (const constraint::Constraint& each : constraints_.constraints()) {
        const bool loses = std::ranges::any_of(each.items, [&gone](std::int64_t posed) { return gone.contains(posed); });
        if (loses) {
            left.remove(each.id);
        }
    }
    if (left.constraints().size() != constraints_.constraints().size()) {
        constrain(left);
    }
}

};  // namespace v3d::editor::scene
