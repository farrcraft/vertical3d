/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "HeldImages.h"

#include <api/asset/File.h>
#include <api/asset/Writer.h>
#include <api/interchange/Image.h>
#include <api/material/Constant.h>
#include <api/material/Input.h>
#include <api/material/Material.h>
#include <api/material/Texture.h>
#include <api/material/Type.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/look/EachInput.h>

#include <expected>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <variant>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/system/error_code.hpp>

namespace v3d::editor::document {

namespace {

/** Give each file a material's inputs name to a function, which may change it. **/
void eachFile(std::vector<v3d::material::Material>* materials, const std::function<void(std::string*)>& file) {
    for (v3d::material::Material& material : *materials) {
        scene::look::eachInput(&material, [&file](const std::string& /*definition*/, const std::string& /*name*/, v3d::material::Input* input) {
            if (auto* const texture = std::get_if<v3d::material::Texture>(input)) {
                file(&texture->file);
            } else if (auto* const constant = std::get_if<v3d::material::Constant>(input); constant != nullptr && constant->type == v3d::material::Type::Filename) {
                if (auto* const named = std::get_if<std::string>(&constant->value)) {
                    file(named);
                }
            }
            return true;
        });
    }
}

/** Write an image into a folder, or find it there. **/
std::expected<boost::filesystem::path, v3d::type::Failure> keep(const v3d::interchange::Image& image, const boost::filesystem::path& folder) {
    const boost::filesystem::path named(image.name);
    boost::filesystem::path file = folder / named;
    boost::system::error_code error;
    for (int count = 1; boost::filesystem::exists(file, error); count++) {
        if (v3d::asset::readFile(file.string()) == image.bytes) {
            return file;
        }
        file = folder / (named.stem().string() + "_" + std::to_string(count) + named.extension().string());
    }
    if (const std::expected<void, v3d::type::Failure> written = v3d::asset::writeFile(file, image.bytes); !written) {
        return std::unexpected(written.error());
    }
    return file;
}

};  // namespace

/**
 **/
std::expected<void, v3d::type::Failure> keepImages(const std::vector<v3d::interchange::Image>& images,
    const boost::filesystem::path& folder, std::vector<v3d::material::Material>* materials) {
    std::set<std::string> named;
    eachFile(materials, [&named](const std::string* file) { named.insert(*file); });
    const boost::filesystem::path whole = boost::filesystem::absolute(folder).lexically_normal();
    std::map<std::string, std::string> kept;
    for (const v3d::interchange::Image& image : images) {
        if (!named.contains(image.name)) {
            continue;
        }
        if (kept.empty()) {
            boost::system::error_code error;
            boost::filesystem::create_directories(whole, error);
            if (error) {
                return v3d::type::fail(whole.generic_string() + " could not be made: " + error.message());
            }
        }
        const std::expected<boost::filesystem::path, v3d::type::Failure> file = keep(image, whole);
        if (!file) {
            return std::unexpected(file.error());
        }
        kept.emplace(image.name, file->generic_string());
    }
    eachFile(materials, [&kept](std::string* file) {
        if (const auto found = kept.find(*file); found != kept.end()) {
            *file = found->second;
        }
    });
    return {};
}

};  // namespace v3d::editor::document
