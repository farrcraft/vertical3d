/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>
#include <vertical3d/src/scene/item/flat/Placement.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <string>
#include <vector>

#include "Command.h"
#include "Rekeyed.h"

#include <boost/shared_ptr.hpp>

namespace v3d::editor::command {

/**
 * Joints whose pose at the current frame becomes their rest.
 *
 * Each joint's placement is then nothing, measured from the new rest. A joint with no keys stays
 * where it is. A change of rest keeps one of two things of a joint that has keys. Keeping the keys
 * leaves them as they are, so the whole animation is moved, turned and scaled by what the rest
 * took. Keeping the motion measures every key again from the new rest, so the joint goes on
 * standing where it stood at each of its keys. Its translation and scale keep their curves' shape,
 * and its rotation is keyed as rekeyedRotation() does, so it can differ between keys. Every curve
 * of a 2D joint keeps its shape, and its motion is the same at every frame.
 *
 * An edit pending on a keyed value is taken into the rest, and is pending no more.
 *
 * Everything is worked out when the command is made, and redo() and undo() only put each end back.
 **/
class Rest final : public Command {
 public:
    /**
     * What a joint with keys keeps.
     **/
    enum class Keep : std::uint8_t { Keys, Motion };

    using Made = std::expected<boost::shared_ptr<Rest>, v3d::type::Failure>;

    /**
     * The change that takes joints' poses as their rests, which redo() makes. A joint given twice
     * is changed once, and one that stands at its rest is left alone.
     *
     * @return the change, which is empty() when every joint stands at its rest already, or why
     *         there is none: an item is not a joint, or a joint is scaled to zero on an axis
     **/
    [[nodiscard]] static Made take(const boost::shared_ptr<scene::Scene>& scene, const scene::Items& items, Keep keep);

    void undo() override;
    void redo() override;
    std::string name() const override;

    /**
     * @return whether the command changes nothing
     **/
    bool empty() const noexcept;

    /**
     * @return how many joints take a rest
     **/
    std::size_t size() const noexcept;

 private:
    /**
     * One joint, how it rests before and after, and the curves whose keys are measured again.
     **/
    struct Entry final {
        unsigned int item;
        scene::Scene::Resting before;
        scene::Scene::Resting after;
        std::vector<Rekeyed> curves;
    };

    explicit Rest(const boost::shared_ptr<scene::Scene>& scene);

    /**
     * An item's curves with their keys measured from one rest rather than another.
     **/
    static std::vector<Rekeyed> measured(const scene::Scene& scene, const scene::item::Item& item, const v3d::type::Transform& before,
        const v3d::type::Transform& after);
    static std::vector<Rekeyed> measured(const scene::Scene& scene, const scene::item::Item& item, const scene::item::flat::Pose& before,
        const scene::item::flat::Placement& after);

    boost::shared_ptr<scene::Scene> scene_;
    std::vector<Entry> entries_;
};

};  // namespace v3d::editor::command
