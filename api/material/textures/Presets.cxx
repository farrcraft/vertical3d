/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/material/textures/Presets.h>

#include <api/asset/File.h>
#include <api/material/textures/Preset.h>
#include <api/material/textures/internal/Names.h>
#include <api/type/Failure.h>

#include <algorithm>
#include <array>
#include <expected>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "presets/Defaults.inc"

#include <boost/filesystem/directory.hpp>
#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/system/error_code.hpp>

namespace v3d::material::textures {

Presets::Presets() {
    for (const std::string_view text : internal::DEFAULTS) {
        const std::expected<Preset, v3d::type::Failure> preset = parsePreset(text);
        if (!preset) {
            throw std::logic_error("a default texture preset is not sound: " + preset.error().reason);
        }
        defaults_.push_back(*preset);
    }
}

std::vector<std::string> Presets::add(const boost::filesystem::path& directory) {
    std::vector<boost::filesystem::path> files;
    boost::system::error_code error;
    for (boost::filesystem::directory_iterator each(directory, error); !error && each != boost::filesystem::directory_iterator(); each.increment(error)) {
        if (internal::lowered(each->path().extension().string()) == ".json") {
            files.push_back(each->path());
        }
    }
    std::ranges::sort(files);

    std::vector<std::string> faults;
    for (const boost::filesystem::path& file : files) {
        const std::string named = "the texture preset " + file.string() + " is left out: ";
        const std::optional<std::string> text = v3d::asset::readFile(file.string());
        if (!text) {
            faults.push_back(named + "it cannot be read");
            continue;
        }
        const std::expected<Preset, v3d::type::Failure> preset = parsePreset(*text);
        if (!preset) {
            faults.push_back(named + preset.error().reason);
            continue;
        }
        if (std::ranges::contains(added_, preset->name, &Preset::name)) {
            faults.push_back(named + "another has the name " + preset->name);
            continue;
        }
        if (const auto found = std::ranges::find(defaults_, preset->name, &Preset::name); found != defaults_.end()) {
            *found = *preset;
        } else {
            added_.push_back(*preset);
        }
    }
    return faults;
}

const std::vector<Preset>& Presets::defaults() const noexcept {
    return defaults_;
}

const Preset* Presets::named(std::string_view name) const {
    for (const std::vector<Preset>* const held : { &defaults_, &added_ }) {
        if (const auto found = std::ranges::find(*held, name, &Preset::name); found != held->end()) {
            return &*found;
        }
    }
    return nullptr;
}

std::vector<std::string> Presets::names() const {
    std::vector<std::string> names;
    for (const std::vector<Preset>* const held : { &defaults_, &added_ }) {
        for (const Preset& preset : *held) {
            names.push_back(preset.name);
        }
    }
    return names;
}

};  // namespace v3d::material::textures
