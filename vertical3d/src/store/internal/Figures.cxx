/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Figures.h"

#include <api/brep/BRep.h>
#include <api/database/Binder.h>
#include <api/database/Columns.h>
#include <api/database/Database.h>
#include <api/database/Statement.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/image/File.h>
#include <vertical3d/src/scene/image/Part.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Blend.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/LinkedMesh.h>
#include <vertical3d/src/scene/item/flat/Mesh.h>
#include <vertical3d/src/scene/item/flat/Region.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/flat/Skin.h>
#include <vertical3d/src/scene/item/flat/Slot.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/store/internal/Inserts.h>
#include <vertical3d/src/store/internal/Loaded.h>
#include <vertical3d/src/store/Payload.h>
#include <vertical3d/src/store/Records.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <initializer_list>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include <boost/json.hpp>
#include <boost/shared_ptr.hpp>
#include <glm/mat3x3.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::store::internal {

namespace {

namespace flat = scene::item::flat;

using v3d::database::Binder;
using v3d::database::Columns;

/**
 * The first version of the tables that holds a figure's records.
 **/
constexpr std::int32_t FIGURE_TABLES = 9;

/**
 * The words an attachment's row names its kind by.
 **/
constexpr const char* REGION = "region";
constexpr const char* MESH = "mesh";
constexpr const char* LINKED = "linked";

/**
 * How many numbers a bind's matrix is kept in, which are the first two rows of its three columns.
 **/
constexpr std::size_t MATRIX_NUMBERS = 6;

constexpr const char* NOT_NUMBERS = "a number of it is not the finite numbers it should be";

/**
 * The records of every figure of a document, by the figure's document id.
 **/
using Setups = std::map<std::int64_t, flat::Setup>;

/**
 * What a row's payload gives, or why it cannot be read.
 **/
template <typename T>
using Parsed = std::expected<T, v3d::type::Failure>;

boost::json::array listed(const glm::vec2& value) {
    return boost::json::array{ value.x, value.y };
}

boost::json::array listed(const glm::vec4& value) {
    return boost::json::array{ value.r, value.g, value.b, value.a };
}

boost::json::array listed(const std::vector<std::int64_t>& ids) {
    boost::json::array made;
    for (const std::int64_t id : ids) {
        made.push_back(id);
    }
    return made;
}

/**
 * Read a list of whole numbers.
 **/
bool ids(const boost::json::value& value, std::vector<std::int64_t>* out) {
    if (!value.is_array()) {
        return false;
    }
    for (const boost::json::value& each : value.as_array()) {
        if (!each.is_int64()) {
            return false;
        }
        out->push_back(each.get_int64());
    }
    return true;
}

/**
 * A row's payload, once its version and its keys are checked.
 * @param latest the version this build writes
 **/
std::expected<boost::json::object, v3d::type::Failure> parse(std::int64_t version, std::int64_t latest, const std::string& text,
    std::initializer_list<const char*> keys) {
    if (version > latest) {
        return v3d::type::fail("it was written by a later build");
    }
    if (version < 1) {
        return v3d::type::fail("it has no version this build can read");
    }
    boost::system::error_code error;
    const boost::json::value parsed = boost::json::parse(text, error);
    if (error || !parsed.is_object()) {
        return v3d::type::fail("its payload is not an object");
    }
    return exactly(parsed.as_object(), keys).transform([&parsed]() { return parsed.as_object(); });
}

/**
 * Add the slot a row describes, from its columns after the id.
 **/
std::expected<void, v3d::type::Failure> readSlot(Columns* row, std::int64_t id, flat::Setup* setup) {
    flat::Slot slot{ .id = id, .name = row->text(), .joint = row->integer() };
    const std::int64_t version = row->integer();
    const std::expected<boost::json::object, v3d::type::Failure> payload = parse(version, SLOT_VERSION, row->text(), { "shows", "colour", "dark", "blend" });
    if (!payload) {
        return std::unexpected(payload.error());
    }
    if (!payload->at("shows").is_string()) {
        return v3d::type::fail("what it shows is not text");
    }
    slot.shows = word(payload->at("shows"));
    glm::vec3 dark(0.0F);
    const bool tinted = !payload->at("dark").is_null();
    if (!numbers(payload->at("colour"), 4, &slot.colour.r) || (tinted && !numbers(payload->at("dark"), 3, &dark.r))) {
        return v3d::type::fail("a colour of it is not the finite numbers it should be");
    }
    if (tinted) {
        slot.dark = dark;
    }
    const std::optional<flat::Blend> blend = flat::blendNamed(word(payload->at("blend")));
    if (!blend) {
        return v3d::type::fail("its blend mode is not one of the four");
    }
    slot.blend = *blend;
    setup->slots.push_back(slot);
    return {};
}

/**
 * Read what every kind of attachment has: its colour, its images and which of them is shown.
 **/
template <typename Shape>
Parsed<Shape> readShown(const boost::json::object& payload, Shape shape) {
    if (!numbers(payload.at("colour"), 4, &shape.colour.r)) {
        return v3d::type::fail(NOT_NUMBERS);
    }
    const std::int64_t* const shown = payload.at("shown").if_int64();
    if (!ids(payload.at("images"), &shape.images) || shown == nullptr || *shown < 0) {
        return v3d::type::fail("its images are not a list of ids and a place in it");
    }
    shape.shown = static_cast<std::size_t>(*shown);
    return shape;
}

Parsed<flat::Region> readRegion(const boost::json::object& payload) {
    flat::Region region;
    if (!numbers(payload.at("translation"), 2, &region.translation.x) || !numbers(payload.at("rotation"), 1, &region.rotation) ||
        !numbers(payload.at("scale"), 2, &region.scale.x) || !numbers(payload.at("size"), 2, &region.size.x)) {
        return v3d::type::fail(NOT_NUMBERS);
    }
    return readShown(payload, region);
}

/**
 * Read one of a mesh's binds. Its matrix is six numbers, the first two rows of each column in turn.
 **/
Parsed<flat::Mesh::Bind> readBind(const boost::json::value& value) {
    if (!value.is_object()) {
        return v3d::type::fail("a bind of it is not an object");
    }
    const boost::json::object& fields = value.as_object();
    return exactly(fields, { "group", "joint", "matrix" }).and_then([&fields]() -> Parsed<flat::Mesh::Bind> {
        const std::int64_t* const joint = fields.at("joint").if_int64();
        std::array<float, MATRIX_NUMBERS> read{};
        if (!fields.at("group").is_string() || joint == nullptr || !numbers(fields.at("matrix"), read.size(), read.data())) {
            return v3d::type::fail("a bind of it is not a weight group, a joint and a matrix");
        }
        const glm::mat3 matrix(glm::vec3(read[0], read[1], 0.0F), glm::vec3(read[2], read[3], 0.0F), glm::vec3(read[4], read[5], 1.0F));
        return flat::Mesh::Bind{ .group = std::string(word(fields.at("group"))), .joint = *joint, .matrix = matrix };
    });
}

Parsed<flat::Mesh> readMesh(const boost::json::object& payload, const Records& records) {
    const std::int64_t* const id = payload.at("geometry").if_int64();
    flat::Mesh mesh{ .geometry = id == nullptr ? boost::shared_ptr<v3d::brep::BRep>() : records.geometry(*id) };
    if (!mesh.geometry) {
        return v3d::type::fail("its geometry is not one the document holds");
    }
    if (!payload.at("binds").is_array()) {
        return v3d::type::fail("its binds are not a list");
    }
    for (const boost::json::value& each : payload.at("binds").as_array()) {
        const Parsed<flat::Mesh::Bind> bind = readBind(each);
        if (!bind) {
            return std::unexpected(bind.error());
        }
        mesh.binds.push_back(*bind);
    }
    return readShown(payload, mesh);
}

Parsed<flat::LinkedMesh> readLinked(const boost::json::object& payload) {
    const std::int64_t* const source = payload.at("source").if_int64();
    if (source == nullptr) {
        return v3d::type::fail("its source is not an id");
    }
    return readShown(payload, flat::LinkedMesh{ .source = *source });
}

/**
 * Add the attachment a row describes, from its columns after the id.
 * @param records the geometries the document holds
 **/
std::expected<void, v3d::type::Failure> readAttachment(Columns* row, std::int64_t id, const Records& records, flat::Setup* setup) {
    flat::Attachment attachment{ .id = id, .name = row->text(), .slot = row->integer(), .shape = {} };
    const std::string kind = row->text();
    const std::int64_t version = row->integer();
    const std::string text = row->text();
    const auto keep = [&attachment](const auto& shape) { attachment.shape = shape; };
    std::expected<void, v3d::type::Failure> read;
    if (kind == REGION) {
        read = parse(version, ATTACHMENT_VERSION, text, { "translation", "rotation", "scale", "size", "colour", "images", "shown" })
            .and_then(readRegion).transform(keep);
    } else if (kind == MESH) {
        read = parse(version, ATTACHMENT_VERSION, text, { "geometry", "binds", "colour", "images", "shown" })
            .and_then([&records](const boost::json::object& payload) { return readMesh(payload, records); }).transform(keep);
    } else if (kind == LINKED) {
        read = parse(version, ATTACHMENT_VERSION, text, { "source", "colour", "images", "shown" }).and_then(readLinked).transform(keep);
    } else {
        read = v3d::type::fail("its kind, " + kind + ", is not one this build reads");
    }
    if (read) {
        setup->attachments.push_back(attachment);
    }
    return read;
}

/**
 * The word an attachment's row has for its kind, and what its payload has that the other kinds' do
 * not.
 **/
std::pair<const char*, boost::json::object> rowOf(const flat::Region& region, const Records& /*records*/) {
    return { REGION, { { "translation", listed(region.translation) }, { "rotation", region.rotation }, { "scale", listed(region.scale) },
        { "size", listed(region.size) } } };
}

std::pair<const char*, boost::json::object> rowOf(const flat::Mesh& mesh, const Records& records) {
    boost::json::array binds;
    for (const flat::Mesh::Bind& bind : mesh.binds) {
        boost::json::array matrix;
        for (int column = 0; column < 3; column++) {
            matrix.push_back(bind.matrix[column].x);
            matrix.push_back(bind.matrix[column].y);
        }
        binds.push_back(boost::json::object{ { "group", bind.group }, { "joint", bind.joint }, { "matrix", matrix } });
    }
    return { MESH, { { "geometry", records.idOf(*mesh.geometry) }, { "binds", binds } } };
}

std::pair<const char*, boost::json::object> rowOf(const flat::LinkedMesh& linked, const Records& /*records*/) {
    return { LINKED, { { "source", linked.source } } };
}

/**
 * Add the skin a row describes, from its columns after the id.
 **/
std::expected<void, v3d::type::Failure> readSkin(Columns* row, std::int64_t id, flat::Setup* setup) {
    flat::Skin skin{ .id = id, .name = row->text() };
    const std::int64_t version = row->integer();
    const std::expected<boost::json::object, v3d::type::Failure> payload = parse(version, SKIN_VERSION, row->text(), { "attachments" });
    if (!payload) {
        return std::unexpected(payload.error());
    }
    if (!ids(payload->at("attachments"), &skin.attachments)) {
        return v3d::type::fail("its attachments are not a list of ids");
    }
    setup->skins.push_back(skin);
    return {};
}

/**
 * Read every row of one table of the figures' records.
 *
 * @param record what a row of it is called in a failure
 * @param read adds a row to a setup, from its columns after the figure and the id
 * @param query gives the figure and the id first, then what read takes
 **/
template <typename Read>
std::expected<void, v3d::type::Failure> readTable(v3d::database::Database* database, const std::string& record, const Read& read, const std::string& query,
    Setups* setups) {
    v3d::database::Statement rows = database->prepare(query);
    if (!rows.valid()) {
        return v3d::type::fail(database->error());
    }
    v3d::database::Statement::Step step = rows.step();
    for (; step == v3d::database::Statement::Step::Row; step = rows.step()) {
        Columns row(rows);
        const std::int64_t figure = row.integer();
        const std::int64_t id = row.integer();
        const auto owner = setups->find(figure);
        const std::expected<void, v3d::type::Failure> done = owner == setups->end() ? v3d::type::fail("its item is not a figure") : read(&row, id, &owner->second);
        if (!done) {
            return v3d::type::fail(record + " " + std::to_string(id) + " of item " + std::to_string(figure) + ": " + done.error().reason);
        }
    }
    return step == v3d::database::Statement::Step::Failed ? v3d::type::fail(rows.error()) : std::expected<void, v3d::type::Failure>();
}

/**
 * The joints of each figure, by its document id: the 2D joints in an unbroken chain up to it.
 **/
std::map<std::int64_t, std::set<std::int64_t>> joints(const Loaded& loaded) {
    std::map<std::int64_t, scene::item::Item::Kind> kinds;
    for (const boost::shared_ptr<scene::item::Item>& item : loaded.items) {
        kinds[item->documentId()] = item->kind();
    }
    std::map<std::int64_t, std::set<std::int64_t>> found;
    for (const auto& [id, kind] : kinds) {
        std::int64_t at = id;
        while (at != 0 && kinds.at(at) == scene::item::Item::Kind::Joint2D) {
            const auto above = loaded.parents.find(at);
            at = above == loaded.parents.end() ? 0 : above->second;
        }
        if (at != id && at != 0) {
            found[at].insert(id);
        }
    }
    return found;
}

};  // namespace

/**
 **/
std::expected<void, v3d::type::Failure> loadFigures(v3d::database::Database* database, std::int32_t version, Loaded* loaded) {
    Setups setups;
    for (const boost::shared_ptr<scene::item::Item>& item : loaded->items) {
        if (item->kind() == scene::item::Item::Kind::Figure) {
            setups[item->documentId()];
        }
    }
    if (version >= FIGURE_TABLES) {
        const std::expected<void, v3d::type::Failure> read =
            readTable(database, "slot", readSlot, "SELECT figure, id, name, joint, type_version, payload FROM slots ORDER BY figure, position, id", &setups)
            .and_then([&]() {
                return readTable(database, "attachment",
                    [loaded](Columns* row, std::int64_t id, flat::Setup* setup) { return readAttachment(row, id, loaded->records, setup); },
                    "SELECT figure, id, name, slot, kind, type_version, payload FROM attachments ORDER BY figure, position, id", &setups);
            })
            .and_then([&]() {
                return readTable(database, "skin", readSkin, "SELECT figure, id, name, type_version, payload FROM skins ORDER BY figure, position, id", &setups);
            });
        if (!read) {
            return read;
        }
    }

    // no record has the id of an item, of a part of an image file or of another figure's record
    std::set<std::int64_t> given;
    flat::Setup::Around around{ .next = loaded->next };
    for (const boost::shared_ptr<scene::item::Item>& item : loaded->items) {
        given.insert(item->documentId());
    }
    for (const boost::shared_ptr<const scene::image::File>& file : loaded->images) {
        for (const scene::image::Part& part : file->parts) {
            around.images.insert(part.id);
            given.insert(part.id);
        }
    }
    const auto fresh = [&given](const auto& record) { return given.insert(record.id).second; };
    std::map<std::int64_t, std::set<std::int64_t>> placed = joints(*loaded);
    for (const boost::shared_ptr<scene::item::Item>& item : loaded->items) {
        const auto found = setups.find(item->documentId());
        if (found == setups.end()) {
            continue;
        }
        const flat::Setup& setup = found->second;
        around.joints = placed[item->documentId()];
        auto taken = setup.check(around).and_then([&]() -> std::expected<void, v3d::type::Failure> {
            if (!std::ranges::all_of(setup.slots, fresh) || !std::ranges::all_of(setup.attachments, fresh) || !std::ranges::all_of(setup.skins, fresh)) {
                return v3d::type::fail("one of its records has the id of something else in the document");
            }
            return boost::static_pointer_cast<flat::Figure>(item)->setup(setup);
        });
        if (!taken) {
            return v3d::type::fail("the figure " + item->name() + ": " + taken.error().reason);
        }
    }
    return {};
}

/**
 **/
bool storeFigure(Inserts* inserts, const Records& records, const scene::item::Item& item) {
    if (item.kind() != scene::item::Item::Kind::Figure) {
        return true;
    }
    const flat::Setup& setup = static_cast<const flat::Figure&>(item).setup();
    const std::int64_t figure = item.documentId();
    std::int64_t position = 0;
    const bool slots = std::ranges::all_of(setup.slots, [&](const flat::Slot& slot) {
        boost::json::object payload{ { "shows", slot.shows }, { "colour", listed(slot.colour) }, { "dark", nullptr },
            { "blend", std::string(flat::name(slot.blend)) } };
        if (slot.dark) {
            payload["dark"] = vector(*slot.dark);
        }
        return Binder(&inserts->slot).integer(figure).integer(slot.id).integer(position++).text(slot.name).integer(slot.joint).integer(SLOT_VERSION)
            .text(boost::json::serialize(payload)).run();
    });
    position = 0;
    // an attachment's row names its slot's, so the slots are written first
    return slots && std::ranges::all_of(setup.attachments, [&](const flat::Attachment& attachment) {
        const auto [kind, payload] = std::visit([&records](const auto& shape) {
            auto made = rowOf(shape, records);
            made.second["colour"] = listed(shape.colour);
            made.second["images"] = listed(shape.images);
            made.second["shown"] = shape.shown;
            return made;
        }, attachment.shape);
        return Binder(&inserts->attachment).integer(figure).integer(attachment.id).integer(position++).text(attachment.name).integer(attachment.slot)
            .text(kind).integer(ATTACHMENT_VERSION).text(boost::json::serialize(payload)).run();
    }) && std::ranges::all_of(setup.skins, [&](const flat::Skin& skin) {
        const boost::json::object payload{ { "attachments", listed(skin.attachments) } };
        // the first skin is the default one, so its place is kept as well
        const auto place = static_cast<std::int64_t>(&skin - setup.skins.data());
        return Binder(&inserts->skin).integer(figure).integer(skin.id).integer(place).text(skin.name).integer(SKIN_VERSION)
            .text(boost::json::serialize(payload)).run();
    });
}

};  // namespace v3d::editor::store::internal
