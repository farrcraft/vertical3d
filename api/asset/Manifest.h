/*
 * Vertical3D
 * Copyright(c) 2023 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/asset/kind/Json.h>
#include <api/type/Failure.h>

#include <expected>
#include <string>
#include <string_view>
#include <unordered_map>

#include "Manager.h"

#include <boost/shared_ptr.hpp>

namespace v3d::asset {
/**
 * The JSON documents an app lists in one file, each held under the kind its entry names.
 *
 * The list is {"configs": [{"type": "window", "file": "window.json"}, ...]}. A kind is any
 * name. The library that reads a kind of document declares its name, and an app names kinds of
 * its own the same way.
 **/
class Manifest final {
 public:
    /**
     * Read the list, then load every file it names.
     *
     * @param assets loads the list and each file it names, by the manager's path
     * @param list the name of the list, as "config.json"
     *
     * An entry with an empty kind is refused.
     *
     * @return nothing if every listed file loaded, or why the list was refused: it does not
     *         load, it is not shaped as above, or a file it names does not load. On a failure,
     *         the documents held from an earlier load stay in place.
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> load(Manager& assets, std::string_view list);

    /**
     * @return the document the list names under a kind, or null when it names none
     **/
    boost::shared_ptr<kind::Json> get(std::string_view kind) const;

 private:
    std::unordered_map<std::string, boost::shared_ptr<kind::Json> > documents_;
};
};  // namespace v3d::asset
