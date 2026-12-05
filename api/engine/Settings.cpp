/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Settings.h"

#include <api/asset/Manager.h>
#include <api/asset/Migration.h>
#include <api/asset/Writer.h>
#include <api/asset/kind/Json.h>
#include <api/log/Logger.h>
#include <api/type/Failure.h>

#include <expected>
#include <optional>
#include <string>

#include "Application.h"

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/system/error_code.hpp>

namespace v3d::engine {

/**
 **/
const int Settings::VERSION = 1;

/**
 **/
Settings::Settings(const std::string& org, const std::string& app,
    const boost::shared_ptr<v3d::log::Logger>& logger) :
    logger_(logger),
    directory_(userPath(org, app)) {
    if (!directory_.empty()) {
        path_ = (boost::filesystem::path(directory_) / DOCUMENT).string();
    }
}

/**
 **/
std::expected<bool, v3d::type::Failure> Settings::load() {
    entries_.clear();
    writable_ = true;
    if (path_.empty() || !boost::filesystem::exists(path_)) {
        return false;
    }

    // through the loader every other document is read with, which says why it could not parse one
    v3d::asset::Manager assets(directory_, logger_);
    const std::expected<boost::shared_ptr<v3d::asset::kind::Json>, v3d::type::Failure> document =
        assets.load<v3d::asset::kind::Json>(DOCUMENT);
    if (!document) {
        return v3d::type::fail(path_ + " is not a settings document: " + document.error().reason);
    }

    // the format has one version, so the migration chain has no steps yet
    boost::json::object root = (*document)->document();
    switch (v3d::asset::readForward(&root, VERSION, {})) {
        case v3d::asset::Reading::Current:
        case v3d::asset::Reading::Migrated:
            break;
        case v3d::asset::Reading::Newer:
            // a later build wrote it; overwriting it would lose everything that build stored
            writable_ = false;
            return v3d::type::fail(path_ + " was written by a later build than this one, which writes version " + std::to_string(VERSION));
        case v3d::asset::Reading::Refused:
            return v3d::type::fail(path_ + " has no version this build can read");
    }

    if (!root.contains(ENTRIES) || !root.at(ENTRIES).is_object()) {
        return v3d::type::fail(path_ + " holds no settings");
    }
    entries_ = root.at(ENTRIES).as_object();
    return true;
}

/**
 **/
std::expected<void, v3d::type::Failure> Settings::save() {
    if (path_.empty()) {
        return v3d::type::fail("the settings are not saved, because the platform gave no place for a user's files");
    }
    if (!writable_) {
        return v3d::type::fail(path_ + " is not overwritten, because a later build wrote it");
    }

    boost::json::object root;
    root[FORMAT] = VERSION;
    root[ENTRIES] = entries_;
    if (std::expected<void, v3d::type::Failure> written = v3d::asset::writeDocument(path_, root); !written) {
        return written;
    }
    return {};
}

/**
 **/
const std::string& Settings::path() const noexcept {
    return path_;
}

/**
 **/
bool Settings::writable() const noexcept {
    return writable_;
}

/**
 **/
const boost::json::value* Settings::find(const std::string& key) const {
    const auto* const entry = entries_.find(key);
    return entry == entries_.end() ? nullptr : &entry->value();
}

/**
 **/
std::optional<std::string> Settings::text(const std::string& key) const {
    const boost::json::value* value = find(key);
    if (value == nullptr || !value->is_string()) {
        return std::nullopt;
    }
    return boost::json::value_to<std::string>(*value);
}

/**
 **/
double Settings::number(const std::string& key, double fallback) const {
    const boost::json::value* value = find(key);
    if (value == nullptr) {
        return fallback;
    }
    boost::system::error_code error;
    const double number = value->to_number<double>(error);
    return error ? fallback : number;
}

/**
 **/
int Settings::integer(const std::string& key, int fallback) const {
    const boost::json::value* value = find(key);
    if (value == nullptr) {
        return fallback;
    }
    // a number too large for an int, or one with a fraction, gives the fallback. It is not
    // rounded
    boost::system::error_code error;
    const int number = value->to_number<int>(error);
    return error ? fallback : number;
}

/**
 **/
bool Settings::flag(const std::string& key, bool fallback) const {
    const boost::json::value* value = find(key);
    if (value == nullptr || !value->is_bool()) {
        return fallback;
    }
    return value->as_bool();
}

/**
 **/
void Settings::set(const std::string& key, const std::string& value) {
    entries_[key] = value;
}

/**
 **/
void Settings::set(const std::string& key, const char* value) {
    entries_[key] = value;
}

/**
 **/
void Settings::set(const std::string& key, double value) {
    entries_[key] = value;
}

/**
 **/
void Settings::set(const std::string& key, int value) {
    entries_[key] = value;
}

/**
 **/
void Settings::set(const std::string& key, bool value) {
    entries_[key] = value;
}

/**
 **/
const boost::json::value* Settings::value(const std::string& key) const {
    return find(key);
}

/**
 **/
void Settings::set(const std::string& key, const boost::json::value& value) {
    entries_[key] = value;
}

/**
 **/
void Settings::clear(const std::string& key) {
    entries_.erase(key);
}

};  // namespace v3d::engine
