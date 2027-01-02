/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Constraints.h"

#include <api/database/Binder.h>
#include <api/database/Columns.h>
#include <api/database/Database.h>
#include <api/database/Statement.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/constraint/Constraint.h>
#include <vertical3d/src/scene/constraint/Kind.h>
#include <vertical3d/src/scene/constraint/Kinds.h>
#include <vertical3d/src/scene/constraint/List.h>
#include <vertical3d/src/scene/constraint/Numbers.h>
#include <vertical3d/src/scene/constraint/Rules.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/store/internal/Loaded.h>
#include <vertical3d/src/store/Payload.h>
#include <vertical3d/src/store/Scene.h>

#include <algorithm>
#include <cstdint>
#include <expected>
#include <iterator>
#include <map>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include <boost/json.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::editor::store::internal {

namespace {

using scene::constraint::Constraint;
using scene::constraint::Kind;

/**
 * The first version of the tables that holds constraints.
 **/
constexpr std::int32_t CONSTRAINT_TABLE = 11;

/**
 * A constraint's numbers, from its payload, which has one for each of its kind's settings and no
 * other.
 **/
std::expected<Kind::Numbers, v3d::type::Failure> readNumbers(const Kind& kind, const boost::json::value& numbers) {
    if (!numbers.is_object()) {
        return v3d::type::fail("its numbers are not an object");
    }
    std::vector<std::string> names;
    std::ranges::transform(kind.settings(), std::back_inserter(names), &Kind::Setting::name);
    if (auto held = exactly(numbers.as_object(), names); !held) {
        return std::unexpected(std::move(held.error()));
    }
    Kind::Numbers read;
    for (const std::string& name : names) {
        if (!store::numbers(numbers.as_object().at(name), 1, &read[name])) {
            return v3d::type::fail("its " + name + " is not a finite number");
        }
    }
    return read;
}

/**
 * Fill a constraint's numbers, its items, its target and its pole from its payload.
 *
 * @param constraint with its kind
 * @param next the document's next id, which every id is below
 **/
std::expected<void, v3d::type::Failure> decode(const std::string& text, std::int64_t next, Constraint* constraint) {
    boost::system::error_code error;
    const boost::json::value parsed = boost::json::parse(text, error);
    if (error || !parsed.is_object()) {
        return v3d::type::fail("its payload is not an object");
    }
    const boost::json::object& payload = parsed.as_object();
    if (auto held = exactly(payload, { "numbers", "items", "target", "pole" }); !held) {
        return held;
    }
    const auto given = [next](const boost::json::value& value) { return value.is_int64() && value.as_int64() >= 0 && value.as_int64() < next; };
    if (!payload.at("items").is_array() || !std::ranges::all_of(payload.at("items").as_array(), given)) {
        return v3d::type::fail("its items are not a list of ids the document has given");
    }
    for (const boost::json::value& each : payload.at("items").as_array()) {
        constraint->items.push_back(each.as_int64());
    }
    if (!given(payload.at("target")) || !given(payload.at("pole"))) {
        return v3d::type::fail("its target or its pole is not an id the document has given");
    }
    constraint->target = payload.at("target").as_int64();
    constraint->pole = payload.at("pole").as_int64();
    return readNumbers(*constraint->kind, payload.at("numbers")).transform([constraint](const Kind::Numbers& numbers) { constraint->numbers = numbers; });
}

/**
 * The constraint one row describes.
 **/
std::expected<Constraint, v3d::type::Failure> readRow(const v3d::database::Statement& rows, std::int64_t next) {
    v3d::database::Columns row(rows);
    const std::int64_t id = row.integer();
    const std::string name = row.text();
    const std::string kind = row.text();
    const bool on = row.integer() != 0;
    const std::int64_t version = row.integer();
    const std::string payload = row.text();
    if (version > store::Scene::CONSTRAINT_VERSION) {
        return v3d::type::fail("it was written by a later build");
    }
    if (version < 1) {
        return v3d::type::fail("it has no version this build can read");
    }
    if (id <= 0 || id >= next) {
        return v3d::type::fail("its id is not one the document has given");
    }
    const boost::shared_ptr<const Kind> known = scene::constraint::kindNamed(kind);
    if (!known) {
        return v3d::type::fail("its kind, " + kind + ", is not one this build reads");
    }
    Constraint constraint{ .id = id, .name = name, .kind = known, .on = on };
    return decode(payload, next, &constraint).transform([&constraint]() { return constraint; });
}

/**
 * What a constraint's row holds as JSON.
 **/
std::string encode(const Constraint& constraint) {
    boost::json::object numbers;
    for (const auto& [name, number] : constraint.numbers) {
        numbers[name] = number;
    }
    const boost::json::array items(constraint.items.begin(), constraint.items.end());
    return boost::json::serialize(boost::json::object{ { "numbers", numbers }, { "items", items }, { "target", constraint.target }, { "pole", constraint.pole } });
}

};  // namespace

/**
 **/
std::expected<void, v3d::type::Failure> loadConstraints(v3d::database::Database* database, std::int32_t version, Loaded* loaded) {
    if (version < CONSTRAINT_TABLE) {
        return {};
    }
    v3d::database::Statement rows = database->prepare("SELECT id, name, kind, enabled, type_version, payload FROM constraints ORDER BY position, id");
    if (!rows.valid()) {
        return v3d::type::fail(database->error());
    }
    std::map<std::int64_t, boost::shared_ptr<scene::item::Item>> items;
    for (const boost::shared_ptr<scene::item::Item>& item : loaded->items) {
        items[item->documentId()] = item;
    }
    const scene::constraint::Rules rules(
        [&items](std::int64_t id) {
            const auto found = items.find(id);
            return found == items.end() ? boost::shared_ptr<scene::item::Item>() : found->second;
        },
        [loaded](std::int64_t id) {
            const auto found = loaded->parents.find(id);
            return found == loaded->parents.end() ? 0 : found->second;
        });
    v3d::database::Statement::Step step = rows.step();
    for (; step == v3d::database::Statement::Step::Row; step = rows.step()) {
        const std::expected<Constraint, v3d::type::Failure> read = readRow(rows, loaded->next).and_then(
            [&](const Constraint& constraint) -> std::expected<Constraint, v3d::type::Failure> {
                if (constraint.name.empty() || loaded->constraints.named(constraint.name) != nullptr) {
                    return v3d::type::fail("it has no name, or one that another has");
                }
                return rules.check(constraint).transform([&constraint]() { return constraint; });
            });
        if (!read) {
            return v3d::type::fail("constraint " + std::to_string(rows.integer(0)) + ": " + read.error().reason);
        }
        loaded->constraints.add(*read);
    }
    if (step == v3d::database::Statement::Step::Failed) {
        return v3d::type::fail(rows.error());
    }
    for (const auto& [id, held] : scene::constraint::numbersOf(loaded->constraints)) {
        items.at(id)->constraints(held);
    }
    return {};
}

/**
 **/
store::Scene::SavedConstraints giveConstraints(const scene::constraint::List& constraints, scene::Scene* scene) {
    if (auto held = scene->constraints(constraints); !held) {
        throw std::logic_error("constraints that were understood are refused: " + held.error().reason);
    }
    store::Scene::SavedConstraints saved;
    std::int64_t position = 0;
    for (const Constraint& each : constraints.constraints()) {
        saved[each.id] = { .constraint = each, .position = position++ };
    }
    return saved;
}

/**
 **/
std::expected<void, v3d::type::Failure> storeConstraints(v3d::database::Database* database, const scene::Scene& scene,
    const store::Scene::SavedConstraints& saved, store::Scene::SavedConstraints* after, store::Scene::Written* written) {
    v3d::database::Statement upsert = database->prepare(
        "INSERT OR REPLACE INTO constraints (id, position, name, kind, enabled, type_version, payload) VALUES (?, ?, ?, ?, ?, ?, ?)");
    v3d::database::Statement drop = database->prepare("DELETE FROM constraints WHERE id = ?");
    if (!upsert.valid() || !drop.valid()) {
        return v3d::type::fail(database->error());
    }
    const scene::constraint::List list = scene.constraints();
    std::int64_t position = 0;
    for (const Constraint& constraint : list.constraints()) {
        const store::Scene::SavedConstraint held{ .constraint = constraint, .position = position++ };
        (*after)[constraint.id] = held;
        const auto found = saved.find(constraint.id);
        if (found != saved.end() && found->second == held) {
            continue;
        }
        if (!v3d::database::Binder(&upsert).integer(constraint.id).integer(held.position).text(constraint.name).text(constraint.kind->name())
            .integer(constraint.on ? 1 : 0).integer(store::Scene::CONSTRAINT_VERSION).text(encode(constraint)).run()) {
            return v3d::type::fail(upsert.error());
        }
        written->constraints++;
    }
    for (const auto& [id, constraint] : saved) {
        if (!after->contains(id)) {
            if (!v3d::database::Binder(&drop).integer(id).run()) {
                return v3d::type::fail(drop.error());
            }
            written->constraints++;
        }
    }
    return {};
}

};  // namespace v3d::editor::store::internal
