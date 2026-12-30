/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/scene/Timeline.h>

#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::control {

/**
 * Plays the timeline, and steps through it a frame or a key at a time.
 *
 * Playing advances the current frame at the document's frame rate and starts again from the
 * first frame of the range after the last. A key is stepped to as the nearest whole frame
 * within the range. While it plays, the frames that come next are evaluated ahead of it.
 **/
class Playback final {
 public:
    explicit Playback(const boost::shared_ptr<document::Document>& document);

    void play();
    void stop();
    bool playing() const noexcept;

    /**
     * Advance a playing timeline by a step of simulated time.
     * @param step seconds
     **/
    void simulate(float step);

    /**
     * Move the current frame by a number of frames, which may be negative.
     **/
    void step(int frames);

    /**
     * Go to the first or the last frame of the range.
     **/
    void first();
    void last();

    /**
     * Go to the nearest key after the current frame, or before it, or to the first or last
     * key. The keys are those of the items given, or of every item when none is.
     **/
    void nextKey(const scene::Items& items, bool forwards);
    void firstKey(const scene::Items& items);
    void lastKey(const scene::Items& items);

 private:
    /**
     * Move the current frame on by the frames a step of simulated time plays, and keep what is left
     * of the step for the next one.
     **/
    void advance(float step);

    /**
     * A keyed frame as a whole frame within the timeline's range, rounded up or down.
     **/
    static int wholeFrame(float frame, const scene::Timeline& timeline, bool up);

    /**
     * The frames the items have keys on, or every item's when there are none.
     **/
    std::vector<float> keyed(const scene::Items& items) const;

    boost::shared_ptr<document::Document> document_;
    bool playing_;
    // seconds played since the current frame began
    float played_;
};

};  // namespace v3d::editor::control
