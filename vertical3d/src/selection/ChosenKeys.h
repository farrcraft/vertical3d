/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/scene/FrameKey.h>
#include <vertical3d/src/scene/Scene.h>

#include <vector>

namespace v3d::editor::selection {

/**
 * The keys chosen in the timeline, which every timeline editor shows and a drag moves. A key is
 * every key one item has on one frame. Two keys of an item are the same key when their frames
 * are as close as a curve takes for one frame.
 **/
class ChosenKeys final {
 public:
    /**
     * @return the chosen keys, in the order they were chosen
     **/
    const std::vector<scene::FrameKey>& all() const noexcept;

    /**
     * @return whether a key is chosen
     **/
    bool has(const scene::FrameKey& key) const;

    /**
     * Choose a key alone, unless it is chosen already, when the choice stays as it is.
     **/
    void choose(const scene::FrameKey& key);

    /**
     * Choose none.
     **/
    void clear();

    /**
     * Stop choosing some keys, as when they are deleted.
     **/
    void drop(const std::vector<scene::FrameKey>& keys);

    /**
     * Follow the chosen keys when they are moved along by some frames.
     **/
    void moved(int frames);

    /**
     * Forget the keys of items no longer in the scene or no longer selected, and of frames
     * their items no longer key.
     **/
    void prune(const scene::Scene& scene);

 private:
    std::vector<scene::FrameKey> keys_;
};

};  // namespace v3d::editor::selection
