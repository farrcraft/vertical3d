/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Images.h"

#include <api/database/Binder.h>
#include <api/database/Columns.h>
#include <api/database/Database.h>
#include <api/database/Statement.h>
#include <api/material/Id.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/image/Area.h>
#include <vertical3d/src/scene/image/File.h>
#include <vertical3d/src/scene/image/Frame.h>
#include <vertical3d/src/scene/image/Layer.h>
#include <vertical3d/src/scene/image/Part.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/store/internal/Loaded.h>
#include <vertical3d/src/store/Payload.h>
#include <vertical3d/src/store/Scene.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <initializer_list>
#include <limits>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <utility>

#include <boost/json.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <glm/vec2.hpp>

namespace v3d::editor::store::internal {

namespace {

/**
 * The first version of the tables that holds image files.
 **/
constexpr std::int32_t IMAGE_TABLES = 9;

boost::json::array pair(const glm::uvec2& value) {
    return boost::json::array{ value.x, value.y };
}

/**
 * Read a run of whole numbers of zero or more, each of which a pixel count can be.
 **/
template <std::size_t N>
bool pixels(const boost::json::value& value, glm::uint* const (&out)[N]) {
    if (!value.is_array() || value.as_array().size() != N) {
        return false;
    }
    for (std::size_t index = 0; index < N; index++) {
        const std::int64_t* const number = value.as_array()[index].if_int64();
        if (number == nullptr || *number < 0 || *number > std::numeric_limits<glm::uint>::max()) {
            return false;
        }
        *out[index] = static_cast<glm::uint>(*number);
    }
    return true;
}

/**
 * A row's payload, once its version and its keys are checked.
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
 * The image file one row describes, without its parts.
 **/
std::expected<scene::image::File, v3d::type::Failure> readFile(const std::string& id, std::int64_t version, const std::string& text) {
    scene::image::File file;
    // one id has one text, so two rows cannot hold one file
    const std::optional<v3d::material::Id> named = v3d::material::Id::parse(id);
    if (!named || named->nil() || named->text() != id) {
        return v3d::type::fail("its id is not a UUID in lower case");
    }
    file.id = *named;
    const std::expected<boost::json::object, v3d::type::Failure> payload = parse(version, IMAGE_VERSION, text, { "path", "size", "pixels_per_unit" });
    if (!payload) {
        return std::unexpected(payload.error());
    }
    if (!pixels(payload->at("size"), { &file.size.x, &file.size.y }) || !numbers(payload->at("pixels_per_unit"), 1, &file.pixelsPerUnit)) {
        return v3d::type::fail("its size or its pixels to a unit are not the numbers they should be");
    }
    file.path = word(payload->at("path"));
    return file;
}

/**
 * A whole number of a type, or nothing for a value that is not one it can hold.
 **/
template <typename Number>
std::optional<Number> whole(const boost::json::value& value) {
    const std::int64_t* const number = value.if_int64();
    return number != nullptr && std::in_range<Number>(*number) ? std::optional<Number>(static_cast<Number>(*number)) : std::nullopt;
}

/**
 * The layer of a painted file that a part's payload describes.
 **/
std::expected<scene::image::Layer, v3d::type::Failure> readLayer(const boost::json::value& value) {
    if (!value.is_object()) {
        return v3d::type::fail("its layer is not an object");
    }
    const boost::json::object& fields = value.as_object();
    if (const auto keys = exactly(fields, { "id", "name", "frame", "image", "missing" }); !keys) {
        return std::unexpected(keys.error());
    }
    scene::image::Layer layer;
    layer.id = whole<std::uint32_t>(fields.at("id"));
    if (!layer.id && !fields.at("id").is_null()) {
        return v3d::type::fail("its layer's id is not one a painted file can give");
    }
    const boost::json::array* const frame = fields.at("frame").if_array();
    if (frame == nullptr || frame->size() != 4) {
        return v3d::type::fail("its layer's frame is not four whole numbers");
    }
    const std::optional<glm::int32> left = whole<glm::int32>((*frame)[0]);
    const std::optional<glm::int32> top = whole<glm::int32>((*frame)[1]);
    const std::optional<glm::uint> width = whole<glm::uint>((*frame)[2]);
    const std::optional<glm::uint> height = whole<glm::uint>((*frame)[3]);
    if (!left || !top || !width || !height) {
        return v3d::type::fail("its layer's frame is not four whole numbers");
    }
    layer.frame = { .corner = { *left, *top }, .size = { *width, *height } };
    if (!fields.at("name").is_string() || !fields.at("image").is_string() || !fields.at("missing").is_bool()) {
        return v3d::type::fail("its layer's name and image are not text, or whether it is missing is not a boolean");
    }
    layer.name = word(fields.at("name"));
    layer.image = word(fields.at("image"));
    layer.missing = fields.at("missing").as_bool();
    return layer;
}

/**
 * A layer as readLayer() reads it.
 **/
boost::json::object layerFields(const scene::image::Layer& layer) {
    const scene::image::Frame& frame = layer.frame;
    return { { "id", layer.id ? boost::json::value(*layer.id) : boost::json::value(nullptr) }, { "name", layer.name },
        { "frame", boost::json::array{ frame.corner.x, frame.corner.y, frame.size.x, frame.size.y } }, { "image", layer.image }, { "missing", layer.missing } };
}

/**
 * A part's payload, as readPart() reads it.
 **/
boost::json::object partFields(const scene::image::Part& part) {
    boost::json::object fields{ { "area", nullptr }, { "layer", nullptr } };
    if (part.area) {
        const scene::image::Area& area = *part.area;
        fields["area"] = boost::json::array{ area.corner.x, area.corner.y, area.size.x, area.size.y };
    }
    if (part.layer) {
        fields["layer"] = layerFields(*part.layer);
    }
    return fields;
}

/**
 * The part of an image file one row describes, without its id and its name.
 **/
std::expected<scene::image::Part, v3d::type::Failure> readPart(std::int64_t version, const std::string& text) {
    const std::expected<boost::json::object, v3d::type::Failure> payload = version == 1 ? parse(version, PART_VERSION, text, { "area" })
        : parse(version, PART_VERSION, text, { "area", "layer" });
    if (!payload) {
        return std::unexpected(payload.error());
    }
    scene::image::Part part;
    if (!payload->at("area").is_null()) {
        scene::image::Area area;
        if (!pixels(payload->at("area"), { &area.corner.x, &area.corner.y, &area.size.x, &area.size.y })) {
            return v3d::type::fail("its area is not four whole numbers");
        }
        part.area = area;
    }
    if (version > 1 && !payload->at("layer").is_null()) {
        std::expected<scene::image::Layer, v3d::type::Failure> layer = readLayer(payload->at("layer"));
        if (!layer) {
            return std::unexpected(layer.error());
        }
        part.layer = std::move(*layer);
    }
    return part;
}

/**
 * Add every part a document holds to the file its row names.
 **/
std::expected<void, v3d::type::Failure> loadParts(v3d::database::Database* database, std::int64_t next, std::map<std::string, scene::image::File>* files) {
    v3d::database::Statement rows = database->prepare("SELECT image, id, name, type_version, payload FROM image_parts ORDER BY image, position, id");
    if (!rows.valid()) {
        return v3d::type::fail(database->error());
    }
    std::set<std::int64_t> given;
    v3d::database::Statement::Step step = rows.step();
    for (; step == v3d::database::Statement::Step::Row; step = rows.step()) {
        v3d::database::Columns row(rows);
        const std::string image = row.text();
        const std::int64_t id = row.integer();
        const std::string name = row.text();
        const std::int64_t version = row.integer();
        std::expected<scene::image::Part, v3d::type::Failure> part = readPart(version, row.text());
        const auto file = files->find(image);
        if (file == files->end()) {
            part = v3d::type::fail("its image file is not in the document");
        } else if (part && (id <= 0 || id >= next || !given.insert(id).second)) {
            part = v3d::type::fail("its id is another's, or not one the document has given");
        }
        if (!part) {
            return v3d::type::fail("part " + std::to_string(id) + " of an image file: " + part.error().reason);
        }
        part->id = id;
        part->name = name;
        file->second.parts.push_back(std::move(*part));
    }
    return step == v3d::database::Statement::Step::Failed ? v3d::type::fail(rows.error()) : std::expected<void, v3d::type::Failure>();
}

};  // namespace

/**
 **/
std::expected<void, v3d::type::Failure> loadImages(v3d::database::Database* database, std::int32_t version, Loaded* loaded) {
    if (version < IMAGE_TABLES) {
        return {};
    }
    v3d::database::Statement rows = database->prepare("SELECT id, name, type_version, payload FROM images ORDER BY id");
    if (!rows.valid()) {
        return v3d::type::fail(database->error());
    }
    std::map<std::string, scene::image::File> files;
    v3d::database::Statement::Step step = rows.step();
    for (; step == v3d::database::Statement::Step::Row; step = rows.step()) {
        v3d::database::Columns row(rows);
        const std::string id = row.text();
        const std::string name = row.text();
        const std::int64_t fileVersion = row.integer();
        std::expected<scene::image::File, v3d::type::Failure> file = readFile(id, fileVersion, row.text());
        if (!file) {
            return v3d::type::fail("image file " + name + ": " + file.error().reason);
        }
        file->name = name;
        files[id] = std::move(*file);
    }
    if (step == v3d::database::Statement::Step::Failed) {
        return v3d::type::fail(rows.error());
    }
    if (auto read = loadParts(database, loaded->next, &files); !read) {
        return read;
    }
    for (auto& [id, file] : files) {
        if (auto checked = file.check(); !checked) {
            return v3d::type::fail("image file " + file.name + ": " + checked.error().reason);
        }
        loaded->images.push_back(boost::make_shared<const scene::image::File>(std::move(file)));
    }
    return {};
}

/**
 **/
std::expected<void, v3d::type::Failure> storeImages(v3d::database::Database* database, const scene::Scene& scene,
    const store::Scene::SavedImages& saved, store::Scene::SavedImages* after, store::Scene::Written* written) {
    v3d::database::Statement insert = database->prepare("INSERT INTO images (id, name, type_version, payload) VALUES (?, ?, ?, ?)");
    v3d::database::Statement insertPart = database->prepare(
        "INSERT INTO image_parts (image, id, position, name, type_version, payload) VALUES (?, ?, ?, ?, ?, ?)");
    v3d::database::Statement drop = database->prepare("DELETE FROM images WHERE id = ?");
    if (!insert.valid() || !insertPart.valid() || !drop.valid()) {
        return v3d::type::fail(database->error());
    }
    for (const boost::shared_ptr<const scene::image::File>& file : scene.images()) {
        (*after)[file->id] = file;
        const auto found = saved.find(file->id);
        const bool known = found != saved.end();
        if (known && (found->second == file || *found->second == *file)) {
            continue;
        }
        // a deleted file's row takes its parts with it
        const std::string id = file->id.text();
        if (known && !v3d::database::Binder(&drop).text(id).run()) {
            return v3d::type::fail(drop.error());
        }
        const boost::json::object payload{ { "path", file->path }, { "size", pair(file->size) }, { "pixels_per_unit", file->pixelsPerUnit } };
        if (!v3d::database::Binder(&insert).text(id).text(file->name).integer(IMAGE_VERSION).text(boost::json::serialize(payload)).run()) {
            return v3d::type::fail(insert.error());
        }
        std::int64_t position = 0;
        const bool parts = std::ranges::all_of(file->parts, [&](const scene::image::Part& part) {
            return v3d::database::Binder(&insertPart).text(id).integer(part.id).integer(position++).text(part.name).integer(PART_VERSION)
                .text(boost::json::serialize(partFields(part))).run();
        });
        if (!parts) {
            return v3d::type::fail(insertPart.error());
        }
        written->images++;
    }
    for (const auto& [id, file] : saved) {
        if (!after->contains(id)) {
            if (!v3d::database::Binder(&drop).text(id.text()).run()) {
                return v3d::type::fail(drop.error());
            }
            written->images++;
        }
    }
    return {};
}

};  // namespace v3d::editor::store::internal
