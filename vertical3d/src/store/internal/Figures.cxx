/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Figures.h"

#include <api/brep/BRep.h>
#include <api/curve/Bezier.h>
#include <api/curve/BezierPoint.h>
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
#include <vertical3d/src/scene/item/flat/outline/BoundingBox.h>
#include <vertical3d/src/scene/item/flat/outline/Clipping.h>
#include <vertical3d/src/scene/item/flat/outline/Path.h>
#include <vertical3d/src/scene/item/flat/outline/Point.h>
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
#include <glm/gtc/type_ptr.hpp>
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
constexpr const char* CLIPPING = "clip";
constexpr const char* BOX = "box";
constexpr const char* POINT = "point";
constexpr const char* PATH = "path";

/**
 * The words a path's handles are stored by, in the order of curve::Handle.
 **/
constexpr std::array HANDLES = { "free", "aligned", "vector", "automatic" };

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
 * Read what every kind of attachment that shows images has: its colour, its images and which of
 * them is shown.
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
 * Read a list, each entry an object of exactly these keys.
 *
 * @param what what an entry is, which begins a refusal of it
 * @param read makes an entry of its fields
 **/
template <typename T, typename Read>
Parsed<std::vector<T>> readList(const boost::json::value& value, std::initializer_list<const char*> keys, const std::string& what, const Read& read) {
    if (!value.is_array()) {
        return v3d::type::fail("its " + what + "s are not a list");
    }
    std::vector<T> made;
    for (const boost::json::value& each : value.as_array()) {
        if (!each.is_object()) {
            return v3d::type::fail("a " + what + " of it is not an object");
        }
        const Parsed<T> entry = exactly(each.as_object(), keys).and_then([&]() -> Parsed<T> { return read(each.as_object()); });
        if (!entry) {
            return std::unexpected(entry.error());
        }
        made.push_back(*entry);
    }
    return made;
}

/**
 * The matrix of a bind, whose six numbers are the first two rows of each column in turn.
 **/
std::optional<glm::mat3> matrixOf(const boost::json::value& value) {
    std::array<float, MATRIX_NUMBERS> read{};
    if (!numbers(value, read.size(), read.data())) {
        return std::nullopt;
    }
    return glm::mat3(glm::make_mat3x2(read.data()));
}

/**
 * Read the geometry and the binds of a kind that has them.
 **/
template <typename Shape>
Parsed<Shape> readShaped(const boost::json::object& payload, const Records& records, Shape shape) {
    const std::int64_t* const id = payload.at("geometry").if_int64();
    shape.geometry = id == nullptr ? boost::shared_ptr<v3d::brep::BRep>() : records.geometry(*id);
    if (!shape.geometry) {
        return v3d::type::fail("its geometry is not one the document holds");
    }
    const auto bind = [](const boost::json::object& fields) -> Parsed<flat::Mesh::Bind> {
        const std::int64_t* const joint = fields.at("joint").if_int64();
        const std::optional<glm::mat3> matrix = matrixOf(fields.at("matrix"));
        if (!fields.at("group").is_string() || joint == nullptr || !matrix) {
            return v3d::type::fail("a bind of it is not a weight group, a joint and a matrix");
        }
        return flat::Mesh::Bind{ .group = std::string(word(fields.at("group"))), .joint = *joint, .matrix = *matrix };
    };
    return readList<flat::Mesh::Bind>(payload.at("binds"), { "group", "joint", "matrix" }, "bind", bind).transform([&](const std::vector<flat::Mesh::Bind>& binds) {
        shape.binds = binds;
        return shape;
    });
}

Parsed<flat::outline::Clipping> readClipping(const boost::json::object& payload, const Records& records) {
    const std::int64_t* const end = payload.at("end").if_int64();
    const bool* const outside = payload.at("outside").if_bool();
    if (end == nullptr || outside == nullptr) {
        return v3d::type::fail("its end is not an id, or the side it shows is not a boolean");
    }
    return readShaped(payload, records, flat::outline::Clipping{ .geometry = {}, .end = *end, .outside = *outside });
}

Parsed<flat::outline::Point> readPoint(const boost::json::object& payload) {
    flat::outline::Point point;
    if (!numbers(payload.at("translation"), 2, &point.translation.x) || !numbers(payload.at("rotation"), 1, &point.rotation)) {
        return v3d::type::fail(NOT_NUMBERS);
    }
    return point;
}

/**
 * Read one point of a path: the point, its left handle and its right one, and how each handle is
 * placed.
 **/
Parsed<v3d::curve::BezierPoint> readControl(const boost::json::object& fields) {
    const auto placed = [](const boost::json::value& value) -> std::optional<v3d::curve::Handle> {
        const auto found = std::ranges::find(HANDLES, word(value));
        return found == HANDLES.end() ? std::nullopt : std::optional(static_cast<v3d::curve::Handle>(found - HANDLES.begin()));
    };
    v3d::curve::BezierPoint point;
    const std::optional<v3d::curve::Handle> left = placed(fields.at("left_type"));
    const std::optional<v3d::curve::Handle> right = placed(fields.at("right_type"));
    if (!numbers(fields.at("position"), 2, &point.position.x) || !numbers(fields.at("left"), 2, &point.left.x) ||
        !numbers(fields.at("right"), 2, &point.right.x) || !left || !right) {
        return v3d::type::fail("a point of it is not three places and the types of two handles");
    }
    point.leftType = *left;
    point.rightType = *right;
    return point;
}

/**
 * Read how much of each control of a path each joint has: a list for each, of a joint and a weight.
 **/
Parsed<std::vector<std::vector<flat::outline::Path::Influence>>> readInfluences(const boost::json::value& value) {
    using Influence = flat::outline::Path::Influence;
    if (!value.is_array()) {
        return v3d::type::fail("its weights are not a list");
    }
    const auto influence = [](const boost::json::object& fields) -> Parsed<Influence> {
        Influence made;
        const std::int64_t* const joint = fields.at("joint").if_int64();
        if (joint == nullptr || !numbers(fields.at("weight"), 1, &made.weight)) {
            return v3d::type::fail("a weight of it is not a joint and a number");
        }
        made.joint = *joint;
        return made;
    };
    std::vector<std::vector<Influence>> read;
    for (const boost::json::value& control : value.as_array()) {
        const Parsed<std::vector<Influence>> list = readList<Influence>(control, { "joint", "weight" }, "weight", influence);
        if (!list) {
            return std::unexpected(list.error());
        }
        read.push_back(*list);
    }
    return read;
}

Parsed<flat::outline::Path> readPath(const boost::json::object& payload) {
    using flat::outline::Path;
    const bool* const closed = payload.at("closed").if_bool();
    const bool* const constant = payload.at("constant_speed").if_bool();
    if (closed == nullptr || constant == nullptr) {
        return v3d::type::fail("whether it is closed, or of a constant speed, is not a boolean");
    }
    const auto bind = [](const boost::json::object& fields) -> Parsed<Path::Bind> {
        const std::int64_t* const joint = fields.at("joint").if_int64();
        const std::optional<glm::mat3> matrix = matrixOf(fields.at("matrix"));
        if (joint == nullptr || !matrix) {
            return v3d::type::fail("a bind of it is not a joint and a matrix");
        }
        return Path::Bind{ .joint = *joint, .matrix = *matrix };
    };
    Path path{ .constantSpeed = *constant };
    path.curve.closed = *closed;
    return readList<v3d::curve::BezierPoint>(payload.at("points"), { "position", "left", "right", "left_type", "right_type" }, "point", readControl)
        .and_then([&](const std::vector<v3d::curve::BezierPoint>& points) {
            path.curve.shape = v3d::curve::Bezier{ .points = points };
            return readList<Path::Bind>(payload.at("binds"), { "joint", "matrix" }, "bind", bind);
        })
        .and_then([&](const std::vector<Path::Bind>& binds) {
            path.binds = binds;
            return readInfluences(payload.at("weights"));
        })
        .transform([&path](const std::vector<std::vector<Path::Influence>>& influences) {
            path.influences = influences;
            return path;
        });
}

Parsed<flat::LinkedMesh> readLinked(const boost::json::object& payload) {
    const std::int64_t* const source = payload.at("source").if_int64();
    if (source == nullptr) {
        return v3d::type::fail("its source is not an id");
    }
    return readShown(payload, flat::LinkedMesh{ .source = *source });
}

/**
 * Read a mesh. One at version 1 has no weld.
 **/
Parsed<flat::Mesh> readMesh(const boost::json::object& payload, const Records& records) {
    const auto weld = [](const boost::json::object& fields) -> Parsed<flat::Mesh::Weld> {
        flat::Mesh::Weld made;
        const std::int64_t* const source = fields.at("source").if_int64();
        if (source == nullptr || !numbers(fields.at("distance"), 1, &made.distance)) {
            return v3d::type::fail("a weld of it is not the id of a mesh and a distance");
        }
        made.source = *source;
        return made;
    };
    return readShaped(payload, records, flat::Mesh{}).and_then([&payload](const flat::Mesh& mesh) { return readShown(payload, mesh); })
        .and_then([&](flat::Mesh mesh) -> Parsed<flat::Mesh> {
            if (!payload.contains("welds")) {
                return mesh;
            }
            return readList<flat::Mesh::Weld>(payload.at("welds"), { "source", "distance" }, "weld", weld).transform([&mesh](const std::vector<flat::Mesh::Weld>& welds) {
                mesh.welds = welds;
                return mesh;
            });
        });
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
        read = (version == 1 ? parse(version, ATTACHMENT_VERSION, text, { "geometry", "binds", "colour", "images", "shown" })
            : parse(version, ATTACHMENT_VERSION, text, { "geometry", "binds", "colour", "images", "shown", "welds" }))
            .and_then([&records](const boost::json::object& payload) { return readMesh(payload, records); }).transform(keep);
    } else if (kind == LINKED) {
        read = parse(version, ATTACHMENT_VERSION, text, { "source", "colour", "images", "shown" }).and_then(readLinked).transform(keep);
    } else if (kind == CLIPPING) {
        read = parse(version, ATTACHMENT_VERSION, text, { "geometry", "binds", "end", "outside" })
            .and_then([&records](const boost::json::object& payload) { return readClipping(payload, records); }).transform(keep);
    } else if (kind == BOX) {
        read = parse(version, ATTACHMENT_VERSION, text, { "geometry", "binds" })
            .and_then([&records](const boost::json::object& payload) { return readShaped(payload, records, flat::outline::BoundingBox{}); }).transform(keep);
    } else if (kind == POINT) {
        read = parse(version, ATTACHMENT_VERSION, text, { "translation", "rotation" }).and_then(readPoint).transform(keep);
    } else if (kind == PATH) {
        read = parse(version, ATTACHMENT_VERSION, text, { "points", "closed", "constant_speed", "binds", "weights" }).and_then(readPath).transform(keep);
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

boost::json::array listed(const glm::mat3& matrix) {
    boost::json::array made;
    for (int column = 0; column < 3; column++) {
        made.push_back(matrix[column].x);
        made.push_back(matrix[column].y);
    }
    return made;
}

/**
 * The fields of a kind that has geometry and binds.
 **/
template <typename Shape>
boost::json::object shaped(const Shape& shape, const Records& records) {
    boost::json::array binds;
    for (const flat::Mesh::Bind& bind : shape.binds) {
        binds.push_back(boost::json::object{ { "group", bind.group }, { "joint", bind.joint }, { "matrix", listed(bind.matrix) } });
    }
    return { { "geometry", records.idOf(*shape.geometry) }, { "binds", binds } };
}

std::pair<const char*, boost::json::object> rowOf(const flat::Mesh& mesh, const Records& records) {
    boost::json::object made = shaped(mesh, records);
    boost::json::array welds;
    for (const flat::Mesh::Weld& weld : mesh.welds) {
        welds.push_back(boost::json::object{ { "source", weld.source }, { "distance", weld.distance } });
    }
    made["welds"] = welds;
    return { MESH, made };
}

std::pair<const char*, boost::json::object> rowOf(const flat::outline::Clipping& clip, const Records& records) {
    boost::json::object made = shaped(clip, records);
    made["end"] = clip.end;
    made["outside"] = clip.outside;
    return { CLIPPING, made };
}

std::pair<const char*, boost::json::object> rowOf(const flat::outline::BoundingBox& box, const Records& records) {
    return { BOX, shaped(box, records) };
}

std::pair<const char*, boost::json::object> rowOf(const flat::outline::Point& point, const Records& /*records*/) {
    return { POINT, { { "translation", listed(point.translation) }, { "rotation", point.rotation } } };
}

std::pair<const char*, boost::json::object> rowOf(const flat::outline::Path& path, const Records& /*records*/) {
    boost::json::array points;
    for (const v3d::curve::BezierPoint& point : std::get<v3d::curve::Bezier>(path.curve.shape).points) {
        points.push_back(boost::json::object{ { "position", listed(glm::vec2(point.position)) }, { "left", listed(glm::vec2(point.left)) },
            { "right", listed(glm::vec2(point.right)) }, { "left_type", HANDLES[static_cast<std::size_t>(point.leftType)] },
            { "right_type", HANDLES[static_cast<std::size_t>(point.rightType)] } });
    }
    boost::json::array binds;
    for (const flat::outline::Path::Bind& bind : path.binds) {
        binds.push_back(boost::json::object{ { "joint", bind.joint }, { "matrix", listed(bind.matrix) } });
    }
    boost::json::array weights;
    for (const std::vector<flat::outline::Path::Influence>& control : path.influences) {
        boost::json::array list;
        for (const flat::outline::Path::Influence& each : control) {
            list.push_back(boost::json::object{ { "joint", each.joint }, { "weight", each.weight } });
        }
        weights.push_back(list);
    }
    return { PATH, { { "points", points }, { "closed", path.curve.closed }, { "constant_speed", path.constantSpeed }, { "binds", binds }, { "weights", weights } } };
}

std::pair<const char*, boost::json::object> rowOf(const flat::LinkedMesh& linked, const Records& /*records*/) {
    return { LINKED, { { "source", linked.source } } };
}

/**
 * Read which joints a skin owns, and whether the figure wears it.
 **/
std::expected<void, v3d::type::Failure> readOwned(const boost::json::object& payload, flat::Skin* skin, flat::Setup* setup) {
    const bool* const worn = payload.at("worn").if_bool();
    if (!ids(payload.at("joints"), &skin->joints) || worn == nullptr) {
        return v3d::type::fail("its joints are not a list of ids, or whether it is worn is not a boolean");
    }
    if (*worn && setup->worn != 0) {
        return v3d::type::fail("the figure wears another skin");
    }
    setup->worn = *worn ? skin->id : setup->worn;
    return {};
}

/**
 * Add the skin a row describes, from its columns after the id. One at version 1 owns no joint and
 * is not worn.
 **/
std::expected<void, v3d::type::Failure> readSkin(Columns* row, std::int64_t id, flat::Setup* setup) {
    flat::Skin skin{ .id = id, .name = row->text() };
    const std::int64_t version = row->integer();
    const std::string text = row->text();
    const std::expected<boost::json::object, v3d::type::Failure> payload = version == 1 ? parse(version, SKIN_VERSION, text, { "attachments" })
        : parse(version, SKIN_VERSION, text, { "attachments", "joints", "worn" });
    if (!payload) {
        return std::unexpected(payload.error());
    }
    if (!ids(payload->at("attachments"), &skin.attachments)) {
        return v3d::type::fail("its attachments are not a list of ids");
    }
    if (version > 1) {
        if (const auto owned = readOwned(*payload, &skin, setup); !owned) {
            return owned;
        }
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
            if constexpr (requires { shape.images; }) {
                made.second["colour"] = listed(shape.colour);
                made.second["images"] = listed(shape.images);
                made.second["shown"] = shape.shown;
            }
            return made;
        }, attachment.shape);
        return Binder(&inserts->attachment).integer(figure).integer(attachment.id).integer(position++).text(attachment.name).integer(attachment.slot)
            .text(kind).integer(ATTACHMENT_VERSION).text(boost::json::serialize(payload)).run();
    }) && std::ranges::all_of(setup.skins, [&](const flat::Skin& skin) {
        const boost::json::object payload{ { "attachments", listed(skin.attachments) }, { "joints", listed(skin.joints) },
            { "worn", setup.worn != 0 && setup.worn == skin.id } };
        // the first skin is the default one, so its place is kept as well
        const auto place = static_cast<std::int64_t>(&skin - setup.skins.data());
        return Binder(&inserts->skin).integer(figure).integer(skin.id).integer(place).text(skin.name).integer(SKIN_VERSION)
            .text(boost::json::serialize(payload)).run();
    });
}

};  // namespace v3d::editor::store::internal
