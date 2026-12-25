/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/ri/internal/shading/Network.h>
#include <moya/libmoya/ri/internal/shading/Shader.h>

#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <glm/vec3.hpp>

#include "Sampled.h"

namespace v3d::moya::ri::internal {

/** RI's attribute state: what AttributeBegin saves and AttributeEnd restores. **/
struct Attributes {
    /**
     * The current transformation when the state was saved. While the state is current,
     * Transformations holds it.
     **/
    Sampled transformation{};
    std::string name{};
    glm::vec3 colour { 1.0F };
    glm::vec3 opacity { 1.0F };
    shading::Shader surface { .name = "defaultsurface" };
    shading::Shader displacement{};

    /** Whether an instance is two-sided, as RI's Sides says. **/
    bool twoSided { true };

    /** How far a displacement may move a subdivision surface's points, in object space. **/
    float displacementBound { 0.0F };

    /** Which medium fills the space where closed surfaces overlap, RenderMan's priority. **/
    std::int32_t priority { 0 };

    /** Whether an instance is a caustic caster, which a manifold walk crosses. **/
    bool caster { false };

    /** Whether what an instance's materials emit is seen and lights nothing. **/
    bool lightless { false };

    /** The figure an instance is a part of, or zero for none, and its number in the order. **/
    std::int32_t figure { 0 };
    std::int32_t order { 0 };

    /** Whether the state's material passes light as a cut-out does, tinted, where it transmits. **/
    bool blend { false };

    /** The Pattern and Bxdf requests in force, in the order they came. **/
    std::vector<shading::Network::Node> network{};

    /**
     * The material the state above makes, or none until a geometry needs it. AttributeBegin
     * shares the slot, so a material made inside a block is the one its parent's state makes
     * too. Materials::reshade() gives the state a slot of its own when its shading changes.
     **/
    boost::shared_ptr<scene::Handle> material { boost::make_shared<scene::Handle>() };

    /**
     * The names of the materials an instance lists, one for each slot, in place of the material
     * above. An empty name leaves its slot with none. An instance takes the material above when
     * there are no names.
     **/
    std::vector<std::string> materials{};

    /** The lights that are on, by handle, and the area light the geometry after it makes. **/
    std::set<std::string> lights{};
    std::optional<shading::Shader> area{};

    std::string basis { "bezier" };

    /** The group an object's geometry goes in, or none in the world. **/
    scene::Handle group{};

    /** The name of a light of a handle: the state's name, or `light` and the handle. **/
    std::string lightName(const std::string & handle) const {
        return name.empty() ? "light " + handle : name;
    }
};

};  // namespace v3d::moya::ri::internal
