/*
 * Vertical3D
 * Copyright(c) 2023 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/log/Logger.h>
#include <api/type/Failure.h>

#include <expected>
#include <map>
#include <string>
#include <string_view>
#include <typeindex>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <vector>

#include "Asset.h"
#include "Loader.h"

#include <boost/filesystem.hpp>
#include <boost/pointer_cast.hpp>

/**
 * Finds files under a data directory and loads them through the loaders registered for their
 * extensions. Also holds the manifest an app lists its documents in, atomic file writes and
 * document migration.
 **/
namespace v3d::asset {
/**
 * The Asset Manager provides an access point for mapping and loading assets
 * under one or more roots.
 *
 * A name is resolved against each root in order, and the first root that holds the file wins.
 * A name no root holds resolves against the first, so the failure names a path in it.
 *
 * It loads the kinds a loader has been registered for. A manager starts with the document
 * loaders, Json and Text. The loaders for pictures and models are in api/asset/media, and the
 * loader for sound is in api/audio. An app calls the registerLoaders() of each kind it reads,
 * and nothing registers them for it.
 *
 * A file's extension picks its loader. Several loaders, each of another kind, can read one
 * extension: a caller that names a kind gets the one of that kind, and a caller that names none
 * gets the one registered last. A caller that names a kind no loader of the extension produces is
 * refused, and a file whose extension no loader reads is loaded by the loader registered for the
 * kind named.
 *
 * **Every way of loading reports a failure the same way: it returns the reason.** That covers a
 * missing file, a file that does not decode, a kind with no registered loader, an unregistered
 * extension and an asset of another kind. The reason for an unregistered extension names the
 * extension. An asset returned is never null.
 **/
class Manager final {
 public:
    /**
     * @param path the one root names resolve against
     * @param logger where the roots resolved against are described
     **/
    Manager(std::string_view path, const boost::shared_ptr<v3d::log::Logger>& logger);

    /**
     * @param roots the roots names resolve against, searched in order. There is at least one
     * @param logger where the roots resolved against are described
     **/
    Manager(const std::vector<std::string>& roots, const boost::shared_ptr<v3d::log::Logger>& logger);

    /**
     * Load an asset through the loader registered for its extension.
     *
     * @return the asset, or why it was not loaded
     **/
    [[nodiscard]] Loaded load(std::string_view name);

    /**
     * Load an asset as the kind the caller holds it as, through the loader of that kind
     * registered for its extension, or else the one registered last for the extension.
     *
     * @return the asset, or why it was not loaded. A file that loads as a kind other than T is
     *         refused with a reason that says so, so it does not look like a missing file
     **/
    template <typename T>
    [[nodiscard]] std::expected<boost::shared_ptr<T>, v3d::type::Failure> load(std::string_view name) {
        return as<T>(load(name, typeid(T)), name);
    }

    /**
     * Load through a loader for the kind it produces, and resolve a file to it by any of the
     * extensions given. A second loader of the same kind replaces the first for a file whose
     * extension no loader reads, and an extension registered again moves to the new loader for a
     * caller that names no kind. A loader of another kind keeps the extension for a caller that
     * names its kind.
     *
     * @param loader the loader, shared with the manager
     * @param extensions with the dot and in lower case, as ".png"; a file's own extension is
     *        lowered before it is looked up
     **/
    void registerLoader(const boost::shared_ptr<Loader>& loader, const std::vector<std::string>& extensions);

    /**
     * @return the loader registered last for a kind, or null
     **/
    boost::shared_ptr<Loader> resolveLoader(std::type_index kind) const;

    /**
     * @return the loader registered last for kind T, or null
     **/
    template <typename T>
    boost::shared_ptr<Loader> resolveLoader() const {
        return resolveLoader(typeid(T));
    }

    /**
     * The path a name resolves to, for a caller that opens the file itself instead of loading
     * it as an asset.
     *
     * @param name the file, relative to a root
     * @return the file under the first root that holds it, or under the first root when none does
     **/
    std::string path(std::string_view name) const;

 private:
    /**
     * Load through the loader of the kind for the extension, else the extension's last, else the
     * kind's when no loader reads the extension.
     **/
    Loaded load(std::string_view name, std::type_index kind);

    /**
     * @return the loader registered for the extension of a name, or null
     **/
    boost::shared_ptr<Loader> forExtension(std::string_view name) const;

    /**
     * @return the loader of a kind registered for the extension of a name, or null
     **/
    boost::shared_ptr<Loader> forExtension(std::string_view name, std::type_index kind) const;

    /**
     * @return the asset as a T, or why not: it did not load, or it is of another kind
     **/
    template <typename T>
    static std::expected<boost::shared_ptr<T>, v3d::type::Failure> as(const Loaded& loaded, std::string_view name) {
        if (!loaded) {
            return std::unexpected(loaded.error());
        }
        boost::shared_ptr<T> held = boost::dynamic_pointer_cast<T>(*loaded);
        if (!held) {
            return v3d::type::fail(std::string(name) + " loaded, and is not the " + typeid(T).name() + " it was asked for");
        }
        return held;
    }

    std::vector<boost::filesystem::path> roots_;
    std::unordered_map<std::type_index, boost::shared_ptr<Loader>> loaders_;
    std::unordered_map<std::string, boost::shared_ptr<Loader>> extensions_;  /**< the last registered for each **/
    std::map<std::pair<std::string, std::type_index>, boost::shared_ptr<Loader>> kindExtensions_;
    boost::shared_ptr<v3d::log::Logger> logger_;
};

};  // namespace v3d::asset
