/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Parts.h"

#include "Components.h"
#include "Curve.h"
#include "CurveParts.h"
#include "Item.h"
#include "Mesh.h"

#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/curve/Bezier.h>
#include <api/curve/Curves.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/outline/Edges.h>
#include <vertical3d/src/scene/item/flat/outline/Parts.h>
#include <vertical3d/src/scene/item/flat/outline/Path.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/lattice/Lattice.h>

#include <algorithm>
#include <cstddef>
#include <variant>

namespace v3d::editor::scene::item {

/**
 **/
bool hasKind(const Item& item, Component kind) {
    switch (item.kind()) {
        case Item::Kind::Mesh:
            return kind != Component::Handle;
        case Item::Kind::Lattice:
            return kind == Component::Vertex;
        case Item::Kind::Curve: {
            if (kind == Component::Vertex) {
                return true;
            }
            if (kind != Component::Handle) {
                return false;
            }
            const v3d::curve::Curves& curves = *static_cast<const Curve&>(item).geometry();
            for (std::size_t index = 0; index < curves.size(); index++) {
                if (std::holds_alternative<v3d::curve::Bezier>(curves.curve(index).shape)) {
                    return true;
                }
            }
            return false;
        }
        case Item::Kind::Camera:
        case Item::Kind::Light:
        case Item::Kind::Group:
        case Item::Kind::Joint:
        case Item::Kind::Joint2D:
            break;
        case Item::Kind::Figure:
            return std::ranges::any_of(static_cast<const flat::Figure&>(item).setup().attachments, [kind](const flat::Attachment& each) {
                return (kind == Component::Vertex && flat::outline::pointCount(each) > 0) || (kind == Component::Edge && flat::outline::edgeCount(each) > 0) ||
                    (kind == Component::Handle && std::holds_alternative<flat::outline::Path>(each.shape));
            });
    }
    return false;
}

/**
 **/
bool holds(const Item& item, Component kind, v3d::brep::Index part) {
    if (item.kind() == Item::Kind::Mesh) {
        const v3d::brep::BRep& mesh = *static_cast<const Mesh&>(item).geometry();
        switch (kind) {
            case Component::Vertex:
                return part < mesh.vertexCount();
            case Component::Edge:
                return part < mesh.edgeCount();
            case Component::Face:
                return part < mesh.faceCount();
            case Component::Handle:
                break;
        }
        return false;
    }
    if (item.kind() == Item::Kind::Figure) {
        const flat::Setup& setup = static_cast<const flat::Figure&>(item).setup();
        return (kind == Component::Vertex && flat::outline::pointAt(setup, part)) || (kind == Component::Edge && flat::outline::hasEdge(setup, part)) ||
            (kind == Component::Handle && flat::outline::handleAt(setup, part));
    }
    if (item.kind() == Item::Kind::Lattice) {
        return kind == Component::Vertex && part < static_cast<const lattice::Lattice&>(item).cage().size();
    }
    if (item.kind() == Item::Kind::Curve) {
        const v3d::curve::Curves& curves = *static_cast<const Curve&>(item).geometry();
        switch (kind) {
            case Component::Vertex:
                return pointAt(curves, part).has_value();
            case Component::Handle:
                return handleAt(curves, part).has_value();
            case Component::Edge:
            case Component::Face:
                break;
        }
    }
    return false;
}

};  // namespace v3d::editor::scene::item
