/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Materials.h"

#include <api/database/Binder.h>
#include <api/database/Columns.h>
#include <api/database/Database.h>
#include <api/database/Statement.h>
#include <api/material/Id.h>
#include <api/material/Material.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/store/internal/Loaded.h>
#include <vertical3d/src/store/codec/MaterialCodec.h>
#include <vertical3d/src/store/Scene.h>

#include <cstdint>
#include <expected>
#include <optional>
#include <string>
#include <utility>

#include <boost/json.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::editor::store::internal {

namespace {

/**
 * The first version of the tables that holds materials.
 **/
constexpr std::int32_t MATERIAL_TABLE = 7;

/**
 * A material's payload, from its text.
 **/
std::expected<v3d::material::Material, v3d::type::Failure> decode(std::int64_t version, const std::string& text) {
    boost::system::error_code error;
    const boost::json::value parsed = boost::json::parse(text, error);
    if (error || !parsed.is_object()) {
        return v3d::type::fail("its payload is not an object");
    }
    return codec::MaterialCodec::decode(version, parsed.as_object());
}

/**
 * A material's payload as text, which reads back as the material.
 **/
std::expected<std::string, v3d::type::Failure> encode(const v3d::material::Material& material) {
    std::string text = boost::json::serialize(codec::MaterialCodec::encode(material));
    std::expected<v3d::material::Material, v3d::type::Failure> read = decode(codec::MaterialCodec::VERSION, text);
    if (!read) {
        return std::unexpected(std::move(read.error()));
    }
    read->id = material.id;
    read->name = material.name;
    if (*read != material) {
        return v3d::type::fail("it does not read back as it is");
    }
    return text;
}

};  // namespace

/**
 **/
std::expected<void, v3d::type::Failure> loadMaterials(v3d::database::Database* database, std::int32_t version, Loaded* loaded) {
    if (version < MATERIAL_TABLE) {
        return {};
    }
    v3d::database::Statement rows = database->prepare("SELECT id, name, type_version, payload FROM materials ORDER BY name, id");
    if (!rows.valid()) {
        return v3d::type::fail(database->error());
    }
    v3d::database::Statement::Step step = rows.step();
    for (; step == v3d::database::Statement::Step::Row; step = rows.step()) {
        v3d::database::Columns row(rows);
        const std::string text = row.text();
        const std::string name = row.text();
        const std::int64_t materialVersion = row.integer();
        const std::string payload = row.text();
        // one id has one text, so two rows cannot hold one material
        const std::optional<v3d::material::Id> id = v3d::material::Id::parse(text);
        if (!id || id->nil() || id->text() != text) {
            return v3d::type::fail("material " + name + ": its id is not a UUID in lower case");
        }
        std::expected<v3d::material::Material, v3d::type::Failure> material = decode(materialVersion, payload);
        if (!material) {
            return v3d::type::fail("material " + name + ": " + material.error().reason);
        }
        material->id = *id;
        material->name = name;
        loaded->records.material(*id);
        loaded->materials.push_back(boost::make_shared<const v3d::material::Material>(std::move(*material)));
    }
    if (step == v3d::database::Statement::Step::Failed) {
        return v3d::type::fail(rows.error());
    }
    return {};
}

/**
 **/
std::expected<void, v3d::type::Failure> storeMaterials(v3d::database::Database* database, const scene::Scene& scene,
    const store::Scene::SavedMaterials& saved, store::Scene::SavedMaterials* after, store::Scene::Written* written) {
    v3d::database::Statement upsert = database->prepare(
        "INSERT OR REPLACE INTO materials (id, name, type_version, payload) VALUES (?, ?, ?, ?)");
    v3d::database::Statement drop = database->prepare("DELETE FROM materials WHERE id = ?");
    if (!upsert.valid() || !drop.valid()) {
        return v3d::type::fail(database->error());
    }
    for (const boost::shared_ptr<const v3d::material::Material>& material : scene.materials()) {
        (*after)[material->id] = material;
        const auto found = saved.find(material->id);
        if (found != saved.end() && (found->second == material || *found->second == *material)) {
            continue;
        }
        const std::expected<std::string, v3d::type::Failure> payload = encode(*material);
        if (!payload) {
            return v3d::type::fail("material " + material->name + ": " + payload.error().reason);
        }
        if (!v3d::database::Binder(&upsert).text(material->id.text()).text(material->name).integer(codec::MaterialCodec::VERSION).text(*payload).run()) {
            return v3d::type::fail(upsert.error());
        }
        written->materials++;
    }
    for (const auto& [id, material] : saved) {
        if (!after->contains(id)) {
            if (!v3d::database::Binder(&drop).text(id.text()).run()) {
                return v3d::type::fail(drop.error());
            }
            written->materials++;
        }
    }
    return {};
}

};  // namespace v3d::editor::store::internal
