/*
 * Vertical3D
 * Copyright(c) 2023 Joshua Farr(josh@farrcraft.com)
 */

#include "Json.h"

#include <api/asset/File.h>
#include <api/asset/Loader.h>
#include <api/asset/kind/Json.h>
#include <api/log/Logger.h>
#include <api/type/Failure.h>

#include <optional>
#include <string>
#include <string_view>

#include <boost/json.hpp>
#include <boost/make_shared.hpp>

namespace v3d::asset::loader {
/**
 **/
Json::Json(const boost::shared_ptr<v3d::log::Logger>& logger) : Loader(typeid(v3d::asset::kind::Json), logger) {
}

/**
 **/
Loaded Json::load(std::string_view name) {
    logger()->get()->info("Looking for json asset at: {}", name);
    const std::optional<std::string> text = readFile(name);
    if (!text) {
        return v3d::type::fail("the json asset " + std::string(name) + " could not be read");
    }
    boost::system::error_code error;
    const boost::json::value document = boost::json::parse(*text, error);
    if (error) {
        return v3d::type::fail(std::string(name) + " is not json: " + error.message());
    }
    if (!document.is_object()) {
        return v3d::type::fail(std::string(name) + " is not a json object: it is some other value");
    }
    return boost::make_shared<v3d::asset::kind::Json>(std::string(name), document.as_object());
}

};  // namespace v3d::asset::loader
