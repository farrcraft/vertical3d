/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Deformers.h"

#include <api/database/Binder.h>
#include <api/database/Columns.h>
#include <api/database/Database.h>
#include <api/database/Statement.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/deform/Deformer.h>
#include <vertical3d/src/scene/deform/Kind.h>
#include <vertical3d/src/scene/deform/Kinds.h>
#include <vertical3d/src/scene/deform/Stack.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/store/internal/Inserts.h>
#include <vertical3d/src/store/internal/Loaded.h>
#include <vertical3d/src/store/Payload.h>
#include <vertical3d/src/store/Scene.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <iterator>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include <boost/json.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::editor::store::internal {

namespace {

/**
 * The first version of the tables that holds deformers.
 **/
constexpr std::int32_t DEFORMER_TABLE = 8;

/**
 * A deformer's numbers, from its payload, which holds one for each of its kind's settings and
 * nothing else.
 **/
std::expected<scene::deform::Kind::Numbers, v3d::type::Failure> decode(const scene::deform::Kind& kind, const std::string& text) {
    boost::system::error_code error;
    const boost::json::value parsed = boost::json::parse(text, error);
    if (error || !parsed.is_object()) {
        return v3d::type::fail("its payload is not an object");
    }
    if (auto held = exactly(parsed.as_object(), { "numbers" }); !held) {
        return std::unexpected(std::move(held.error()));
    }
    const boost::json::value& numbers = parsed.as_object().at("numbers");
    if (!numbers.is_object()) {
        return v3d::type::fail("its numbers are not an object");
    }
    std::vector<std::string> names;
    std::ranges::transform(kind.settings(), std::back_inserter(names), &scene::deform::Kind::Setting::name);
    if (auto held = exactly(numbers.as_object(), names); !held) {
        return std::unexpected(std::move(held.error()));
    }
    scene::deform::Kind::Numbers read;
    for (const std::string& name : names) {
        if (!store::numbers(numbers.as_object().at(name), 1, &read[name])) {
            return v3d::type::fail("its " + name + " is not a finite number");
        }
    }
    return read;
}

/**
 * Add the deformer one row describes to the stack of the item it names.
 **/
std::expected<void, v3d::type::Failure> readRow(const v3d::database::Statement& rows, const scene::deform::Kinds& kinds, std::int64_t next,
    std::map<std::int64_t, scene::deform::Stack>* stacks) {
    v3d::database::Columns row(rows);
    const std::int64_t id = row.integer();
    const std::int64_t item = row.integer();
    const std::string name = row.text();
    const std::string kind = row.text();
    const bool on = row.integer() != 0;
    const std::int64_t version = row.integer();
    const std::string payload = row.text();

    if (version > store::Scene::DEFORMER_VERSION) {
        return v3d::type::fail("it was written by a later build");
    }
    if (version < 1) {
        return v3d::type::fail("it has no version this build can read");
    }
    if (id <= 0 || id >= next) {
        return v3d::type::fail("its id is not one the document has given");
    }
    const boost::shared_ptr<const scene::deform::Kind> known = kinds.named(kind);
    if (!known) {
        return v3d::type::fail("its kind, " + kind + ", is not one this build reads");
    }
    const auto owner = stacks->find(item);
    if (owner == stacks->end()) {
        return v3d::type::fail("its item is not a mesh");
    }
    if (name.empty()) {
        return v3d::type::fail("it has no name");
    }
    if (owner->second.named(name) != nullptr) {
        return v3d::type::fail("another of its item's is named " + name);
    }
    return decode(*known, payload).and_then([&](const scene::deform::Kind::Numbers& numbers) -> std::expected<void, v3d::type::Failure> {
        owner->second.add({ .id = id, .name = name, .kind = known, .on = on, .numbers = numbers });
        if (!owner->second.valid()) {
            return v3d::type::fail("one of its numbers is out of range");
        }
        return {};
    });
}

};  // namespace

/**
 **/
std::expected<void, v3d::type::Failure> loadDeformers(v3d::database::Database* database, std::int32_t version,
    const scene::deform::Kinds& kinds, Loaded* loaded) {
    if (version < DEFORMER_TABLE) {
        return {};
    }
    // every mesh the document holds has a stack, which its rows are added to
    std::map<std::int64_t, scene::deform::Stack> stacks;
    for (const boost::shared_ptr<scene::item::Item>& item : loaded->items) {
        if (item->kind() == scene::item::Item::Kind::Mesh) {
            stacks[item->documentId()];
        }
    }
    v3d::database::Statement rows = database->prepare(
        "SELECT id, item, name, kind, enabled, type_version, payload FROM deformers ORDER BY item, position, id");
    if (!rows.valid()) {
        return v3d::type::fail(database->error());
    }
    v3d::database::Statement::Step step = rows.step();
    for (; step == v3d::database::Statement::Step::Row; step = rows.step()) {
        if (auto read = readRow(rows, kinds, loaded->next, &stacks); !read) {
            return v3d::type::fail("deformer " + std::to_string(rows.integer(0)) + " of item " + std::to_string(rows.integer(1)) + ": " +
                read.error().reason);
        }
    }
    if (step == v3d::database::Statement::Step::Failed) {
        return v3d::type::fail(rows.error());
    }
    for (const boost::shared_ptr<scene::item::Item>& item : loaded->items) {
        const auto stack = stacks.find(item->documentId());
        if (stack != stacks.end() && !stack->second.empty()) {
            boost::static_pointer_cast<scene::item::Mesh>(item)->deformers(stack->second);
        }
    }
    return {};
}

/**
 **/
bool storeDeformers(Inserts* inserts, const scene::item::Item& item) {
    if (item.kind() != scene::item::Item::Kind::Mesh) {
        return true;
    }
    std::int64_t position = 0;
    return std::ranges::all_of(static_cast<const scene::item::Mesh&>(item).deformers().deformers(), [&](const scene::deform::Deformer& deformer) {
        boost::json::object numbers;
        for (const auto& [name, number] : deformer.numbers) {
            numbers[name] = number;
        }
        const boost::json::object payload{ { "numbers", numbers } };
        return v3d::database::Binder(&inserts->deformer).integer(deformer.id).integer(item.documentId()).integer(position++).text(deformer.name)
            .text(deformer.kind->name()).integer(deformer.on ? 1 : 0).integer(store::Scene::DEFORMER_VERSION).text(boost::json::serialize(payload)).run();
    });
}

};  // namespace v3d::editor::store::internal
