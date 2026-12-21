/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "SpriteSheets.h"

#include <api/asset/File.h>
#include <api/asset/Json.h>
#include <api/log/Logger.h>

#include "SpriteRegion.h"
#include "SpriteSheet.h"

#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include <boost/filesystem.hpp>
#include <boost/json.hpp>

namespace v3d::asset::media {

int SpriteSheets::whole(const boost::json::object& entry, const char* key, int fallback) {
    if (!entry.contains(key) || !entry.at(key).is_number()) {
        return fallback;
    }
    boost::system::error_code error;
    const int value = entry.at(key).to_number<int>(error);
    return error ? fallback : value;
}

std::string SpriteSheets::text(const boost::json::object& entry, const char* key) {
    return v3d::asset::readString(entry, key).value_or(std::string());
}

/**
 **/
SpriteSheets::SpriteSheets(const boost::shared_ptr<v3d::log::Logger>& logger) :
    logger_(logger) {
}

bool SpriteSheets::readSprites(const boost::json::object& entry, SpriteSheet* sheet,
    const boost::shared_ptr<v3d::log::Logger>& logger) {
    if (!entry.contains("sprites") || !entry.at("sprites").is_array()) {
        return true;  // a sheet naming an image and no sprites is empty rather than wrong
    }

    bool understood = true;
    for (const boost::json::value& item : entry.at("sprites").as_array()) {
        if (!item.is_object()) {
            logger->get()->error("Unrecognized sprite in sheet {}", sheet->name());
            understood = false;
            continue;
        }
        const boost::json::object record = item.as_object();
        const std::string named = text(record, "name");
        SpriteRegion region;
        region.x = whole(record, "x", 0);
        region.y = whole(record, "y", 0);
        region.width = whole(record, "width", 0);
        region.height = whole(record, "height", 0);

        if (!sheet->place(named, region)) {
            logger->get()->error("Sprite {} does not fit sheet {}", named, sheet->name());
            understood = false;
        }
    }
    return understood;
}

/**
 **/
bool SpriteSheets::load(const boost::json::object& doc) {
    if (!doc.contains("sheets") || !doc.at("sheets").is_array()) {
        logger_->get()->error("Missing sheets in the sprite config");
        return false;
    }

    bool understood = true;
    std::set<std::string> seen;
    for (const boost::json::value& value : doc.at("sheets").as_array()) {
        if (!value.is_object()) {
            logger_->get()->error("Unrecognized sprite sheet");
            understood = false;
            continue;
        }
        const boost::json::object entry = value.as_object();

        SpriteSheet sheet;
        sheet.name_ = text(entry, "name");
        sheet.image_ = text(entry, "image");
        sheet.width_ = whole(entry, "width", 0);
        sheet.height_ = whole(entry, "height", 0);
        if (sheet.name_.empty() || sheet.image_.empty() || sheet.width_ <= 0 || sheet.height_ <= 0) {
            logger_->get()->error("A sprite sheet needs a name, an image and a size");
            understood = false;
            continue;
        }
        if (entry.contains("premultiplied") && !entry.at("premultiplied").is_bool()) {
            logger_->get()->error("Sprite sheet {} says whether it is premultiplied with something other than true or false", sheet.name_);
            understood = false;
            continue;
        }
        sheet.premultiplied_ = entry.contains("premultiplied") && entry.at("premultiplied").as_bool();

        understood = readSprites(entry, &sheet, logger_) && understood;

        if (!seen.insert(sheet.name_).second) {
            logger_->get()->warn("The sprite config names sheet {} more than once, and the last is kept", sheet.name_);
        }
        if (sheets_.insert_or_assign(sheet.name_, sheet).second) {
            names_.push_back(sheet.name_);
        }
    }
    return understood;
}

/**
 **/
bool SpriteSheets::read(const boost::filesystem::path& document) {
    if (!boost::filesystem::exists(document)) {
        return true;
    }
    const std::optional<std::string> text = v3d::asset::readFile(document.string());
    if (!text) {
        logger_->get()->error("unable to read the sprites document {}", document.string());
        return false;
    }
    boost::system::error_code error;
    const boost::json::value parsed = boost::json::parse(*text, error);
    if (error || !parsed.is_object()) {
        logger_->get()->error("the sprites document {} is not a JSON object", document.string());
        return false;
    }
    return load(parsed.as_object());
}

/**
 **/
SpriteSheet SpriteSheets::get(const std::string& name) const {
    const std::map<std::string, SpriteSheet>::const_iterator found = sheets_.find(name);
    return found == sheets_.end() ? SpriteSheet() : found->second;
}

/**
 **/
bool SpriteSheets::has(const std::string& name) const {
    return sheets_.find(name) != sheets_.end();
}

/**
 **/
const std::vector<std::string>& SpriteSheets::names() const noexcept {
    return names_;
}

/**
 **/
bool SpriteSheets::add(const SpriteSheet& sheet) {
    if (sheet.name().empty() || sheet.image().empty() || sheet.width() <= 0 || sheet.height() <= 0) {
        logger_->get()->error("A sprite sheet needs a name, an image and a size");
        return false;
    }
    if (sheets_.find(sheet.name()) == sheets_.end()) {
        names_.push_back(sheet.name());
    }
    sheets_[sheet.name()] = sheet;
    return true;
}

/**
 **/
boost::json::value SpriteSheets::document() const {
    boost::json::array entries;
    for (const std::string& name : names_) {
        const std::map<std::string, SpriteSheet>::const_iterator found = sheets_.find(name);
        if (found == sheets_.end()) {
            continue;
        }
        const SpriteSheet& sheet = found->second;

        boost::json::array regions;
        for (const std::string& sprite : sheet.sprites()) {
            const SpriteRegion region = sheet.get(sprite);
            boost::json::object record;
            record["name"] = sprite;
            record["x"] = region.x;
            record["y"] = region.y;
            record["width"] = region.width;
            record["height"] = region.height;
            regions.push_back(record);
        }

        boost::json::object entry;
        entry["name"] = sheet.name();
        entry["image"] = sheet.image();
        entry["width"] = sheet.width();
        entry["height"] = sheet.height();
        // a straight sheet leaves the key out, so a document written before premultiplying
        // keeps its lines
        if (sheet.premultiplied()) {
            entry["premultiplied"] = true;
        }
        entry["sprites"] = regions;
        entries.push_back(entry);
    }

    boost::json::object document;
    document["sheets"] = entries;
    return document;
}

};  // namespace v3d::asset::media
