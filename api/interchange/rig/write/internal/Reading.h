/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/Channel.h>

#include <cstddef>
#include <string>
#include <vector>

#include "Track.h"

namespace v3d::interchange::rig::write::internal {

/**
 * What a clip that is being turned into an animation has given so far.
 **/
struct Reading final {
    /**
     * Why a note leaves out keys that even() refuses.
     **/
    static constexpr const char* UNEVEN = "since their times do not rise from 0 with a value for each";

    std::string keys{};  /**< what a note calls the keys, such as "the clip Walk's keys" **/
    std::vector<Track>* tracks{ nullptr };
    std::vector<std::string>* notes{ nullptr };

    /**
     * Note that some of the clip's keys are left out.
     *
     * @param of what they key
     * @param why the rest of the line, which starts with "since"
     **/
    void leaveOut(const std::string& of, const std::string& why) const;

    /**
     * Add a channel. The last of two that key one thing is the one that plays, so it takes the
     * place of the other. One with a value that is not finite is left out.
     **/
    void add(Track track) const;
};

/**
 * @return whether every number is finite
 **/
bool finite(const std::vector<float>& values);

/**
 * @return whether times are ones a file can hold: there are some, and each comes after the one
 *         before
 **/
bool rising(const std::vector<float>& times);

/**
 * @return how many values a key has: three for a cubic spline, which has its tangents
 **/
std::size_t perKey(v3d::animation::Channel::Interpolation interpolation);

/**
 * A track of values that are held, with nothing in it yet but its times.
 *
 * @param target what it keys
 * @param times the time of each key
 * @param whole whether each value is a whole number
 **/
Track steps(Track::Target target, const std::vector<float>& times, bool whole);

};  // namespace v3d::interchange::rig::write::internal
