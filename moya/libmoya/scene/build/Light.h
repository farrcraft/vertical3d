/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/scene/build/Parameters.h>

#include <cstdint>
#include <string>

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

namespace v3d::moya::scene::build {

/**
 * A light of the three every client of moya names: a point that shines every way, a light from
 * far away that shines along one direction, and a point whose light a cone shapes.
 *
 * A point and a spot are a sphere light of radius zero, normalised and with four times the
 * intensity, so that its radiant intensity is the one given. A spot's cone is the sphere light's
 * cone in degrees, softened by the share of it the delta is. A distant light is a distant light of
 * no angle.
 **/
struct Light {
    enum class Type : std::uint8_t { Point, Distant, Spot };

    /** RI's spot light's cone and the angle its edge softens over, in radians. **/
    static constexpr float kCone = 0.5235988F;
    static constexpr float kDelta = 0.0872665F;

    Type type { Type::Point };
    /** Where the light is. A distant light's place sets only its direction. **/
    glm::vec3 from { 0.0F };
    /** A point it shines towards. A point light shines every way, and looks down +z. **/
    glm::vec3 to { 0.0F, 0.0F, 1.0F };
    glm::vec3 colour { 1.0F };
    /** A point's intensity falls off with the distance squared. **/
    float intensity { 1.0F };
    /** A spot's cone and the angle its edge softens over, RI's until a client sets them. **/
    float cone { kCone };
    float delta { kDelta };

    /** The kind of the scene's light. **/
    std::string kind() const;

    /**
     * Where the light is and where it looks, in the space its terms are given in: at its place,
     * with its -z towards the point it shines at.
     **/
    glm::mat4 placement() const;

    /** Every parameter but the transformation. **/
    Parameters parameters() const;
};

};  // namespace v3d::moya::scene::build
