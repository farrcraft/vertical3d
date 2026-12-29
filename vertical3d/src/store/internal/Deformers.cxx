/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Deformers.h"

#include <api/brep/BRep.h>
#include <api/database/Binder.h>
#include <api/database/Columns.h>
#include <api/database/Database.h>
#include <api/database/Statement.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/deform/Deformer.h>
#include <vertical3d/src/scene/deform/Kind.h>
#include <vertical3d/src/scene/deform/Kinds.h>
#include <vertical3d/src/scene/deform/Skinning.h>
#include <vertical3d/src/scene/deform/Stack.h>
#include <vertical3d/src/scene/deform/Targets.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/store/Blob.h>
#include <vertical3d/src/store/Buffer.h>
#include <vertical3d/src/store/codec/Codec.h>
#include <vertical3d/src/store/internal/Bindings.h>
#include <vertical3d/src/store/internal/Inserts.h>
#include <vertical3d/src/store/internal/Loaded.h>
#include <vertical3d/src/store/Payload.h>
#include <vertical3d/src/store/Scene.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <iterator>
#include <map>
#include <optional>
#include <span>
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
 * The first version of the tables that holds the deformers' blobs.
 **/
constexpr std::int32_t DEFORMER_BLOBS = 10;

/**
 * The first version of a deformer's payload that says what it follows.
 **/
constexpr std::int64_t SKINNING = 2;

/**
 * How many numbers a bind's matrix is kept in, which are the first three rows of its four columns.
 **/
constexpr std::size_t MATRIX_NUMBERS = 12;

/**
 * A deformer's numbers, from its payload, which has one for each of its kind's settings and no
 * other.
 **/
std::expected<scene::deform::Kind::Numbers, v3d::type::Failure> readNumbers(const scene::deform::Kind& kind, const boost::json::value& numbers) {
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
 * Read one of a skin's binds. Its matrix is twelve numbers, the first three rows of each column in
 * turn.
 **/
std::expected<scene::deform::Skinning::Bind, v3d::type::Failure> readBind(const boost::json::value& value) {
    if (!value.is_object()) {
        return v3d::type::fail("a bind of it is not an object");
    }
    const boost::json::object& fields = value.as_object();
    return exactly(fields, { "group", "joint", "matrix" }).and_then([&fields]() -> std::expected<scene::deform::Skinning::Bind, v3d::type::Failure> {
        const std::int64_t* const joint = fields.at("joint").if_int64();
        std::array<float, MATRIX_NUMBERS> read{};
        if (!fields.at("group").is_string() || joint == nullptr || !store::numbers(fields.at("matrix"), read.size(), read.data())) {
            return v3d::type::fail("a bind of it is not a weight group, a joint and a matrix");
        }
        scene::deform::Skinning::Bind bind{ .group = std::string(word(fields.at("group"))), .joint = *joint };
        for (std::size_t each = 0; each < read.size(); each++) {
            bind.matrix[static_cast<int>(each / 3)][static_cast<int>(each % 3)] = read[each];
        }
        return bind;
    });
}

/**
 * What a skin follows, from its payload.
 **/
std::expected<scene::deform::Skinning, v3d::type::Failure> readSkinning(const boost::json::value& value) {
    if (!value.is_object()) {
        return v3d::type::fail("its skinning is not an object");
    }
    const boost::json::object& fields = value.as_object();
    if (auto held = exactly(fields, { "method", "binds" }); !held) {
        return std::unexpected(std::move(held.error()));
    }
    const std::optional<scene::deform::Skinning::Method> method = scene::deform::methodNamed(word(fields.at("method")));
    if (!method) {
        return v3d::type::fail("its method is not one this build reads");
    }
    if (!fields.at("binds").is_array()) {
        return v3d::type::fail("its binds are not a list");
    }
    scene::deform::Skinning skinning{ .method = *method };
    for (const boost::json::value& each : fields.at("binds").as_array()) {
        const std::expected<scene::deform::Skinning::Bind, v3d::type::Failure> bind = readBind(each);
        if (!bind) {
            return std::unexpected(bind.error());
        }
        skinning.binds.push_back(*bind);
    }
    return skinning;
}

/**
 * Fill a deformer's numbers, and what it follows, adds, bends by or is bound to, from its payload
 * and its blobs.
 *
 * @param deformer with its kind
 **/
std::expected<void, v3d::type::Failure> decode(const std::string& text, std::int64_t version, const codec::Blobs& blobs, scene::deform::Deformer* deformer) {
    boost::system::error_code error;
    const boost::json::value parsed = boost::json::parse(text, error);
    if (error || !parsed.is_object()) {
        return v3d::type::fail("its payload is not an object");
    }
    const boost::json::object& payload = parsed.as_object();
    const bool follows = version >= SKINNING && deformer->kind->binds();
    std::vector<std::string> names{ "numbers" };
    if (follows) {
        names.emplace_back("skinning");
    }
    if (deformer->kind->blends()) {
        names.emplace_back("target");
    }
    if (deformer->kind->refers()) {
        names.emplace_back("item");
    }
    if (deformer->kind->wraps()) {
        names.emplace_back("binding");
    }
    if (auto held = exactly(payload, names); !held) {
        return held;
    }
    if (deformer->kind->wraps()) {
        const std::expected<Bound, v3d::type::Failure> binding = readBinding(payload.at("binding"), blobs);
        if (!binding) {
            return std::unexpected(binding.error());
        }
        deformer->binding = *binding;
    } else if (!blobs.empty()) {
        return v3d::type::fail("it has a blob, which its kind does not write");
    }
    if (deformer->kind->refers()) {
        const std::int64_t* const item = payload.at("item").if_int64();
        if (item == nullptr) {
            return v3d::type::fail("the item it bends by is not an id");
        }
        deformer->item = *item;
    }
    if (deformer->kind->blends()) {
        if (!payload.at("target").is_string()) {
            return v3d::type::fail("its target is not a name");
        }
        deformer->target = word(payload.at("target"));
    }
    return readNumbers(*deformer->kind, payload.at("numbers")).and_then([&](const scene::deform::Kind::Numbers& numbers) {
        deformer->numbers = numbers;
        return follows ? readSkinning(payload.at("skinning")) : std::expected<scene::deform::Skinning, v3d::type::Failure>();
    }).transform([deformer](const scene::deform::Skinning& skinning) { deformer->skinning = skinning; });
}

/**
 * The item a document holds of an id, or the end of its items.
 **/
auto numbered(const Loaded& loaded, std::int64_t id) {
    return std::ranges::find(loaded.items, id, [](const auto& each) { return each->documentId(); });
}

/**
 * Whether the target a deformer adds is one of the mesh it bends. An empty name is none.
 **/
std::expected<void, v3d::type::Failure> added(const Loaded& loaded, const std::string& target, std::int64_t item) {
    const v3d::brep::BRep& geometry = *scene::item::as<scene::item::Mesh>(*numbered(loaded, item))->geometry();
    if (!target.empty() && scene::deform::targetNamed(geometry.attributes(), target) == nullptr) {
        return v3d::type::fail("its mesh has no blend shape target called " + target);
    }
    return {};
}

/**
 * Whether the item a deformer bends by is one of the document's of the kind it reads. An id of 0 is
 * none.
 **/
std::expected<void, v3d::type::Failure> referred(const Loaded& loaded, const scene::deform::Deformer& deformer) {
    const std::optional<scene::item::Item::Kind> kind = deformer.kind->refers();
    if (!kind || deformer.item == 0) {
        return {};
    }
    const auto found = numbered(loaded, deformer.item);
    if (found == loaded.items.end() || (*found)->kind() != *kind) {
        return v3d::type::fail("the item it bends by is not one of the document's of the kind it reads");
    }
    return {};
}

/**
 * Whether what a deformer follows is in the document: the joints it names, and the weight groups of
 * the mesh it bends.
 **/
std::expected<void, v3d::type::Failure> followed(const Loaded& loaded, const scene::deform::Skinning& skinning, std::int64_t item) {
    for (const scene::deform::Skinning::Bind& bind : skinning.binds) {
        const auto joint = numbered(loaded, bind.joint);
        if (joint == loaded.items.end() || (*joint)->kind() != scene::item::Item::Kind::Joint) {
            return v3d::type::fail("it binds the weight group " + bind.group + " to what is not a joint");
        }
    }
    return scene::deform::fits(skinning, *scene::item::as<scene::item::Mesh>(*numbered(loaded, item))->geometry());
}

/**
 * The blobs of a deformer.
 *
 * @param buffers takes a deformer's id, or is null for a document that has none
 **/
std::expected<codec::Blobs, v3d::type::Failure> readBlobs(v3d::database::Statement* buffers, std::int64_t deformer) {
    codec::Blobs blobs;
    if (buffers == nullptr) {
        return blobs;
    }
    if (!buffers->reset() || !buffers->bindInteger(1, deformer)) {
        return v3d::type::fail(buffers->error());
    }
    v3d::database::Statement::Step step = buffers->step();
    for (; step == v3d::database::Statement::Step::Row; step = buffers->step()) {
        v3d::database::Columns row(*buffers);
        const std::string role = row.text();
        const std::int64_t count = row.integer();
        const std::span<const std::byte> data = row.blob();
        blobs[role] = Blob{ .count = count, .data = std::vector<std::byte>(data.begin(), data.end()) };
    }
    if (step == v3d::database::Statement::Step::Failed) {
        return v3d::type::fail(buffers->error());
    }
    return blobs;
}

/**
 * Add the deformer one row describes to the stack of the item it names. An item whose deformer is
 * at an earlier version is added to loaded's older ones.
 *
 * @param buffers as readBlobs() takes it
 **/
std::expected<void, v3d::type::Failure> readRow(const v3d::database::Statement& rows, v3d::database::Statement* buffers,
    const scene::deform::Kinds& kinds, Loaded* loaded, std::map<std::int64_t, scene::deform::Stack>* stacks) {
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
    if (id <= 0 || id >= loaded->next) {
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
    scene::deform::Deformer deformer{ .id = id, .name = name, .kind = known, .on = on };
    return readBlobs(buffers, id)
        .and_then([&](const codec::Blobs& blobs) { return decode(payload, version, blobs, &deformer); })
        .and_then([&]() { return followed(*loaded, deformer.skinning, item); })
        .and_then([&]() { return added(*loaded, deformer.target, item); })
        .and_then([&]() { return referred(*loaded, deformer); })
        .and_then([&]() -> std::expected<void, v3d::type::Failure> {
            owner->second.add(deformer);
            if (!owner->second.valid()) {
                return v3d::type::fail("one of its numbers is out of range");
            }
            if (version < store::Scene::DEFORMER_VERSION) {
                loaded->older.insert(item);
            }
            return {};
        });
}

/**
 * What a skin follows, as its payload holds it.
 **/
boost::json::object encoded(const scene::deform::Skinning& skinning) {
    boost::json::array binds;
    for (const scene::deform::Skinning::Bind& bind : skinning.binds) {
        boost::json::array matrix;
        for (std::size_t each = 0; each < MATRIX_NUMBERS; each++) {
            matrix.push_back(bind.matrix[static_cast<int>(each / 3)][static_cast<int>(each % 3)]);
        }
        binds.push_back(boost::json::object{ { "group", bind.group }, { "joint", bind.joint }, { "matrix", matrix } });
    }
    return { { "method", scene::deform::name(skinning.method) }, { "binds", binds } };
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
    std::optional<v3d::database::Statement> buffers;
    if (version >= DEFORMER_BLOBS) {
        buffers.emplace(database->prepare("SELECT role, count, data FROM deformer_buffers WHERE deformer = ?1"));
        if (!buffers->valid()) {
            return v3d::type::fail(database->error());
        }
    }
    v3d::database::Statement::Step step = rows.step();
    for (; step == v3d::database::Statement::Step::Row; step = rows.step()) {
        if (auto read = readRow(rows, buffers ? &*buffers : nullptr, kinds, loaded, &stacks); !read) {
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
        boost::json::object payload{ { "numbers", numbers } };
        if (deformer.kind->binds()) {
            payload["skinning"] = encoded(deformer.skinning);
        }
        if (deformer.kind->blends()) {
            payload["target"] = deformer.target;
        }
        if (deformer.kind->refers()) {
            payload["item"] = deformer.item;
        }
        if (deformer.kind->wraps()) {
            payload["binding"] = encoded(deformer.binding);
        }
        const bool stored = v3d::database::Binder(&inserts->deformer).integer(deformer.id).integer(item.documentId()).integer(position++).text(deformer.name)
            .text(deformer.kind->name()).integer(deformer.on ? 1 : 0).integer(store::Scene::DEFORMER_VERSION).text(boost::json::serialize(payload)).run();
        return stored && std::ranges::all_of(blobsOf(deformer.binding), [&](const Buffer& buffer) {
            return v3d::database::Binder(&inserts->deformerBuffer).integer(deformer.id).text(buffer.role).integer(static_cast<std::int64_t>(buffer.count))
                .blob(buffer.data).run();
        });
    });
}

};  // namespace v3d::editor::store::internal
