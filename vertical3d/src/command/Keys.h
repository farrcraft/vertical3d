/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/Curve.h>
#include <vertical3d/src/scene/CurveKey.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/scene/FrameKey.h>

#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "Command.h"

#include <boost/shared_ptr.hpp>

namespace v3d::editor::command {

/**
 * Every interpolation a key takes, in the order a list offers them.
 **/
inline constexpr std::array<v3d::animation::Curve::Interpolation, 3> INTERPOLATIONS = { v3d::animation::Curve::Interpolation::Step,
v3d::animation::Curve::Interpolation::Linear, v3d::animation::Curve::Interpolation::Bezier };

/**
 * @return the name a script gives an interpolation: "step", "linear" or "bezier"
 **/
std::string_view name(v3d::animation::Curve::Interpolation interpolation) noexcept;

/**
 * @return the interpolation a name gives, or nothing for a name that is not one of the three
 **/
std::optional<v3d::animation::Curve::Interpolation> interpolationNamed(std::string_view text) noexcept;

/**
 * @return a curve whose key on a frame takes an interpolation, and keeps its value and slopes.
 *         A curve with no key on the frame is given back as it is
 **/
v3d::animation::Curve interpolated(const v3d::animation::Curve& curve, float frame, v3d::animation::Curve::Interpolation interpolation);

/**
 * Keys already set, moved along the frames or deleted, given an interpolation, or one curve's
 * keys reshaped.
 *
 * A key here is a FrameKey: every key one item has on one frame, across all its curves. A move
 * keeps each key's value, interpolation and slopes, and a moved key replaces one it lands on.
 * A curve left with no keys is removed.
 *
 * Everything is worked out when the command is made, from the scene as it stands then. Undo and
 * redo put each curve back as it was or as the change left it.
 **/
class Keys final : public Command {
 public:
    /**
     * Move keys along by an offset in frames.
     * @param keys what to move. A key no curve of its item has is skipped
     **/
    static boost::shared_ptr<Keys> shift(const boost::shared_ptr<scene::Scene>& scene, const std::vector<scene::FrameKey>& keys, float offset);

    /**
     * Delete keys.
     * @param keys what to delete. A key no curve of its item has is skipped
     **/
    static boost::shared_ptr<Keys> remove(const boost::shared_ptr<scene::Scene>& scene, const std::vector<scene::FrameKey>& keys);

    /**
     * Give one curve the keys of another, as a key or a slope is dragged in a graph.
     * @param path a curve the item has already. Any other path, or a curve that is the same as
     *        the one it has, changes nothing
     **/
    static boost::shared_ptr<Keys> replace(const boost::shared_ptr<scene::Scene>& scene, unsigned int item, const std::string& path,
        const v3d::animation::Curve& curve);

    /**
     * Give keys an interpolation. Each key keeps its value and slopes.
     * @param keys what to change. A key whose path is empty is every key its item has on its
     *        frame. A key no curve of its item has is skipped
     **/
    static boost::shared_ptr<Keys> interpolate(const boost::shared_ptr<scene::Scene>& scene, const std::vector<scene::CurveKey>& keys,
        v3d::animation::Curve::Interpolation interpolation);

    void undo() override;
    void redo() override;
    std::string name() const override;

    /**
     * @return how many of the keys asked for were found. The change acts on those
     **/
    std::size_t count() const noexcept;

    /**
     * @return whether there is anything to change. A command with nothing does nothing
     **/
    bool empty() const noexcept;

 private:
    /** One curve the change touches, before and after. An empty curve is no curve. **/
    struct Change {
        boost::shared_ptr<scene::item::Item> item;
        std::string path;
        v3d::animation::Curve before;
        v3d::animation::Curve after;
    };

    /**
     * What to do to one curve: its keys on the frames given are moved or deleted.
     * @return whether the curve changed
     **/
    using Edit = bool (*)(v3d::animation::Curve* curve, const std::vector<float>& frames, float offset);

    /**
     * Work out the change an edit makes to every curve of the keys' items.
     **/
    Keys(const boost::shared_ptr<scene::Scene>& scene, const std::vector<scene::FrameKey>& keys, const Edit& edit, float offset);

    /**
     * Give every changed curve the curve one end of the change has.
     **/
    void apply(bool after);

    boost::shared_ptr<scene::Scene> scene_;
    std::vector<Change> changes_;
    std::size_t count_ = 0;
    std::string what_;
};

};  // namespace v3d::editor::command
