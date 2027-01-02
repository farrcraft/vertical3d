/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>
#include <vertical3d/src/command/Placement.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/evaluation/Placed.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Joint.h>
#include <vertical3d/src/scene/Scene.h>

#include <expected>
#include <optional>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <glm/mat4x4.hpp>

namespace v3d::editor::command::chain {

/**
 * A walk down from joints that move. It works out what each item becomes, and where each joint
 * stands afterwards. It changes nothing.
 *
 * Every place is the one the items' own values give, with no constraint counted. A constraint would
 * otherwise hide the move of a joint that it poses.
 **/
class Walk final {
 public:
    /**
     * A joint, and what it becomes.
     **/
    struct Move final {
        boost::shared_ptr<scene::item::Item> item;
        std::optional<glm::mat4> world{};       /**< where it is to stand by its own values, or nothing to stay **/
        bool beneath = false;                   /**< whether what is beneath it moves with it, rather than staying where it is **/
        std::optional<scene::item::Joint::Axis> axis{};     /**< the way its bone runs, which only a 3D joint has **/
        std::optional<float> length{};          /**< how far its bone runs **/
    };

    /**
     * What a joint has of its bone.
     **/
    struct Shape final {
        std::optional<scene::item::Joint::Axis> axis{};
        std::optional<float> length{};

        bool operator==(const Shape& other) const = default;
    };

    /**
     * One item, and what it holds before the change and after it.
     **/
    struct Entry final {
        boost::shared_ptr<scene::item::Item> item;
        Stand before;
        Stand after;
        Shape was{};
        Shape becomes{};
    };

    /**
     * A joint the skins or the figures follow, and how it moves.
     **/
    struct Moved final {
        boost::shared_ptr<scene::item::Item> from;
        boost::shared_ptr<scene::item::Item> to;
        scene::evaluation::Placed before;   /**< where the first stood **/
        scene::evaluation::Placed after;    /**< where the second stands **/
    };

    /**
     * @param moves what each joint becomes, which outlive the walk
     **/
    Walk(const scene::Scene& scene, const std::vector<Move>& moves);

    /**
     * Come to an item and to everything beneath it.
     * @return nothing, or why a joint cannot stand where it is to
     **/
    std::expected<void, v3d::type::Failure> from(const boost::shared_ptr<scene::item::Item>& top);

    /**
     * @return each item that becomes something else, a parent before what is beneath it
     **/
    const std::vector<Entry>& entries() const noexcept;

    /**
     * @return each joint that stands elsewhere
     **/
    const std::vector<Moved>& moved() const noexcept;

    /**
     * Whether two matrices are the same but for rounding, beside the size of what they hold.
     **/
    static bool matching(const glm::mat4& first, const glm::mat4& second);

    /**
     * Whether a matrix can be undone.
     **/
    static bool whole(const glm::mat4& matrix);

 private:
    /**
     * An item to come to.
     **/
    struct Visit final {
        boost::shared_ptr<scene::item::Item> item;
        std::optional<scene::evaluation::Placed> above;    /**< where its parent stands afterwards **/
        bool stays = false;             /**< whether it stays where it is as its parent moves **/
    };

    /**
     * Come to one item, and leave those beneath it to come to.
     **/
    std::expected<void, v3d::type::Failure> come(const Visit& visit, std::vector<Visit>* left);

    /**
     * What an item has of a bone, which is nothing for one that has none.
     **/
    static Shape shapeOf(const scene::item::Item& item);

    const scene::Scene& scene_;
    const std::vector<Move>& moves_;
    scene::evaluation::Evaluation shown_;
    std::vector<Entry> entries_;
    std::vector<Moved> moved_;
};

};  // namespace v3d::editor::command::chain
