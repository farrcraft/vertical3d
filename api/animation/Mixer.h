/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/constraint/Keys.h>
#include <api/animation/rig/Clip.h>

#include "Clip.h"
#include "Curve.h"
#include "Event.h"
#include "Fades.h"
#include "Pose.h"

#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::animation {

/**
 * Plays several clips on one figure at once, on layers applied from lowest to highest.
 *
 * Each layer plays one clip at a time, fades from it into the next, and can queue clips to follow.
 * A clip changes only the joints it keys, so what the layers below it do shows through the rest.
 *
 * A clip is an index into the model's clips. The mixer holds no clip and no pose, only where each
 * clip stands, so many figures play one set of clips. sample() writes the pose. The mixer is a
 * value, and a copy of it plays on separately.
 *
 * The game chooses which clip plays, and when.
 **/
class Mixer final {
 public:
    /**
     * The clip value of an empty entry, which moves nothing. A layer playing it shows the layers
     * below it, and the lowest layer shows the rest pose.
     **/
    static constexpr uint32_t none = std::numeric_limits<uint32_t>::max();

    /**
     * A weight for each joint, in the skeleton's order. A joint past its end has a weight of 0. A
     * constraint is weighed as the first joint it poses.
     **/
    using Mask = std::vector<float>;

    /**
     * What to play and how.
     **/
    struct Start final {
        uint32_t clip = none;

        /**
         * The part of the clip that plays, in seconds into it. The end is usually the clip's
         * duration. A part shorter than a millisecond is a still pose.
         **/
        float begin = 0.0F;
        float end = 0.0F;

        /** Whether the clip starts again at its end, or holds it. **/
        bool loops = false;

        /** How much of the clip shows over the layers below, from 0 to 1. **/
        float weight = 1.0F;

        /** Seconds of the clip played in a second. One below 0 or not finite is 0. **/
        float speed = 1.0F;

        /**
         * Whether the clip is added to the layers below. What is added is the clip's change from
         * its pose at begin.
         **/
        bool adds = false;

        /** The joints the clip moves, or null for every joint it keys. **/
        boost::shared_ptr<const Mask> mask{};

        /** The seconds the fade in takes. Without one, the mixer's Fades give it. **/
        std::optional<float> fade{};

        /**
         * The share of the fade that is done, by the part of its time that has passed. Both run
         * from 0 to 1, so the curve is keyed 0 at frame 0 and 1 at frame 1. Null is the easing of
         * the mixer's Fades.
         **/
        boost::shared_ptr<const Curve> easing{};

        /**
         * How far the clip still reports its event keys while it is faded from: while the share of
         * the entries above it is below this. 0 reports none, and 1 reports them until it ends. The
         * clip a layer is playing reports every key.
         **/
        float eventThreshold = 0.0F;

        /**
         * How far a rig's clip keeps its attachments and their sequences while it is faded from,
         * and how far it keeps its draw order. Each holds while the share of the entries above it
         * is below its threshold. At 0 the clip fading in gives them at once, and at 1 this one
         * gives them until it ends. A skeleton has neither.
         **/
        float attachmentThreshold = 0.0F;
        float drawOrderThreshold = 0.0F;

        /** Whether play() starts the clip again when the layer is already playing it. **/
        bool restart = false;
    };

    /**
     * One clip playing on a layer.
     **/
    struct Entry final {
        uint32_t id = 0;    /**< unique in its mixer **/
        uint32_t clip = none;
        float begin = 0.0F;
        float length = 0.0F;    /**< seconds of the clip that play, 0 for a still pose **/
        float time = 0.0F;      /**< seconds past begin. A looping entry's is wrapped into its length **/
        uint32_t completed = 0; /**< how many times it has reached its end **/
        bool opened = false;    /**< whether it has passed the event keys at its begin, in the loop it is on **/
        bool loops = false;
        float weight = 1.0F;
        float speed = 1.0F;
        bool adds = false;
        boost::shared_ptr<const Mask> mask{};
        float fade = 0.0F;      /**< the seconds its fade in takes, 0 when it had none **/
        float faded = 0.0F;     /**< the seconds of the fade that have passed **/
        boost::shared_ptr<const Curve> easing{};
        float eventThreshold = 0.0F;    /**< as Start::eventThreshold **/
        float attachmentThreshold = 0.0F;   /**< as Start::attachmentThreshold **/
        float drawOrderThreshold = 0.0F;    /**< as Start::drawOrderThreshold **/

        /**
         * @param ahead reads the share the entry will have after this many more seconds
         * @return how much of the layer is this entry rather than the ones before it, from 0 to 1,
         *         eased
         **/
        float share(float ahead = 0.0F) const;
    };

    /**
     * A clip waiting for the one before it.
     **/
    struct Queued final {
        uint32_t id = 0;
        Start start{};
        float delay = 0.0F;     /**< the seconds left to wait, counted once the clip before has ended **/
        bool released = false;  /**< whether the clip before has reached its end **/
    };

    /**
     * What one layer plays.
     **/
    struct Layer final {
        /**
         * Oldest first. The last is the one playing, and those before it are being faded from. An
         * entry that has faded in covers every one before it, so those leave.
         **/
        std::vector<Entry> entries{};
        std::vector<Queued> queued{};   /**< in the order they will start **/

        /**
         * @return the entries that show, oldest first: the newest that has faded in, and those
         *         after it
         **/
        std::span<const Entry> showing() const;
    };

    /**
     * Something that happened to an entry, or an event its clip keys.
     **/
    struct Notice final {
        enum class Kind : std::uint8_t {
            Started,      /**< it began to play **/
            Interrupted,  /**< another entry started after it on its layer **/
            Ended,        /**< it stopped playing, as an entry above it had faded in **/
            Completed,    /**< it reached its end, listed for each loop **/
            Fired,        /**< it passed an event key, listed for each loop **/
            Reset         /**< it passed a key that puts springs at rest, listed for each loop **/
        };

        Kind kind = Kind::Started;
        std::size_t layer = 0;
        uint32_t entry = 0;     /**< the entry's id **/
        uint32_t clip = none;
        float at = 0.0F;        /**< seconds into the step **/
        std::size_t key = 0;    /**< for Fired, the key's place in the clip's events, and for Reset in its resets **/
        uint32_t event = 0;     /**< for Fired, the event the key names **/
    };

    /**
     * A mixer whose changes are cuts, unless an entry gives its own fade.
     **/
    Mixer();

    /**
     * @param fades how long each change of clip takes, or null for cuts
     **/
    explicit Mixer(const boost::shared_ptr<const Fades>& fades);

    /**
     * Start a clip on a layer now, fading from what the layer plays, and drop what was queued.
     *
     * Playing the clip the layer is already playing changes nothing, unless Start::restart is set,
     * so a game can call this every step. The first entry on a layer has nothing to fade from, and
     * starts at its full weight. Play an empty entry first to fade it in.
     *
     * @param layer counted from 0, the lowest. The layers up to it are made when it is first used
     * @param start the clip and how it plays
     * @return the id of the entry that plays
     **/
    uint32_t play(std::size_t layer, const Start& start);

    /**
     * Start a clip once every clip already on the layer has played: when the last of them reaches
     * its end, or the end of the loop it is then on, and after a delay.
     *
     * An empty entry, a still pose and a layer that plays nothing are at their end already, as is
     * a clip that holds its last pose. The delay then counts from the next step.
     *
     * @param layer as play() takes it
     * @param start the clip and how it plays. Start::restart changes nothing here
     * @param delay in seconds. One that is negative or not finite is 0
     * @return the id the entry will have
     **/
    uint32_t queue(std::size_t layer, const Start& start, float delay = 0.0F);

    /**
     * Change the weight of the entry a layer is playing.
     **/
    void weight(std::size_t layer, float value);

    /**
     * Change the speed of the entry a layer is playing.
     **/
    void speed(std::size_t layer, float value);

    /**
     * Move every layer on. A clip that ends or a fade that finishes within the step does so at its
     * own time, and a queued clip plays what is left of the step. Call it from simulate().
     *
     * An entry passes the event keys in the part of its clip that plays, both ends included, once
     * in each loop. A step that ends on a key passes it, and the next one does not.
     *
     * @param seconds the step. One that is not finite or not above 0 moves nothing
     * @param clips the clips the entries index, for their event keys. An entry whose clip lies past
     *        the end reports none
     **/
    void step(float seconds, std::span<const Clip> clips = {});

    /**
     * Move every layer on, for a mixer that plays a rig's clips.
     **/
    void step(float seconds, std::span<const rig::Clip> clips);

    /**
     * @return what happened in the last step, by time and then by layer. What play() did since the
     *         step before is listed at its start. The next step replaces the list
     **/
    const std::vector<Notice>& notices() const noexcept;

    /**
     * @return what every layer plays, lowest first
     **/
    const std::vector<Layer>& layers() const noexcept;

    /**
     * Whether an entry still gives what cannot be mixed, such as its events and its attachments.
     *
     * @param above the entries after it on its layer. With none, it is the one playing, and holds
     * @param threshold it holds while the share of every entry above it is below this
     * @param ahead reads the shares after this many more seconds
     **/
    static bool holds(std::span<const Entry> above, float threshold, float ahead = 0.0F);

    friend Mixer interpolate(const Mixer& from, const Mixer& to, float alpha);

 private:
    /**
     * The shortest part of a clip, in seconds, that plays rather than standing still.
     **/
    static constexpr float SHORTEST = 0.001F;

    /**
     * How many times one entry can reach its end in a step. A step long enough to pass more ends
     * leaves the entry at the start of its loop.
     **/
    static constexpr uint32_t MOST_ENDS = 1024;

    /**
     * The clips a step reads event keys from. One of the two lists is empty.
     **/
    struct Sources final {
        std::span<const Clip> clips;
        std::span<const rig::Clip> figures;     /**< a rig's **/

        /**
         * @return the event keys of a clip, none when it lies past the end
         **/
        std::span<const Event::Key> keys(uint32_t clip) const;

        /**
         * @return the resets of a clip, none when it lies past the end
         **/
        std::span<const constraint::Keys::Reset> resets(uint32_t clip) const;
    };

    /**
     * Where a notice is written: the layer it is about, and the list.
     **/
    struct Report final {
        std::size_t layer;
        std::vector<Notice>* list;

        void add(Notice::Kind kind, const Entry& entry, float at) const;
    };

    /**
     * The stretch of a step that one entry moves through.
     **/
    struct Stretch final {
        Report report;
        std::span<const Event::Key> keys;   /**< its clip's **/
        std::span<const constraint::Keys::Reset> resets;    /**< its clip's **/
        std::span<const Entry> above;       /**< the entries after it on its layer, as they stand at from **/
        float from;                         /**< seconds into the step **/
        float seconds;                      /**< how long the stretch is **/
        bool replaced;                      /**< whether another entry starts after it as the stretch ends **/

        /**
         * Report the entry's events and resets that are passed, unless the entry is faded from and
         * past its threshold.
         *
         * @param when gives the seconds into the step that a key's time is passed at, or none
         **/
        template <typename When>
        void fire(const Entry& entry, const When& when) const;
    };

    /**
     * The next fade of a layer to finish.
     **/
    struct Finishing final {
        float until;            /**< the seconds until it finishes, and infinity when no entry fades **/
        std::size_t covering;   /**< the place of the entry fading in, which then covers every entry before it **/
    };

    static Entry entered(uint32_t id, const Start& start);

    /**
     * @return the seconds until an entry next reaches its end: 0 when it stands there, and infinity
     *         when it never will
     **/
    static float untilEnd(const Entry& entry);

    /**
     * @return the seconds until a layer's first queued clip has waited for the clip before it to
     *         end, or then for its delay, and infinity when nothing is queued
     **/
    static float untilTurn(const Layer& layer);

    /**
     * @return the fade that finishes first, and the higher of two that finish together, as it
     *         covers both
     **/
    static Finishing finishing(const Layer& layer);

    /**
     * Pass the event keys at an entry's begin, once in each loop.
     *
     * A loop that starts as another entry replaces this one leaves them for the next stretch, where
     * the entry is being faded from.
     **/
    static void open(Entry* entry, const Stretch& stretch, float at);

    /**
     * Move an entry to a time in its loop, passing the event keys on the way.
     *
     * @param at when in the step it gets there
     **/
    static void pass(Entry* entry, const Stretch& stretch, float time, float at);

    /**
     * Put an entry at the end it is about to reach, exactly.
     **/
    static void finish(Entry* entry, const Stretch& stretch, float at);

    /**
     * Move an entry through a stretch of the step.
     **/
    static void advance(Entry* entry, const Stretch& stretch);

    /**
     * Finish the fade of one entry, and end every entry before it, which it now covers.
     *
     * @param covering its place in the layer's entries
     **/
    static void settle(Layer* layer, std::size_t covering, const Report& report, float at);

    /**
     * Put an entry on a layer, fading from what it plays.
     **/
    void enter(const Queued& queued, const Report& report, float at);

    /**
     * Move every layer on by a step, and list what it did.
     **/
    void run(const Sources& sources, float seconds);

    /**
     * Move one layer on by a step.
     **/
    void travel(const Report& report, const Sources& sources, float seconds);

    /**
     * Take a layer's first queued clip through the wait that has just passed: the clip before it
     * has reached its end, or its delay is over and it starts.
     **/
    void turn(const Report& report, float at);

    /**
     * @return a layer, made with every layer below it when it is first used
     **/
    Layer& reach(std::size_t layer);

    boost::shared_ptr<const Fades> fades_;
    std::vector<Layer> layers_;
    std::vector<Notice> notices_;
    std::vector<Notice> pending_;   /**< what play() did since the last step **/
    uint32_t ids_ = 0;
};

/**
 * The mixer alpha of the way from one step to the next, for sample() to draw between steps.
 *
 * Each entry's time, weight and fade are drawn part way. A looping entry's time runs forwards
 * through the end of its loop. An entry that started during the step is drawn from its begin, with
 * its fade starting from nothing. One that ended during the step stands still until the fade that
 * covered it has finished, so the pose does not jump. A cut shows the new entry at once.
 *
 * @param from the mixer as it was before the step
 * @param to the same mixer after the step
 * @param alpha from 0 to 1
 * @return what the layers play. It has no queue, no fades and no notices, so it is drawn and not
 *         stepped
 **/
Mixer interpolate(const Mixer& from, const Mixer& to, float alpha);

/**
 * Write the pose a mixer's layers make over a pose, from the lowest layer to the highest.
 *
 * Constraints' numbers mix as joints do. A switch cannot be mixed, so on each layer the entry
 * playing gives it, where its clip keys it.
 *
 * @param mixer what plays
 * @param clips the clips its entries index. An entry whose clip lies past the end moves nothing
 * @param pose holds the pose the lowest layer plays over, usually from rest(), and is written to
 **/
void sample(const Mixer& mixer, std::span<const Clip> clips, Pose* pose);

};  // namespace v3d::animation
