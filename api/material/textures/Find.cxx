/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/material/textures/Find.h>

#include <api/colour/Config.h>
#include <api/image/production/Read.h>
#include <api/material/textures/Found.h>
#include <api/material/textures/internal/Grouping.h>
#include <api/material/textures/internal/Names.h>
#include <api/material/textures/internal/Reader.h>
#include <api/material/textures/Preset.h>
#include <api/material/textures/Set.h>
#include <api/type/Failure.h>

#include <algorithm>
#include <expected>
#include <string>
#include <vector>

#include <boost/filesystem/directory.hpp>
#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/system/error_code.hpp>

namespace v3d::material::textures {

namespace {

/** The images directly in a folder, in the order of their names. **/
std::expected<std::vector<boost::filesystem::path>, v3d::type::Failure> imagesIn(const boost::filesystem::path& folder) {
    std::vector<boost::filesystem::path> files;
    boost::system::error_code error;
    for (boost::filesystem::directory_iterator each(folder, error); !error && each != boost::filesystem::directory_iterator(); each.increment(error)) {
        const std::string extension = internal::lowered(each->path().extension().string());
        if (!extension.empty() && v3d::image::production::reads(extension.substr(1))) {
            files.push_back(each->path());
        }
    }
    if (error) {
        return v3d::type::fail(folder.string() + " cannot be read: " + error.message());
    }
    std::ranges::sort(files);
    return files;
}

};  // namespace

std::expected<Found, v3d::type::Failure> find(const boost::filesystem::path& from, const std::vector<Preset>& presets, const v3d::colour::Config& colours) {
    boost::system::error_code error;
    const boost::filesystem::path whole = boost::filesystem::absolute(from).lexically_normal();
    const bool one = boost::filesystem::is_regular_file(whole, error);
    const boost::filesystem::path folder = one ? whole.parent_path() : whole;
    const std::expected<std::vector<boost::filesystem::path>, v3d::type::Failure> files = imagesIn(folder);
    if (!files) {
        return std::unexpected(files.error());
    }
    const internal::Grouping grouping(*files, presets);
    Found found;
    for (internal::Grouping::Group group : grouping.groups()) {
        const auto holds = [&whole](const internal::Grouping::Member& member) { return boost::filesystem::equivalent(member.file, whole); };
        if (one && std::ranges::none_of(group.members, holds)) {
            continue;
        }
        if (group.name.empty()) {
            group.name = folder.filename().string();
        }
        const Set set = internal::Reader(group, colours).read();
        if (set.inputs.empty()) {
            found.notes.append_range(set.notes);
        } else {
            found.sets.push_back(set);
        }
    }
    if (!one) {
        for (const boost::filesystem::path& file : grouping.left()) {
            found.notes.push_back(file.filename().string() + " is left out, because no preset has an image of its name");
        }
    }
    if (found.sets.empty()) {
        std::string reason = whole.string() + (one ? " is in no texture set" : " holds no texture set") + " the presets read";
        for (const std::string& note : found.notes) {
            reason += "; " + note;
        }
        return v3d::type::fail(reason);
    }
    return found;
}

};  // namespace v3d::material::textures
