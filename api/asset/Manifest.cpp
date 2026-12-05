/*
 * Vertical3D
 * Copyright(c) 2022 Joshua Farr(josh@farrcraft.com)
 */

#include "Manifest.h"

#include <api/asset/kind/Json.h>
#include <api/type/Failure.h>

#include "Json.h"
#include "Manager.h"

#include <expected>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>

namespace v3d::asset {

/**
 **/
std::expected<void, v3d::type::Failure> Manifest::load(Manager& assets, std::string_view list) {
    const std::string named(list);
    const std::expected<boost::shared_ptr<kind::Json>, v3d::type::Failure> manifest = assets.load<kind::Json>(list);
    if (!manifest) {
        return std::unexpected(manifest.error());
    }
    auto const doc = (*manifest)->document();
    // boost::json's at() and as_*() throw, so every call below follows a contains() or a type
    // check. A list this function cannot read returns its reason, never an exception.
    if (!doc.contains("configs")) {
        return v3d::type::fail(named + " has no configs");
    }
    auto const configs = doc.at("configs");
    if (!configs.is_array()) {
        return v3d::type::fail("the configs in " + named + " are not an array");
    }
    // collected here and stored only once every entry has loaded, so a failed load stores
    // nothing
    std::unordered_map<std::string, boost::shared_ptr<kind::Json> > read;
    auto const items = configs.as_array();
    const auto* it = items.begin();
    for (; it != items.end(); ++it) {
        if (!it->is_object()) {
            return v3d::type::fail("an entry in " + named + " is not an object");
        }
        auto const entry = it->as_object();
        if (!entry.contains("type") || !entry.contains("file")) {
            return v3d::type::fail("an entry in " + named + " needs both a type and a file");
        }
        const std::optional<std::string> type = readString(entry, "type");
        const std::optional<std::string> file = readString(entry, "file");
        if (!type || !file) {
            return v3d::type::fail("an entry in " + named + " gives a type or a file that is not a string");
        }
        if (type->empty()) {
            return v3d::type::fail("the entry in " + named + " for " + *file + " has an empty type");
        }
        const std::expected<boost::shared_ptr<kind::Json>, v3d::type::Failure> asset = assets.load<kind::Json>(*file);
        if (!asset) {
            return v3d::type::fail(named + " names " + *file + ", which could not be loaded: " + asset.error().reason);
        }
        read[*type] = *asset;
    }
    documents_ = std::move(read);
    return {};
}

/**
 **/
boost::shared_ptr<kind::Json> Manifest::get(std::string_view kind) const {
    auto entry = documents_.find(std::string(kind));
    if (entry == documents_.end()) {
        return boost::shared_ptr<kind::Json>();
    }
    return entry->second;
}

};  // namespace v3d::asset
