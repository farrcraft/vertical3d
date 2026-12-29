/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Drawn.h"

#include <api/animation/rig/Part.h>
#include <api/animation/rig/Rig.h>
#include <api/animation/rig/Slot.h>
#include <api/brep/Attributes.h>
#include <api/image/Factory.h>
#include <api/image/Image.h>
#include <api/image/Reader.h>
#include <api/interchange/Channel.h>
#include <api/interchange/figure/Part.h>
#include <api/interchange/Mesh.h>
#include <api/interchange/mesh/Attribute.h>
#include <api/interchange/Node.h>
#include <api/interchange/Scene.h>
#include <api/interchange/skin/Skin.h>
#include <api/type/Transform.h>
#include <vertical3d/src/scene/exchange/Export.h>
#include <vertical3d/src/scene/figure/Paint.h>
#include <vertical3d/src/scene/figure/Shown.h>
#include <vertical3d/src/scene/figure/Surface.h>
#include <vertical3d/src/scene/figure/Surfaces.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/scene/Units.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "Clips.h"
#include "Form.h"
#include "Frames.h"
#include "Placements.h"

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <glm/ext/quaternion_float.hpp>
#include <glm/geometric.hpp>
#include <glm/mat3x3.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::scene::exchange::drawn {

namespace {

namespace interchange = v3d::interchange;
namespace rig = v3d::animation::rig;
using Path = interchange::Channel::Path;

/**
 * How many of the smallest steps a number the size of the scene can take lie between two parts.
 **/
constexpr float STEPS = 16.0F;

/**
 * How far a value of a placement can be from the first one and be the same, against its length.
 **/
constexpr float STILL = 1.0e-6F;

/** A plane's matrix as one of space, which leaves the depth of a point as it is. **/
glm::mat4 inSpace(const glm::mat3& matrix) {
    return { glm::vec4(glm::vec2(matrix[0]), 0.0F, 0.0F), glm::vec4(glm::vec2(matrix[1]), 0.0F, 0.0F), glm::vec4(0.0F, 0.0F, 1.0F, 0.0F),
        glm::vec4(glm::vec2(matrix[2]), 0.0F, 1.0F) };
}

std::vector<glm::vec3> atDepth(const std::vector<glm::vec2>& points, float depth) {
    std::vector<glm::vec3> made;
    made.reserve(points.size());
    for (const glm::vec2& point : points) {
        made.emplace_back(point, depth);
    }
    return made;
}

/** The place among the parts of a moment of what a slot draws. **/
std::size_t placeOf(const Frames::Shown& shown, const std::string& slot) {
    const std::vector<rig::Part>& parts = shown.moments.front().parts;
    const auto found = std::ranges::find_if(parts, [&](const rig::Part& part) {
        return (part.kind == rig::Part::Kind::Region || part.kind == rig::Part::Kind::Mesh) && shown.translation.rig.slots[part.slot].name == slot;
    });
    return static_cast<std::size_t>(found - parts.begin());
}

std::string listed(const std::vector<std::string>& names) {
    std::string made(names.size() == 1 ? "slot " : "slots ");
    for (std::size_t each = 0; each < names.size(); each++) {
        made += (each == 0 ? "" : ", ") + names[each];
    }
    return made;
}

};  // namespace

/**
 **/
Drawn::Drawn(const Scene& scene, const Locate& locate, std::vector<std::string>* notes) :
    scene_(scene),
    locate_(locate),
    notes_(notes),
    frames_(scene, notes) {
    for (const Frames::Shown& shown : frames_.figures()) {
        joints_.insert(shown.translation.joints.ids().begin(), shown.translation.joints.ids().end());
    }
}

/**
 **/
bool Drawn::joint(const item::Item& item) const {
    return joints_.contains(item.documentId()) &&
        std::ranges::all_of(scene_.children(item.id()), [this](const boost::shared_ptr<item::Item>& each) { return joint(*each); });
}

/**
 **/
void Drawn::add(const Nodes& nodes, interchange::Scene* made) {
    std::vector<figure::Shown> figures;
    for (const Frames::Shown& shown : frames_.figures()) {
        figure::Shown whole{ .figure = shown.figure->documentId(), .rig = boost::make_shared<const rig::Rig>(shown.translation.rig), .order = shown.order };
        // each part once and uncut, since the cut is found over every frame
        std::ranges::copy_if(shown.moments.front().parts, std::back_inserter(whole.parts), [](const rig::Part& part) {
            return part.kind == rig::Part::Kind::Region || part.kind == rig::Part::Kind::Mesh;
        });
        figures.push_back(std::move(whole));
    }
    figure::Surfaces surfaces([this](const std::string& texture) { return picture(texture); });
    const figure::Surfaces::Made& drawn = surfaces.of(figures);
    for (const Frames::Shown& shown : frames_.figures()) {
        Told told{ .gap = gap() };
        for (const boost::shared_ptr<const figure::Surface>& surface : drawn) {
            if (surface->figure == shown.figure->documentId()) {
                addPart(shown, *surface, nodes, made, &told);
            }
        }
        note(shown, told);
    }
}

/**
 **/
float Drawn::gap() const {
    return STEPS * std::numeric_limits<float>::epsilon() * frames_.size();
}

/**
 **/
float Drawn::gapIn(const Frames::Shown& shown) const {
    float least = std::numeric_limits<float>::max();
    for (const Frames::Moment& moment : shown.moments) {
        // a figure that is flattened altogether has no depth to put a gap in
        if (const float across = glm::length(glm::vec3(moment.world[2])); across > 0.0F) {
            least = std::min(least, across);
        }
    }
    return gap() / (least == std::numeric_limits<float>::max() ? 1.0F : least);
}

/**
 **/
void Drawn::addPart(const Frames::Shown& shown, const figure::Surface& surface, const Nodes& nodes, interchange::Scene* made, Told* told) {
    const std::size_t place = placeOf(shown, surface.slot);
    const rig::Part& part = shown.moments.front().parts[place];
    const Clips clips = Clips::of(shown, place);
    if (clips.cut.indices.empty()) {
        return;
    }

    interchange::Mesh mesh;
    mesh.name = surface.owner + " " + surface.slot;
    mesh.indices = clips.cut.indices;
    mesh.counts.assign(mesh.indices.size() / 3, 3);
    mesh.triangulated = true;
    interchange::mesh::Attribute<glm::vec2> uvs{ .name = std::string(v3d::brep::Attributes::UV), .domain = interchange::mesh::Domain::Point, .values = {} };
    for (const figure::Cut::Point& point : clips.cut.points) {
        const glm::vec2 uv = point.mix(part.uvs);
        // the engine's v runs down the image
        uvs.values.emplace_back(uv.x, 1.0F - uv.y);
    }
    mesh.uvs.push_back(std::move(uvs));
    mesh.slots = { { .name = surface.look->material.name, .material = material(surface.look, made) } };
    mesh.faceSlots.assign(mesh.counts.size(), 0);

    interchange::Node node;
    node.name = surface.slot;
    node.parent = nodes.at(shown.figure->documentId());
    node.part = interchange::figure::Part{ .figure = shown.number, .order = surface.order, .lightless = surface.lightless };
    show(shown, part.slot, &node);
    node.mesh = made->meshes.size();
    made->meshes.push_back(std::move(mesh));
    animate(shown, Form::of(shown, place, clips.cut), static_cast<float>(surface.order) * gapIn(shown), nodes, &node, made);
    made->nodes.push_back(std::move(node));

    told->parts++;
    if (surface.look->blended) {
        told->blended.push_back(surface.slot);
    }
    if (clips.held) {
        told->held.push_back(std::format("{} (frame {})", surface.slot, frames_.numbers()[*clips.held]));
    }
    if (!picture(shown.translation.rig.images[part.image].texture)) {
        told->blank.push_back(surface.slot);
    }
}

/**
 **/
void Drawn::animate(const Frames::Shown& shown, const Form& form, float depth, const Nodes& nodes, interchange::Node* node, interchange::Scene* made) const {
    interchange::Mesh& mesh = made->meshes[*node->mesh];
    if (form.skin) {
        mesh.points = atDepth(form.skin->points, depth);
        mesh.influences = form.skin->influences;
        interchange::skin::Skin skin{ .name = shown.figure->name() };
        for (const Form::Skin::Joint& joint : form.skin->joints) {
            skin.joints.push_back({ .node = nodes.at(shown.translation.joints.ids()[joint.joint]), .inverseBind = inSpace(joint.bind) });
        }
        const auto same = std::ranges::find(made->skins, skin);
        node->skin = static_cast<std::size_t>(same - made->skins.begin());
        if (same == made->skins.end()) {
            made->skins.push_back(std::move(skin));
        }
        return;
    }
    const float rate = scene_.timeline().rate;
    if (!form.placements) {
        mesh.points = atDepth(form.places.front(), depth);
        for (std::size_t frame = 0; form.places.size() > 1 && frame < form.places.size(); frame++) {
            mesh.pointKeys.push_back({ .time = frames_.numbers()[frame] / rate, .points = atDepth(form.places[frame], depth) });
        }
        return;
    }
    const std::vector<v3d::type::Transform>& each = form.placements->each;
    mesh.points = atDepth(form.placements->points, depth);
    node->placement = each.front();
    const auto key = [&](Path path, const std::function<glm::vec4(const v3d::type::Transform&)>& of) {
        interchange::Channel channel{ .node = made->nodes.size(), .path = path };
        for (std::size_t frame = 0; frame < each.size(); frame++) {
            channel.times.push_back(frames_.numbers()[frame] / rate);
            channel.values.push_back(of(each[frame]));
        }
        const auto still = [&channel](const glm::vec4& value) { return glm::distance(value, channel.values.front()) <= STILL * glm::length(value); };
        if (!std::ranges::all_of(channel.values, still)) {
            made->channels.push_back(std::move(channel));
        }
    };
    key(Path::Translation, [](const v3d::type::Transform& at) { return glm::vec4(at.position, 0.0F); });
    key(Path::Rotation, [](const v3d::type::Transform& at) { return glm::vec4(at.rotation.x, at.rotation.y, at.rotation.z, at.rotation.w); });
    key(Path::Scale, [](const v3d::type::Transform& at) { return glm::vec4(at.scale, 0.0F); });
}

/**
 **/
void Drawn::show(const Frames::Shown& shown, std::size_t slot, interchange::Node* node) const {
    const rig::Rig& rig = shown.translation.rig;
    for (std::int32_t joint = rig.slots[slot].joint; joint >= 0; joint = rig.joints[static_cast<std::size_t>(joint)].parent) {
        const std::int64_t id = shown.translation.joints.ids()[static_cast<std::size_t>(joint)];
        const auto found = std::ranges::find(scene_.items(), id, [](const boost::shared_ptr<item::Item>& each) { return each->documentId(); });
        node->visible = node->visible && (*found)->shown().views;
        node->renders = node->renders && (*found)->shown().renders;
    }
}

/**
 **/
std::size_t Drawn::material(const boost::shared_ptr<const figure::Look>& look, interchange::Scene* made) {
    const auto [found, added] = materials_.try_emplace(look, made->materials.size());
    if (added) {
        made->looks.push_back({ .material = made->materials.size(), .blended = look->blended, .preview = look->preview });
        made->materials.push_back(look->material);
    }
    return found->second;
}

/**
 **/
const std::optional<figure::Paint::Picture>& Drawn::picture(const std::string& texture) {
    const auto [found, added] = pictures_.try_emplace(texture);
    if (added) {
        const std::string file = locate_(texture);
        if (const v3d::image::Decoded image = v3d::image::Factory().read(file)) {
            found->second = figure::Paint::Picture{ .file = file, .premultiplied = (*image)->alpha() == v3d::image::Image::Alpha::Premultiplied };
        }
    }
    return found->second;
}

/**
 **/
void Drawn::note(const Frames::Shown& shown, const Told& told) {
    std::string note = "figure " + shown.figure->name() + " is written as a mesh for each part it shows, which an import does not make a figure of";
    if (told.parts > 1) {
        note += std::format(". moya draws the parts in their order, and another program can tell it only by the gap of {:.2g} {} between them", told.gap,
            symbol(scene_.length()));
    }
    if (!told.blended.empty()) {
        note += ". A program that reads no MaterialX does not blend " + listed(told.blended) + (told.blended.size() == 1 ? " as its mode says" : " as their modes say");
    }
    if (!told.held.empty()) {
        note += ". The clip over " + listed(told.held) + " moves on the part, which keeps the cut of that frame";
    }
    if (!told.blank.empty()) {
        note += ". The image of " + listed(told.blank) + " cannot be read, so the part is white";
    }
    notes_->push_back(std::move(note));
}

};  // namespace v3d::editor::scene::exchange::drawn
