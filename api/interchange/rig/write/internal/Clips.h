/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/Channel.h>
#include <api/animation/rig/Clip.h>
#include <api/animation/rig/Rig.h>
#include <api/interchange/Scene.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "Constraints.h"
#include "Part.h"
#include "Played.h"
#include "Setup.h"
#include "Track.h"

#include <boost/json.hpp>

namespace v3d::interchange::rig::write::internal {

/**
 * Turns a figure's clips into the channels of animations. One is for one figure, and reads any
 * number of its clips.
 **/
class Clips final {
 public:
    /**
     * What a clip's keys are for. All of it outlives this.
     **/
    struct Source final {
        const Scene& scene;
        const v3d::animation::rig::Rig& rig;
        const Setup& setup;
        const std::vector<Part>& parts;
        std::size_t index{ 0 };  /**< the rig's place among those of the file **/
        bool events{ true };     /**< whether the rig's events are written **/
    };

    explicit Clips(const Source& source);

    /**
     * @param clip the clip
     * @param constraints the constraints that are written
     * @param notes gains a line for each part of the clip that is left out
     * @return the clip as an animation holds it
     **/
    Played played(const v3d::animation::rig::Clip& clip, const Constraints& constraints, std::vector<std::string>* notes) const;

 private:
    /**
     * What the clip being read has given so far.
     **/
    struct Reading final {
        const std::string& clip;
        std::vector<Track>* tracks;
        std::vector<std::string>* notes;

        /**
         * Note that some of the clip's keys are left out.
         **/
        void leaveOut(const std::string& keys, const std::string& why) const;

        /**
         * Add a channel. The last of two that key one thing is the one that plays, so it takes the
         * place of the other.
         **/
        void add(Track track) const;
    };

    /**
     * The pointer to something of the rig in V3D_rig.
     **/
    std::string pointer(const std::string& path) const;

    void joints(const v3d::animation::rig::Clip& clip, const Reading& reading) const;
    void inherits(const v3d::animation::rig::Clip& clip, const Reading& reading) const;
    void colours(const v3d::animation::rig::Clip& clip, const Reading& reading) const;
    void attachments(const v3d::animation::rig::Clip& clip, const Reading& reading) const;

    /**
     * Which attachment a slot shows, as the visibility of a node for each name.
     **/
    void attachment(const v3d::animation::rig::Clip::AttachmentTrack& track, const Reading& reading) const;

    /**
     * The meshes a slot shows that deform keys bend: the one they key, and each that is linked to
     * it and written as a mesh of its own.
     **/
    std::vector<Part> bentBy(const v3d::animation::rig::Clip::DeformChannel& channel) const;
    void deforms(const v3d::animation::rig::Clip& clip, const Reading& reading) const;
    void sequences(const v3d::animation::rig::Clip& clip, const Reading& reading) const;
    void order(const v3d::animation::rig::Clip& clip, const Reading& reading) const;
    void constraints(const v3d::animation::rig::Clip& clip, const Constraints& written, const Reading& reading) const;
    void switches(const v3d::animation::rig::Clip& clip, const Constraints& written, const Reading& reading) const;

    /**
     * The event keys and the resets of a clip.
     **/
    boost::json::object moments(const v3d::animation::rig::Clip& clip, const Constraints& written, const Reading& reading) const;

    /**
     * What a note calls a slot.
     **/
    std::string slotNamed(std::uint16_t slot) const;

    Source source_;
};

};  // namespace v3d::interchange::rig::write::internal
