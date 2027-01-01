/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Bending.h"

#include <api/animation/rig/Part.h>
#include <api/animation/rig/Pose.h>
#include <api/animation/rig/Rig.h>
#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/figure/Shape.h>
#include <vertical3d/src/scene/figure/Source.h>
#include <vertical3d/src/scene/figure/Translation.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/LinkedMesh.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <map>
#include <numeric>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::scene::figure::mesh {

/**
 **/
std::vector<std::optional<glm::vec3>> placesOf(const v3d::brep::BRep& geometry, const std::vector<glm::vec2>& positions) {
    std::vector<std::optional<glm::vec3>> places(geometry.vertexCount());
    const std::vector<v3d::brep::Index> vertices = vertexOfEach(geometry);
    for (std::size_t point = 0; point < vertices.size() && point < positions.size(); point++) {
        places[vertices[point]] = glm::vec3(positions[point], 0.0F);
    }
    return places;
}

/**
 **/
boost::shared_ptr<v3d::brep::BRep> moved(const v3d::brep::BRep& geometry, const std::vector<std::optional<glm::vec3>>& places) {
    boost::shared_ptr<v3d::brep::BRep> made = boost::make_shared<v3d::brep::BRep>(geometry);
    for (v3d::brep::Index vertex = 0; vertex < places.size(); vertex++) {
        if (places[vertex]) {
            made->vertex(vertex)->point(*places[vertex]);
        }
    }
    return made;
}

/**
 **/
std::expected<boost::shared_ptr<v3d::brep::BRep>, v3d::type::Failure> bent(const Scene& scene, const item::flat::Figure& figure,
    const item::flat::Attachment& attachment) {
    namespace rig = v3d::animation::rig;
    const item::flat::Setup& setup = figure.setup();
    const auto* const linked = std::get_if<item::flat::LinkedMesh>(&attachment.shape);
    const item::flat::Attachment* const source = linked == nullptr ? &attachment : setup.attachment(linked->source);
    const std::expected<Translation, v3d::type::Failure> made = Translation::of(Source::of(scene, figure));
    if (!made) {
        return v3d::type::fail(figure.name() + " cannot be drawn: " + made.error().reason);
    }
    const std::optional<std::size_t> slot = made->slots.of(attachment.slot);
    const std::optional<std::size_t> place = made->attachments.of(attachment.id);
    if (!slot || !place) {
        return v3d::type::fail(attachment.name + " is not of " + figure.name());
    }
    rig::Pose pose = made->pose(scene, scene.evaluate());
    const std::vector<std::string>& names = made->rig.slots[*slot].names;
    pose.slots[*slot].attachment = static_cast<std::int32_t>(std::ranges::find(names, attachment.name) - names.begin());
    // the skin the figure wears is tried first, since it may leave out joints that another does not
    std::vector<std::size_t> skins(made->rig.skins.size());
    std::iota(skins.begin(), skins.end(), std::size_t{ 0 });
    std::swap(skins.front(), skins[made->skin(setup)]);
    std::vector<rig::Part> parts;
    for (const std::size_t skin : skins) {
        rig::parts(made->rig, pose, skin, &parts);
        const auto found = std::ranges::find_if(parts, [place](const rig::Part& part) { return part.kind == rig::Part::Kind::Mesh && part.attachment == *place; });
        if (found != parts.end()) {
            return moved(*source->geometry(), placesOf(*source->geometry(), found->positions));
        }
    }
    return v3d::type::fail(attachment.name + " is shown with no skin of " + figure.name());
}

/**
 **/
std::map<std::int64_t, std::vector<std::optional<glm::vec3>>> shownAt(const Scene& scene, const item::flat::Figure& figure) {
    namespace rig = v3d::animation::rig;
    std::map<std::int64_t, std::vector<std::optional<glm::vec3>>> found;
    const item::flat::Setup& setup = figure.setup();
    const std::expected<Translation, v3d::type::Failure> made = Translation::of(Source::of(scene, figure));
    if (!made) {
        return found;
    }
    std::vector<rig::Part> parts;
    rig::parts(made->rig, made->pose(scene, scene.evaluate()), made->skin(setup), &parts);
    for (const rig::Part& part : parts) {
        if (part.kind != rig::Part::Kind::Mesh) {
            continue;
        }
        const item::flat::Attachment& shown = setup.attachments[part.attachment];
        const auto* const linked = std::get_if<item::flat::LinkedMesh>(&shown.shape);
        const item::flat::Attachment& source = linked == nullptr ? shown : *setup.attachment(linked->source);
        found.try_emplace(source.id, placesOf(*source.geometry(), part.positions));
    }
    return found;
}

};  // namespace v3d::editor::scene::figure::mesh
