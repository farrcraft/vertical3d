/*
 * Vertical3D
 * Copyright(c) 2023 Joshua Farr(josh@farrcraft.com)
 */

#include "Manager.h"

#include <api/asset/loader/Json.h>
#include <api/asset/loader/Text.h>
#include <api/log/Logger.h>
#include <api/type/Failure.h>

#include "Loader.h"

#include <algorithm>
#include <cctype>
#include <stdexcept>
#include <string>
#include <string_view>
#include <typeindex>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/make_shared.hpp>
#include <boost/system/error_code.hpp>

namespace v3d::asset {

namespace {

/**
 * A name's extension as the loaders are registered under it: with the dot, in lower case.
 * A name with no extension gives an empty string.
 **/
std::string extensionOf(std::string_view name) {
    std::string ext = boost::filesystem::path(std::string(name)).extension().string();
    std::transform(ext.begin(), ext.end(), ext.begin(),
        [](unsigned char character) { return static_cast<char>(std::tolower(character)); });
    return ext;
}

/**
 * Why nothing loads a name: the extension no loader is registered for, or that it has none.
 **/
std::string unread(std::string_view name) {
    const std::string ext = extensionOf(name);
    if (ext.empty()) {
        return std::string(name) + " has no extension";
    }
    return "no loader is registered for the extension \"" + ext + "\" of " + std::string(name);
}

};  // namespace

/**
 **/
Manager::Manager(std::string_view path, const boost::shared_ptr<v3d::log::Logger>& logger) :
    Manager(std::vector<std::string>{ std::string(path) }, logger) {
}

/**
 **/
Manager::Manager(const std::vector<std::string>& roots, const boost::shared_ptr<v3d::log::Logger>& logger) :
    roots_(roots.begin(), roots.end()),
    logger_(logger) {
    if (roots_.empty()) {
        throw std::invalid_argument("an asset manager needs a root");
    }
    for (const boost::filesystem::path& root : roots_) {
        logger_->get()->info("Resolving assets under {}", root.string());
    }
    registerLoader(boost::make_shared<loader::Json>(logger_), {".json"});
    registerLoader(boost::make_shared<loader::Text>(logger_), {".txt"});
}

/**
 **/
void Manager::registerLoader(const boost::shared_ptr<Loader>& loader, const std::vector<std::string>& extensions) {
    loaders_[loader->kind()] = loader;
    for (const std::string& extension : extensions) {
        extensions_[extension] = loader;
        kindExtensions_[{ extension, loader->kind() }] = loader;
    }
}

/**
 **/
boost::shared_ptr<Loader> Manager::resolveLoader(std::type_index kind) const {
    auto search = loaders_.find(kind);
    if (search == loaders_.end()) {
        return boost::shared_ptr<Loader>();
    }
    return search->second;
}

/**
 **/
std::string Manager::path(std::string_view name) const {
    const std::string relative(name);
    for (const boost::filesystem::path& root : roots_) {
        const boost::filesystem::path candidate = root / relative;
        boost::system::error_code error;
        if (boost::filesystem::exists(candidate, error)) {
            return candidate.string();
        }
    }
    return (roots_.front() / relative).string();
}

/**
 **/
boost::shared_ptr<Loader> Manager::forExtension(std::string_view name) const {
    auto found = extensions_.find(extensionOf(name));
    if (found == extensions_.end()) {
        return boost::shared_ptr<Loader>();
    }
    return found->second;
}

/**
 **/
boost::shared_ptr<Loader> Manager::forExtension(std::string_view name, std::type_index kind) const {
    auto found = kindExtensions_.find({ extensionOf(name), kind });
    if (found == kindExtensions_.end()) {
        return boost::shared_ptr<Loader>();
    }
    return found->second;
}

/**
 **/
Loaded Manager::load(std::string_view name) {
    const boost::shared_ptr<Loader> loader = forExtension(name);
    if (!loader) {
        return v3d::type::fail(unread(name));
    }
    return loader->load(path(name));
}

/**
 **/
Loaded Manager::load(std::string_view name, std::type_index kind) {
    boost::shared_ptr<Loader> loader = forExtension(name, kind);
    if (!loader) {
        loader = forExtension(name);
    }
    if (!loader) {
        loader = resolveLoader(kind);
    }
    if (!loader) {
        return v3d::type::fail(unread(name) + ", and none for the kind " + kind.name());
    }
    return loader->load(path(name));
}

};  // namespace v3d::asset
