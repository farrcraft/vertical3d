/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Fans.h"

#include <api/brep/Assign.h>
#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/Face.h>
#include <api/brep/HalfEdge.h>
#include <api/brep/Index.h>
#include <api/brep/Layer.h>
#include <api/brep/Topology.h>
#include <api/brep/Vertex.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <string_view>
#include <variant>
#include <vector>

#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>

namespace v3d::brep::internal {

namespace {

/**
 * A vector shorter than this has no direction.
 **/
constexpr float SHORTEST = 1.0e-6F;

/**
 * A fan that holds no corner yet.
 **/
constexpr std::size_t NO_FAN = std::numeric_limits<std::size_t>::max();

/**
 * @return the vector scaled to unit length, or zero when it has no direction
 **/
glm::vec3 unit(const glm::vec3& vector) {
    const float length = glm::length(vector);
    return length > SHORTEST ? vector / length : glm::vec3(0.0F);
}

/**
 * @return the angle between two unit vectors, in radians
 **/
float angleBetween(const glm::vec3& one, const glm::vec3& other) {
    return std::acos(std::clamp(glm::dot(one, other), -1.0F, 1.0F));
}

/**
 * @return the attribute's values when it is a Bool on the domain, or null
 **/
const std::vector<bool>* flags(const BRep& mesh, std::string_view name, Domain domain) {
    const Layer* layer = mesh.attributes().find(name);
    return layer != nullptr && layer->domain == domain ? std::get_if<std::vector<bool>>(&layer->values) : nullptr;
}

};  // namespace

/**
 **/
glm::vec3 faceNormal(const BRep& mesh, Index face) {
    const glm::vec3 stored = mesh.face(face)->normal();
    if (glm::length(stored) > SHORTEST) {
        return glm::normalize(stored);
    }
    const glm::vec3 found = newellNormal(mesh, face);
    if (glm::length(found) > SHORTEST) {
        return found;
    }
    return glm::vec3(0.0F, 0.0F, 1.0F);
}

/**
 **/
Fans::Fans(const BRep& mesh) : mesh_(&mesh), before_(mesh.edgeCount(), INVALID_ID), fanOf_(mesh.edgeCount(), NO_FAN) {
    smoothing_.flat = flags(mesh, Attributes::FLAT, Domain::Face);
    smoothing_.sharp = flags(mesh, Attributes::SHARP, Domain::Edge);
    for (Index edge = 0; edge < mesh.edgeCount(); edge++) {
        const Index next = mesh.edge(edge)->next();
        if (next < before_.size()) {
            before_[next] = edge;
        }
    }
    for (Index corner = 0; corner < mesh.edgeCount(); corner++) {
        if (fanOf_[corner] == NO_FAN && mesh.edge(corner)->face() != INVALID_ID) {
            addFan(corner);
        }
    }
}

/**
 **/
glm::vec3 Fans::derived(Index corner) const {
    if (corner >= fanOf_.size() || fanOf_[corner] == NO_FAN) {
        return glm::vec3(0.0F, 0.0F, 1.0F);
    }
    const Fan& fan = fans_[fanOf_[corner]];
    return fan.cancels ? faceNormal(*mesh_, mesh_->edge(corner)->face()) : fan.normal;
}

/**
 **/
glm::vec3 Fans::decode(Index corner, const glm::vec2& held) const {
    const glm::vec3 lit = derived(corner);
    if (corner >= fanOf_.size() || fanOf_[corner] == NO_FAN || held.x == 0.0F || !std::isfinite(held.x) || !std::isfinite(held.y)) {
        return lit;
    }
    const Fan& fan = fans_[fanOf_[corner]];
    if (fan.cancels || fan.alpha == 0.0F || fan.beta == 0.0F) {
        return lit;
    }
    const float turn = glm::two_pi<float>();
    const float alpha = (held.x > 0.0F ? fan.alpha : turn - fan.alpha) * std::clamp(held.x, -1.0F, 1.0F);
    glm::vec3 normal = fan.normal * std::cos(alpha);
    if (held.y == 0.0F) {
        normal += fan.reference * std::sin(alpha);
    } else {
        const float beta = (held.y > 0.0F ? fan.beta : turn - fan.beta) * std::clamp(held.y, -1.0F, 1.0F);
        normal += (fan.reference * std::cos(beta) + fan.across * std::sin(beta)) * std::sin(alpha);
    }
    const glm::vec3 found = unit(normal);
    return found == glm::vec3(0.0F) ? lit : found;
}

/**
 **/
glm::vec2 Fans::encode(Index corner, const glm::vec3& normal) const {
    if (corner >= fanOf_.size() || fanOf_[corner] == NO_FAN) {
        return glm::vec2(0.0F);
    }
    const Fan& fan = fans_[fanOf_[corner]];
    const glm::vec3 wanted = unit(normal);
    if (fan.cancels || fan.alpha == 0.0F || fan.beta == 0.0F || wanted == glm::vec3(0.0F)) {
        return glm::vec2(0.0F);
    }
    const float cosine = glm::dot(fan.normal, wanted);
    if (cosine >= SAME_NORMAL) {
        return glm::vec2(0.0F);
    }
    const float turn = glm::two_pi<float>();
    const float alpha = std::acos(std::clamp(cosine, -1.0F, 1.0F));
    glm::vec2 held(0.0F);
    held.x = alpha > fan.alpha ? -(turn - alpha) / (turn - fan.alpha) : alpha / fan.alpha;
    // the turn is read in the plane across the derived normal
    const glm::vec3 flat = unit(wanted - (fan.normal * cosine));
    const float along = glm::dot(fan.reference, flat);
    if (along < SAME_NORMAL) {
        float beta = std::acos(std::clamp(along, -1.0F, 1.0F));
        if (glm::dot(fan.across, flat) < 0.0F) {
            beta = turn - beta;
        }
        held.y = beta > fan.beta ? -(turn - beta) / (turn - fan.beta) : beta / fan.beta;
    }
    return held;
}

/**
 **/
Index Fans::arriving(Index corner) const {
    const HalfEdge* edge = mesh_->edge(corner);
    if (smoothing_.isFlat(edge->face()) || edge->pair() == INVALID_ID || smoothing_.isSharp(edge->fullEdge())) {
        return INVALID_ID;
    }
    const Index beyond = mesh_->edge(edge->pair())->face();
    if (beyond == INVALID_ID || smoothing_.isFlat(beyond)) {
        return INVALID_ID;
    }
    // across the edge arriving at the vertex, the corner beyond is the half edge before the pair
    return before_[edge->pair()];
}

/**
 **/
Index Fans::leaving(Index corner) const {
    const HalfEdge* edge = mesh_->edge(corner);
    if (smoothing_.isFlat(edge->face()) || edge->next() == INVALID_ID) {
        return INVALID_ID;
    }
    const HalfEdge* out = mesh_->edge(edge->next());
    if (out->pair() == INVALID_ID || smoothing_.isSharp(out->fullEdge())) {
        return INVALID_ID;
    }
    const Index beyond = mesh_->edge(out->pair())->face();
    if (beyond == INVALID_ID || smoothing_.isFlat(beyond)) {
        return INVALID_ID;
    }
    // across the edge leaving the vertex, the corner beyond is the pair itself
    return out->pair();
}

/**
 **/
glm::vec3 Fans::inward(Index corner) const {
    const Index before = before_[corner];
    if (before == INVALID_ID) {
        return glm::vec3(0.0F);
    }
    const glm::vec3 at = mesh_->vertex(mesh_->edge(corner)->vertex())->point();
    return unit(mesh_->vertex(mesh_->edge(before)->vertex())->point() - at);
}

/**
 **/
glm::vec3 Fans::outward(Index corner) const {
    const Index next = mesh_->edge(corner)->next();
    if (next == INVALID_ID) {
        return glm::vec3(0.0F);
    }
    const glm::vec3 at = mesh_->vertex(mesh_->edge(corner)->vertex())->point();
    return unit(mesh_->vertex(mesh_->edge(next)->vertex())->point() - at);
}

/**
 **/
bool Fans::cornersOf(Index corner, std::vector<Index>* corners) const {
    const std::size_t limit = mesh_->edgeCount();
    // back against the way the fan turns, to its first corner
    Index start = corner;
    for (std::size_t step = 0; step < limit; step++) {
        const Index back = arriving(start);
        if (back == INVALID_ID || back == corner || fanOf_[back] != NO_FAN) {
            break;
        }
        start = back;
    }
    corners->assign(1, start);
    for (std::size_t step = 0; step < limit; step++) {
        const Index next = leaving(corners->back());
        if (next == start) {
            // a fan right round its vertex starts at its lowest corner, wherever it was found from
            std::rotate(corners->begin(), std::min_element(corners->begin(), corners->end()), corners->end());
            return true;
        }
        if (next == INVALID_ID || fanOf_[next] != NO_FAN || std::find(corners->begin(), corners->end(), next) != corners->end()) {
            return false;
        }
        corners->push_back(next);
    }
    return false;
}

/**
 **/
void Fans::space(Fan* fan, const std::vector<glm::vec3>& edges, bool closed) {
    const glm::vec3 first = edges.front();
    const glm::vec3 last = closed ? first : edges.back();
    const bool spans = !fan->cancels && first != glm::vec3(0.0F) && last != glm::vec3(0.0F) &&
        std::abs(glm::dot(first, fan->normal)) < SAME_NORMAL && std::abs(glm::dot(last, fan->normal)) < SAME_NORMAL;
    if (!spans) {
        return;
    }
    float sum = 0.0F;
    std::size_t counted = 0;
    for (const glm::vec3& edge : edges) {
        if (edge != glm::vec3(0.0F)) {
            sum += angleBetween(edge, fan->normal);
            counted++;
        }
    }
    fan->alpha = sum / static_cast<float>(counted);
    fan->reference = unit(first - (fan->normal * glm::dot(first, fan->normal)));
    fan->across = unit(glm::cross(fan->normal, fan->reference));
    const glm::vec3 end = unit(last - (fan->normal * glm::dot(last, fan->normal)));
    const float along = glm::dot(fan->reference, end);
    fan->beta = glm::two_pi<float>();
    if (along < SAME_NORMAL) {
        const float beta = std::acos(std::clamp(along, -1.0F, 1.0F));
        fan->beta = glm::dot(fan->across, end) < 0.0F ? glm::two_pi<float>() - beta : beta;
    }
}

/**
 **/
void Fans::addFan(Index corner) {
    std::vector<Index> corners;
    const bool closed = cornersOf(corner, &corners);
    Fan fan;
    glm::vec3 weighted(0.0F);
    glm::vec3 plain(0.0F);
    std::vector<glm::vec3> edges;
    edges.reserve(corners.size() + 1);
    for (const Index each : corners) {
        const glm::vec3 in = inward(each);
        const glm::vec3 out = outward(each);
        const glm::vec3 normal = faceNormal(*mesh_, mesh_->edge(each)->face());
        const bool open = in != glm::vec3(0.0F) && out != glm::vec3(0.0F);
        weighted += normal * (open ? angleBetween(in, out) : 0.0F);
        plain += normal;
        edges.push_back(in);
    }
    if (!closed) {
        edges.push_back(outward(corners.back()));
    }
    fan.normal = unit(weighted);
    if (fan.normal == glm::vec3(0.0F)) {
        fan.normal = unit(plain);
    }
    fan.cancels = fan.normal == glm::vec3(0.0F);
    space(&fan, edges, closed);

    const std::size_t index = fans_.size();
    fans_.push_back(fan);
    for (const Index each : corners) {
        fanOf_[each] = index;
    }
}

};  // namespace v3d::brep::internal
