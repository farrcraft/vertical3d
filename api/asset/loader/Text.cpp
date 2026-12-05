/*
 * Vertical3D
 * Copyright(c) 2023 Joshua Farr(josh@farrcraft.com)
 */

#include "Text.h"

#include <api/asset/File.h>
#include <api/asset/Loader.h>
#include <api/asset/kind/Text.h>
#include <api/log/Logger.h>
#include <api/type/Failure.h>

#include <optional>
#include <string>
#include <string_view>

#include <boost/make_shared.hpp>

namespace v3d::asset::loader {

/**
 **/
Text::Text(const boost::shared_ptr<v3d::log::Logger>& logger) : Loader(typeid(v3d::asset::kind::Text), logger) {
}

/**
 **/
Loaded Text::load(std::string_view name) {
    const std::optional<std::string> content = readFile(name);
    if (!content) {
        return v3d::type::fail("the text asset " + std::string(name) + " could not be read");
    }
    return boost::make_shared<v3d::asset::kind::Text>(std::string(name), *content);
}
};  // namespace v3d::asset::loader
