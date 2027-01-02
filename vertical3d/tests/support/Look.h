/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/weight/Influence.h>
#include <api/curve/Bezier.h>
#include <api/curve/BezierPoint.h>
#include <vertical3d/src/scene/constraint/Constraint.h>
#include <vertical3d/src/scene/constraint/List.h>
#include <vertical3d/src/scene/image/File.h>
#include <vertical3d/src/scene/image/Part.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Blend.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/LinkedMesh.h>
#include <vertical3d/src/scene/item/flat/Mesh.h>
#include <vertical3d/src/scene/item/flat/outline/BoundingBox.h>
#include <vertical3d/src/scene/item/flat/outline/Clipping.h>
#include <vertical3d/src/scene/item/flat/outline/Path.h>
#include <vertical3d/src/scene/item/flat/outline/Point.h>
#include <vertical3d/src/scene/item/flat/Region.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/flat/Skin.h>
#include <vertical3d/src/scene/item/flat/Slot.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>

#include <cstdint>
#include <sstream>
#include <string>
#include <variant>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <glm/mat3x3.hpp>

namespace v3d::editor::test {

/**
 * Write what an attachment of a figure has of its own, by its kind.
 **/
inline void look(const v3d::editor::scene::item::flat::Region& region, std::ostringstream* made) {
    *made << " at " << region.translation.x << " " << region.translation.y << " turned " << region.rotation << " by " << region.scale.x << " " << region.scale.y
          << " of " << region.size.x << " " << region.size.y;
}

/**
 * Write a matrix of the plane, the first two rows of each column in turn.
 **/
inline void look(const glm::mat3& matrix, std::ostringstream* made) {
    for (int column = 0; column < 3; column++) {
        *made << " " << matrix[column].x << " " << matrix[column].y;
    }
}

/**
 * Write a geometry with the weights of its points, and what its groups are bound to.
 **/
inline void look(const v3d::brep::BRep& geometry, const std::vector<v3d::editor::scene::item::flat::Mesh::Bind>& binds, std::ostringstream* made) {
    const auto* const weights = geometry.attributes().values<v3d::brep::weight::Influences>(v3d::brep::Attributes::WEIGHTS);
    *made << " of " << geometry.faceCount();
    for (v3d::brep::Index id = 0; id < geometry.vertexCount(); id++) {
        *made << " (" << geometry.vertex(id)->point().x << " " << geometry.vertex(id)->point().y << " " << geometry.vertex(id)->point().z;
        for (const v3d::brep::weight::Influence& each : weights == nullptr ? v3d::brep::weight::Influences() : (*weights)[id]) {
            *made << " " << geometry.groups()[each.group] << " " << each.weight;
        }
        *made << ")";
    }
    for (const v3d::editor::scene::item::flat::Mesh::Bind& bind : binds) {
        *made << " bound " << bind.group << " to " << bind.joint;
        look(bind.matrix, made);
    }
}

inline void look(const v3d::editor::scene::item::flat::Mesh& mesh, std::ostringstream* made) {
    *made << " a mesh";
    look(*mesh.geometry, mesh.binds, made);
    for (const v3d::editor::scene::item::flat::Mesh::Weld& weld : mesh.welds) {
        *made << " welded to " << weld.source << " within " << weld.distance;
    }
}

inline void look(const v3d::editor::scene::item::flat::outline::Clipping& clip, std::ostringstream* made) {
    *made << " a clip to " << clip.end << (clip.outside ? " outside" : " inside");
    look(*clip.geometry, clip.binds, made);
}

inline void look(const v3d::editor::scene::item::flat::outline::BoundingBox& box, std::ostringstream* made) {
    *made << " a box";
    look(*box.geometry, box.binds, made);
}

inline void look(const v3d::editor::scene::item::flat::outline::Point& point, std::ostringstream* made) {
    *made << " a point at " << point.translation.x << " " << point.translation.y << " turned " << point.rotation;
}

inline void look(const v3d::editor::scene::item::flat::outline::Path& path, std::ostringstream* made) {
    *made << " a path" << (path.curve.closed ? " closed" : "") << (path.constantSpeed ? " of constant speed" : "");
    for (const v3d::curve::BezierPoint& point : std::get<v3d::curve::Bezier>(path.curve.shape).points) {
        *made << " (" << point.left.x << " " << point.left.y << " " << point.position.x << " " << point.position.y << " " << point.right.x << " "
              << point.right.y << " " << static_cast<int>(point.leftType) << " " << static_cast<int>(point.rightType) << ")";
    }
    for (const v3d::editor::scene::item::flat::outline::Path::Bind& bind : path.binds) {
        *made << " bound to " << bind.joint;
        look(bind.matrix, made);
    }
    for (const auto& control : path.influences) {
        *made << " [";
        for (const v3d::editor::scene::item::flat::outline::Path::Influence& each : control) {
            *made << " " << each.joint << " " << each.weight;
        }
        *made << " ]";
    }
}

inline void look(const v3d::editor::scene::item::flat::LinkedMesh& linked, std::ostringstream* made) {
    *made << " linked to " << linked.source;
}

/**
 * Write a figure's records, a line for each.
 **/
inline void look(const v3d::editor::scene::item::flat::Setup& setup, std::ostringstream* made) {
    namespace flat = v3d::editor::scene::item::flat;
    const auto& [slots, attachments, skins, worn] = setup;
    for (const flat::Slot& slot : slots) {
        *made << "  slot " << slot.id << " " << slot.name << " on " << slot.joint << " shows '" << slot.shows << "' " << slot.colour.r << " " << slot.colour.g << " "
             << slot.colour.b << " " << slot.colour.a << " " << (slot.dark ? slot.dark->r : -1.0F) << " " << flat::name(slot.blend) << "\n";
    }
    for (const flat::Attachment& each : attachments) {
        *made << "  region " << each.id << " " << each.name << " in " << each.slot;
        std::visit([made](const auto& shape) {
            look(shape, made);
            if constexpr (requires { shape.colour; }) {
                *made << " " << shape.colour.r << " " << shape.colour.a << " shows " << shape.shown << " of";
            }
        }, each.shape);
        for (const std::int64_t image : each.images()) {
            *made << " " << image;
        }
        *made << "\n";
    }
    for (const flat::Skin& skin : skins) {
        *made << "  skin " << skin.id << " " << skin.name;
        for (const std::int64_t held : skin.attachments) {
            *made << " " << held;
        }
        for (const std::int64_t joint : skin.joints) {
            *made << " owns " << joint;
        }
        *made << (skin.id == worn ? " worn" : "") << "\n";
    }
}

/**
 * Everything a command of a figure can change of a scene, in words. That is each item with its id,
 * its parent, its name in the rig and its curves. Then come each figure's records in their order,
 * the constraints in theirs, and the image files. Two scenes that read the same hold the same.
 **/
inline std::string look(const v3d::editor::scene::Scene& scene) {
    namespace flat = v3d::editor::scene::item::flat;
    std::ostringstream made;
    for (const boost::shared_ptr<v3d::editor::scene::item::Item>& item : scene.items()) {
        const boost::shared_ptr<v3d::editor::scene::item::Item> parent = scene.parent(item->id());
        made << item->documentId() << " " << item->name() << " beneath " << (parent ? parent->name() : "nothing");
        if (const boost::shared_ptr<flat::Joint> joint = v3d::editor::scene::item::as<flat::Joint>(item)) {
            made << " as " << joint->rigName();
        }
        for (const auto& [path, curve] : scene.curves(item->id())) {
            made << " " << path;
        }
        made << "\n";
        const boost::shared_ptr<flat::Figure> figure = v3d::editor::scene::item::as<flat::Figure>(item);
        if (figure) {
            made << (figure->lit() ? "lit by the scene\n" : "");
            look(figure->setup(), &made);
        }
    }
    for (const v3d::editor::scene::constraint::Constraint& each : scene.constraints().constraints()) {
        made << "constraint " << each.id << " " << each.name << " " << each.kind->name() << (each.on ? " on" : " off");
        for (const auto& [setting, number] : each.numbers) {
            made << " " << setting << " " << number;
        }
        made << " poses";
        for (const std::int64_t item : each.items) {
            made << " " << item;
        }
        made << " follows " << each.target << " and " << each.pole << "\n";
    }
    for (const boost::shared_ptr<const v3d::editor::scene::image::File>& file : scene.images()) {
        made << "image " << file->name << " " << file->path << " " << file->size.x << " " << file->size.y << " at " << file->pixelsPerUnit;
        for (const v3d::editor::scene::image::Part& part : file->parts) {
            made << " " << part.id << " " << part.name;
        }
        made << "\n";
    }
    return made.str();
}

};  // namespace v3d::editor::test
