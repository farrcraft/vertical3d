/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/Channel.h>
#include <api/animation/Event.h>
#include <api/animation/constraint/Keys.h>
#include <api/animation/rig/Joint.h>

#include <cstdint>
#include <string>
#include <vector>

#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

namespace v3d::animation::rig {

/**
 * A rig's tracks, sampled at a time into a pose.
 **/
struct Clip final {
    /**
     * A value keyed in time. Each key has one value, or three for a cubic spline: the in
     * tangent, the value and the out tangent, as glTF holds them.
     **/
    template <typename T>
    struct Keys final {
        Channel::Interpolation interpolation{ Channel::Interpolation::Linear };
        std::vector<float> times;  /**< in seconds, rising **/
        std::vector<T> values;
    };

    /**
     * A value held from each key to the next, for what cannot be mixed.
     **/
    template <typename T>
    struct Steps final {
        std::vector<float> times;  /**< in seconds, rising **/
        std::vector<T> values;     /**< one for each time **/
    };

    /**
     * One part of a joint's transform, keyed.
     **/
    struct JointChannel final {
        enum class Path : std::uint8_t {
            Translation,
            Rotation,  /**< in x, in radians. Two keys are mixed as they are, so a turn past half a circle is kept **/
            Scale,
            Shear
        };

        std::uint16_t joint{ 0 };
        Path path{ Path::Translation };
        Keys<glm::vec2> keys;
    };

    /**
     * What a joint inherits, keyed.
     **/
    struct InheritTrack final {
        std::uint16_t joint{ 0 };
        Steps<Joint::Inherit> keys;
    };

    /**
     * A slot's colour or dark colour, keyed. A dark colour is held in rgb.
     **/
    struct ColourChannel final {
        enum class Path : std::uint8_t {
            Colour,
            Dark
        };

        std::uint16_t slot{ 0 };
        Path path{ Path::Colour };
        Keys<glm::vec4> keys;
    };

    /**
     * Which attachment a slot shows, keyed by the index into its names, or -1 for none.
     **/
    struct AttachmentTrack final {
        std::uint16_t slot{ 0 };
        Steps<std::int32_t> keys;
    };

    /**
     * The weights of a mesh's targets while a slot shows it, keyed.
     **/
    struct DeformChannel final {
        std::uint16_t slot{ 0 };
        std::uint32_t attachment{ 0 };  /**< the mesh, an index into the rig's attachments **/
        Channel::Interpolation interpolation{ Channel::Interpolation::Linear };
        std::vector<float> times;       /**< in seconds, rising **/

        /**
         * A weight for each of the mesh's targets at each key, or three such runs a key for a
         * cubic spline: the in tangents, the weights and the out tangents.
         **/
        std::vector<float> weights;
    };

    /**
     * Which image of its sequence an attachment shows while a slot shows it, keyed.
     **/
    struct SequenceTrack final {
        /**
         * How a sequence's images are shown from a key on.
         **/
        enum class Mode : std::uint8_t {
            Hold,             /**< the key's image **/
            Once,             /**< forward from the key's image, stopping at the last **/
            Loop,             /**< forward, wrapping **/
            Pingpong,         /**< forward then back **/
            OnceReverse,      /**< back from the key's image, stopping at the first **/
            LoopReverse,      /**< back, wrapping **/
            PingpongReverse   /**< back then forward **/
        };

        /**
         * One key: how the images run from it, and where they start.
         **/
        struct Key final {
            Mode mode{ Mode::Hold };
            std::uint32_t image{ 0 };  /**< the index into the attachment's images to start from **/
            float delay{ 0.0F };       /**< the seconds each image is shown for **/
        };

        std::uint16_t slot{ 0 };
        std::uint32_t attachment{ 0 };  /**< an index into the rig's attachments **/
        Steps<Key> keys;
    };

    std::string name;
    float duration{ 0.0F };  /**< the last key of any track, constraint or event **/
    std::vector<JointChannel> joints;
    std::vector<InheritTrack> inherits;
    std::vector<ColourChannel> colours;
    std::vector<AttachmentTrack> attachments;
    std::vector<DeformChannel> deforms;
    std::vector<SequenceTrack> sequences;

    /**
     * The order the slots are drawn in, keyed. Each key lists every slot once, the back first.
     * An empty key is the setup order.
     **/
    Steps<std::vector<std::uint16_t>> order;

    std::vector<Event::Key> events{};  /**< in the order of their times, each naming one of the rig's events **/
    animation::constraint::Keys constraints{};  /**< the values of the rig's constraints, keyed **/
};

};  // namespace v3d::animation::rig
