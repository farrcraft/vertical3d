/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/weight/Influence.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/deform/Skinning.h>

#include <cstdint>
#include <expected>
#include <vector>

#include "Weighing.h"

namespace v3d::editor::command::skin {

/**
 * How the weight each joint of a skin gives a point is shared among the geometry's groups.
 **/
class Shares final {
 public:
    /**
     * A joint and those of its groups whose weights may change.
     **/
    struct Follower final {
        std::int64_t joint = 0;                 /**< its document id **/
        std::vector<v3d::brep::Index> groups;   /**< at least one **/
    };

    /**
     * @return the shares, or why there are none: a group that is named or locked is not one of the
     *         geometry's, or one that is named is locked or follows no joint of the skin
     **/
    [[nodiscard]] static std::expected<Shares, v3d::type::Failure> of(const v3d::brep::BRep& geometry, const scene::deform::Skinning& skinning,
        const Weighing& weighing);

    /**
     * @return the joints that have a group that may change, in the order of the skin's binds
     **/
    const std::vector<Follower>& followers() const noexcept;

    /**
     * The weights of a point that the joints have been weighed for, each in the first of its
     * groups.
     *
     * @param held the point's weights from before
     * @param made its weights with those of the joints
     **/
    v3d::brep::weight::Influences share(const v3d::brep::weight::Influences& held, const v3d::brep::weight::Influences& made) const;

 private:
    /**
     * What becomes of a group's weights.
     **/
    enum class Part : std::uint8_t {
        Stays,  /**< it is locked, or the skin does not bind it, so they are kept **/
        Rest,   /**< it shares what the groups that were named leave **/
        Made    /**< it takes the weight its joint gives **/
    };

    std::vector<Part> parts_;
    std::vector<Follower> followers_;
};

};  // namespace v3d::editor::command::skin
