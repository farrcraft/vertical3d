/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Paint.h"

#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/weight/brush/Brush.h>
#include <api/brep/weight/brush/Coat.h>
#include <api/brep/weight/brush/Eye.h>
#include <api/brep/weight/brush/Keeping.h>
#include <api/brep/weight/brush/Paint.h>
#include <api/brep/weight/brush/Reflection.h>
#include <api/brep/weight/brush/Stroke.h>
#include <api/brep/weight/Groups.h>
#include <api/type/Failure.h>
#include <api/type/geometry/Plane.h>
#include <vertical3d/src/command/figure/Change.h>
#include <vertical3d/src/command/figure/mesh/Freed.h>
#include <vertical3d/src/command/figure/mesh/Seams.h>
#include <vertical3d/src/document/Counted.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/figure/mesh/Bending.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Setup.h>

#include <algorithm>
#include <cstddef>
#include <expected>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "Change.h"
#include "Painting.h"

#include <boost/shared_ptr.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::command::weight {

namespace {

namespace brep = v3d::brep;
namespace brush = v3d::brep::weight::brush;

/**
 * Add the mirror image of a stroke to what it paints: in the group on the other side, or in the one
 * it paints already when that has no side.
 * @param reflection the mesh matched across the plane, or null to match it here
 * @return nothing, or why there is no image
 **/
std::expected<void, v3d::type::Failure> mirror(brep::BRep* mesh, const std::string& group, const v3d::type::geometry::Plane& plane,
    const brush::Reflection* reflection, std::vector<brush::Coat>* coats) {
    std::optional<brush::Reflection> made;
    if (reflection == nullptr) {
        std::expected<brush::Reflection, v3d::type::Failure> matched = brush::Reflection::of(*mesh, plane);
        if (!matched) {
            return std::unexpected(matched.error());
        }
        reflection = &made.emplace(std::move(*matched));
    }
    brush::Coat& first = coats->front();
    const std::vector<float> image = reflection->across(first.shares);
    const bool reached = std::ranges::any_of(image, [](float share) { return share > 0.0F; });
    if (!reached) {
        return {};
    }
    const std::optional<std::string> opposite = brep::weight::oppositeOf(group);
    if (!opposite) {
        std::ranges::transform(first.shares, image, first.shares.begin(), [](float own, float across) { return std::max(own, across); });
        return {};
    }
    std::optional<brep::Index> place = brep::weight::groupNamed(*mesh, *opposite);
    if (!place) {
        const std::expected<brep::Index, v3d::type::Failure> added = brep::weight::addGroup(*mesh, *opposite);
        if (!added) {
            return std::unexpected(added.error());
        }
        place = *added;
    }
    coats->push_back({ .group = *place, .shares = image });
    return {};
}

/**
 * Whether any of a stroke's coats reaches a point.
 **/
bool reaches(const std::vector<brush::Coat>& coats, std::size_t point) {
    return std::ranges::any_of(coats, [point](const brush::Coat& coat) { return coat.shares[point] > 0.0F; });
}

/**
 * Take the points that a weld of a figure's mesh holds out of a stroke.
 * @return what to say of them after what the change did, or a refusal when a weld holds every point
 *         the stroke reaches
 **/
std::expected<std::string, v3d::type::Failure> leaveHeld(const figure::Change::Subject& part, const scene::item::flat::Attachment& attachment,
    std::vector<brush::Coat>* coats) {
    if (coats->front().shares.size() != attachment.geometry()->vertexCount()) {
        // it is no stroke on this mesh, which painting it refuses
        return std::string();
    }
    std::vector<brep::Index> reached;
    for (std::size_t point = 0; point < coats->front().shares.size(); point++) {
        if (reaches(*coats, point)) {
            reached.push_back(static_cast<brep::Index>(point));
        }
    }
    return figure::mesh::freeOf(part.figure->setup(), attachment, reached).transform([&](const figure::mesh::Freed& freed) {
        for (const brep::Index point : reached) {
            // both lists rise
            if (!std::ranges::binary_search(freed.points, point)) {
                for (brush::Coat& coat : *coats) {
                    coat.shares[point] = 0.0F;
                }
            }
        }
        return freed.said;
    });
}

/**
 * What a stroke keeps of a mesh's weights, or a failure when a locked group is not one of the mesh.
 **/
std::expected<brush::Keeping, v3d::type::Failure> keepingOf(const Change::Subject& subject, const brep::BRep& mesh, const Painting& painting) {
    brush::Keeping keeping{ .limit = painting.limit, .whole = painting.whole };
    for (const std::string& group : painting.locked) {
        const std::expected<brep::Index, v3d::type::Failure> place = subject.placeOf(mesh, group);
        if (!place) {
            return std::unexpected(place.error());
        }
        keeping.locked.push_back(*place);
    }
    return keeping;
}

/**
 * What a stroke painted, in words.
 **/
std::string saidOf(const Change::Subject& subject, const brep::BRep& mesh, const std::string& group, const std::vector<brush::Coat>& coats) {
    std::size_t reached = 0;
    for (std::size_t point = 0; point < coats.front().shares.size(); point++) {
        reached += reaches(coats, point) ? 1 : 0;
    }
    const std::string points = subject.part ? document::counted(reached, "point", "points") : document::counted(reached, "vertex", "vertices");
    const std::string said = "painted " + points + " of " + subject.name() + " in " + group;
    return coats.size() > 1 ? said + " and " + mesh.groups()[coats.back().group] : said;
}

/**
 * Begin a stroke on a mesh of a figure, where the joints bend it.
 **/
std::expected<brush::Stroke, v3d::type::Failure> begun(const figure::Change::Subject& part, const brush::Brush& brush, const std::optional<brush::Eye>& eye) {
    scene::item::flat::Setup setup = part.figure->setup();
    return figure::Change::regionOf(&setup, part).and_then([&](const scene::item::flat::Attachment* attachment) {
        return scene::figure::mesh::bent(*part.scene, *part.figure, *attachment);
    }).and_then([&](const boost::shared_ptr<brep::BRep>& bent) {
        return brush::Stroke::on(*bent, part.scene->evaluate().placed(part.figure->id()).world, brush, eye);
    });
}

};  // namespace

/**
 **/
std::expected<std::vector<float>, v3d::type::Failure> stroked(const Change::Subject& subject, const brush::Brush& brush, const std::vector<glm::vec3>& places,
    const std::optional<brush::Eye>& eye) {
    if (!subject.scene || (!subject.mesh && !subject.part)) {
        return v3d::type::fail("a mesh is given");
    }
    if (const auto painted = subject.painted(); !painted) {
        return std::unexpected(painted.error());
    }
    if (places.empty()) {
        return v3d::type::fail("a stroke has at least one place");
    }
    const scene::evaluation::Evaluation shown = subject.scene->evaluate();
    std::expected<brush::Stroke, v3d::type::Failure> stroke = subject.part ? begun(*subject.part, brush, eye) :
        brush::Stroke::on(*shown.shape(*subject.mesh).geometry, shown.placed(subject.mesh->id()).world, brush, eye);
    if (!stroke) {
        return std::unexpected(stroke.error());
    }
    for (const glm::vec3& place : places) {
        if (const auto drawn = stroke->to(place); !drawn) {
            return std::unexpected(drawn.error());
        }
    }
    if (stroke->reached() == 0) {
        return v3d::type::fail(std::string("the stroke reaches no ") + (subject.part ? "point" : "vertex") + " of " + subject.name());
    }
    return stroke->shares();
}

/**
 **/
Change::Made paint(const Change::Subject& subject, const Painting& painting, const std::vector<float>& shares, const brush::Reflection* reflection) {
    return Change::make(subject, "paint weights", [&](brep::BRep* mesh) -> std::expected<std::string, v3d::type::Failure> {
        const std::expected<brush::Keeping, v3d::type::Failure> keeping = keepingOf(subject, *mesh, painting);
        if (!keeping) {
            return std::unexpected(keeping.error());
        }
        const std::expected<brep::Index, v3d::type::Failure> place = subject.placeOf(*mesh, painting.group);
        if (!place) {
            return std::unexpected(place.error());
        }
        std::vector<brush::Coat> coats{ { .group = *place, .shares = shares } };
        if (painting.mirror) {
            if (const auto mirrored = mirror(mesh, painting.group, *painting.mirror, reflection, &coats); !mirrored) {
                return std::unexpected(mirrored.error());
            }
        }
        std::string left;
        if (subject.part) {
            const auto freed = subject.attachment().and_then([&](const scene::item::flat::Attachment* held) { return leaveHeld(*subject.part, *held, &coats); });
            if (!freed) {
                return std::unexpected(freed.error());
            }
            left = *freed;
        }
        return brush::paint(*mesh, coats, painting.brush, *keeping).transform([&](bool /*changed*/) { return saidOf(subject, *mesh, painting.group, coats) + left; });
    });
}

};  // namespace v3d::editor::command::weight
