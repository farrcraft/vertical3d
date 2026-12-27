/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/rig/Clip.h>
#include <api/animation/rig/Rig.h>
#include <api/animation/rig/constraint/Ik.h>
#include <api/animation/rig/constraint/Mapping.h>
#include <api/animation/rig/constraint/Path.h>
#include <api/animation/rig/constraint/Physics.h>
#include <api/animation/rig/constraint/Slider.h>
#include <api/animation/rig/constraint/Solver.h>
#include <api/animation/rig/constraint/Transform.h>

#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include <boost/json.hpp>

#include "Part.h"
#include "Setup.h"

namespace v3d::interchange::rig::write::internal {

/**
 * Writes a rig's constraints as V3D_rig lists them. One the reader would refuse is left out, since
 * the whole file would be refused with it.
 **/
class Constraints final {
 public:
    /**
     * @param rig the rig, which outlives this
     * @param setup where its joints stand, which outlives this
     * @param parts the attachments that are written, which a path has to be one of
     **/
    Constraints(const v3d::animation::rig::Rig& rig, const Setup& setup, const std::vector<Part>& parts);

    /**
     * Leave out a slider whose clip is not written.
     **/
    void drop(std::size_t constraint);

    /**
     * @param constraint one of the rig's constraints, by its index
     * @return its index in the file, or none for one that is left out
     **/
    std::optional<std::size_t> placeOf(std::size_t constraint) const;

    /**
     * @return the clip a constraint slides through, or null for one that is left out or is not a
     *         slider
     **/
    const v3d::animation::rig::Clip* clipOf(std::size_t constraint) const;

    /**
     * @param animations the animation each slider's clip was written as
     * @return the constraints that are not left out
     **/
    boost::json::array write(const std::map<const v3d::animation::rig::Clip*, std::size_t>& animations) const;

    /**
     * @return a line for each constraint left out, which says why
     **/
    std::vector<std::string> notes() const;

 private:
    /**
     * Why a constraint cannot be written, or nothing when it can.
     **/
    std::optional<std::string> refused(const v3d::animation::rig::constraint::Solver& solver, const std::vector<Part>& parts) const;

    boost::json::array nodesOf(const std::vector<std::uint16_t>& joints) const;

    void write(const v3d::animation::rig::constraint::Ik& solver, boost::json::object* made) const;
    void write(const v3d::animation::rig::constraint::Transform& solver, boost::json::object* made) const;
    void write(const v3d::animation::rig::constraint::Mapping& solver, boost::json::object* made) const;
    void write(const v3d::animation::rig::constraint::Path& solver, boost::json::object* made) const;
    void write(const v3d::animation::rig::constraint::Physics& solver, boost::json::object* made) const;
    void write(const v3d::animation::rig::constraint::Slider& solver, boost::json::object* made) const;

    const v3d::animation::rig::Rig& rig_;
    const Setup& setup_;
    std::vector<std::optional<std::string>> refused_{};  /**< by constraint: why it is left out **/
};

};  // namespace v3d::interchange::rig::write::internal
