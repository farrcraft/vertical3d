/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/geometry/Hit.h>
#include <moya/libmoya/kernel/geometry/Ray.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/Value.h>
#include <moya/tests/support/Tracing.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

/** What the cases of figures share: parts that lie in one plane, and what a ray should meet. **/
namespace v3d::moya::tracing::figures {

/** One part: a rectangle in the plane of z = 0, and its number in the figure's order. **/
struct Panel {
    glm::vec2 low { 0.0F };
    glm::vec2 high { 0.0F };
    std::int32_t order { 0 };

    bool holds(const glm::vec2 & at) const {
        return at.x > low.x && at.x < high.x && at.y > low.y && at.y < high.y;
    }
};

/** A panel's two triangles. **/
inline std::vector<glm::vec3> trianglesOf(const Panel & panel) {
    const glm::vec3 one { panel.low, 0.0F };
    const glm::vec3 two { panel.high.x, panel.low.y, 0.0F };
    const glm::vec3 three { panel.high, 0.0F };
    const glm::vec3 four { panel.low.x, panel.high.y, 0.0F };
    return { one, two, three, one, three, four };
}

/** Names an instance a part of a figure. **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the figure, then the number in it
inline void part(scene::Scene & scene, const scene::Handle & instance, std::int32_t figure, std::int32_t order) {
    scene.set(instance, "figure", scene::Value::integer(figure));
    scene.set(instance, "order", scene::Value::integer(order));
}

/**
 * Panels that overlap at random over a square from the origin to a side. Their numbers are all
 * different, and run against the order the panels are listed in.
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - how many, then the square's side
inline std::vector<Panel> panels(std::size_t count, float side, std::uint32_t & seed) {
    std::vector<Panel> out;
    for (std::size_t i = 0; i < count; ++i) {
        const glm::vec2 low = glm::vec2 { next(seed), next(seed) } * side * 0.6F;
        const glm::vec2 size = (glm::vec2 { next(seed), next(seed) } * side * 0.35F) + (side * 0.05F);
        out.push_back(Panel { .low = low, .high = low + size, .order = static_cast<std::int32_t>((i * 7U) % count) - 3 });
    }
    return out;
}

/** The panel in front at a place, or the number of panels where none holds it. **/
inline std::size_t frontAt(const std::vector<Panel> & panels, const glm::vec2 & at) {
    std::size_t out = panels.size();
    for (std::size_t i = 0; i < panels.size(); ++i) {
        if (panels[i].holds(at) && (out == panels.size() || panels[i].order > panels[out].order)) {
            out = i;
        }
    }
    return out;
}

/** Places each panel as a part of a figure, in a group or the world. It gives their instances. **/
inline std::vector<scene::Handle> placed(scene::Scene & scene, const std::string & name, const std::vector<Panel> & panels, std::int32_t figure,
    const scene::Handle & group, const glm::mat4 & transform) {
    std::vector<scene::Handle> out;
    for (const Panel & panel : panels) {
        const std::string named = name + " " + std::to_string(out.size());
        out.push_back(instanced(scene, named, mesh(scene, named, trianglesOf(panel)), group, transform));
        part(scene, out.back(), figure, panel.order);
    }
    return out;
}

/**
 * Two figures of panels in a group that is placed twice, once turned, so the scene holds four. Two
 * scattered meshes lie among them, one of which is a part in a third figure of one part. The scene
 * is about 100 across.
 **/
inline void mixed(scene::Scene & scene, std::uint32_t & seed) {
    const scene::Handle group = scene.create("group", "drawing");
    placed(scene, "first", panels(24, 60.0F, seed), 1, group, moved(0.0F, 0.0F, 30.0F));
    placed(scene, "second", panels(24, 60.0F, seed), 2, group, moved(10.0F, 10.0F, 45.0F));
    instanced(scene, "drawing", group, {}, glm::mat4(1.0F));
    instanced(scene, "drawing turned", group, {}, randomly(40.0F, seed));
    instanced(scene, "chaff", mesh(scene, "chaff", scattered(400, 100.0F, 8.0F, seed)), {}, glm::mat4(1.0F));
    part(scene, instanced(scene, "tangle", mesh(scene, "tangle", scattered(100, 100.0F, 12.0F, seed)), {}, glm::mat4(1.0F)), 3, 0);
}

};  // namespace v3d::moya::tracing::figures
