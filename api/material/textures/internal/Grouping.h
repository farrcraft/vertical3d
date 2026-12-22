/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/material/textures/Preset.h>
#include <api/material/textures/internal/Names.h>

#include <cstddef>
#include <map>
#include <string>
#include <vector>

#include <boost/filesystem/path.hpp>

namespace v3d::material::textures::internal {

/**
 * Parts a folder's images into sets by their names, each set by the preset that places the most of
 * its files.
 *
 * The set with the most files is taken first, whichever preset gives it, and its files are then in
 * no other. One preset may read a coat's roughness as the roughness of a set of its own, and the
 * file still stays with the larger set another preset gives.
 **/
class Grouping final {
 public:
    /** One image of a set, and where its name places it. **/
    struct Member {
        boost::filesystem::path file {};
        Names::Place place {};
    };

    /** One set: its name, the preset that reads it and its images, in the order of their names. **/
    struct Group {
        std::string name {};
        const Preset* preset = nullptr;
        std::vector<Member> members {};
    };

    /**
     * @param files images of one folder, in the order of their names
     * @param presets the presets in turn, which the groups refer to
     **/
    Grouping(const std::vector<boost::filesystem::path>& files, const std::vector<Preset>& presets);

    /** The sets, in the order of their names. **/
    const std::vector<Group>& groups() const noexcept;

    /** The images no preset places. **/
    const std::vector<boost::filesystem::path>& left() const noexcept;

 private:
    /** A set one preset would make: its members, by their place among the files. **/
    struct Candidate {
        const Preset* preset = nullptr;
        std::map<std::size_t, Names::Place> members {};
    };

    std::vector<Group> groups_;
    std::vector<boost::filesystem::path> left_;
};

};  // namespace v3d::material::textures::internal
