/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Copy.h"

#include <api/brep/BRep.h>
#include <api/curve/Curves.h>

#include <stdexcept>

#include "Camera.h"
#include "Curve.h"
#include "flat/Figure.h"
#include "flat/Joint.h"
#include "Group.h"
#include "Item.h"
#include "Joint.h"
#include "lattice/Lattice.h"
#include "Light.h"
#include "Mesh.h"

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::editor::scene::item {

namespace {

boost::shared_ptr<Item> copied(const Mesh& mesh) {
    const boost::shared_ptr<Mesh> made = boost::make_shared<Mesh>(boost::make_shared<v3d::brep::BRep>(*mesh.geometry()));
    made->materials(mesh.materials());
    made->deformers(mesh.deformers());
    return made;
}

boost::shared_ptr<Item> copied(const Curve& curve) {
    const boost::shared_ptr<Curve> made = boost::make_shared<Curve>(boost::make_shared<v3d::curve::Curves>(*curve.geometry()));
    made->style(curve.style());
    return made;
}

boost::shared_ptr<Item> copied(const Joint& joint) {
    const boost::shared_ptr<Joint> made = boost::make_shared<Joint>();
    made->rest(joint.rest());
    made->axis(joint.axis());
    made->length(joint.length());
    return made;
}

boost::shared_ptr<Item> copied(const flat::Joint& joint) {
    const boost::shared_ptr<flat::Joint> made = boost::make_shared<flat::Joint>();
    made->pose(joint.pose());
    made->length(joint.length());
    made->givenName(joint.givenName());
    return made;
}

boost::shared_ptr<Item> copied(const flat::Figure& figure) {
    const boost::shared_ptr<flat::Figure> made = boost::make_shared<flat::Figure>();
    // a figure in no scene can have a default skin with no id, which a new figure has already
    if (figure.setup() != made->setup() && !made->setup(figure.setup())) {
        throw std::logic_error("a figure's own records are refused");
    }
    made->lit(figure.lit());
    return made;
}

/**
 * What the item's kind holds, in a new item of the kind.
 **/
boost::shared_ptr<Item> ofKind(const Item& item) {
    switch (item.kind()) {
        case Item::Kind::Mesh:
            return copied(static_cast<const Mesh&>(item));
        case Item::Kind::Camera: {
            const boost::shared_ptr<Camera> made = boost::make_shared<Camera>();
            made->lens(static_cast<const Camera&>(item).lens());
            return made;
        }
        case Item::Kind::Light: {
            const boost::shared_ptr<Light> made = boost::make_shared<Light>();
            made->emission(static_cast<const Light&>(item).emission());
            return made;
        }
        case Item::Kind::Group:
            return boost::make_shared<Group>();
        case Item::Kind::Curve:
            return copied(static_cast<const Curve&>(item));
        case Item::Kind::Joint:
            return copied(static_cast<const Joint&>(item));
        case Item::Kind::Joint2D:
            return copied(static_cast<const flat::Joint&>(item));
        case Item::Kind::Figure:
            return copied(static_cast<const flat::Figure&>(item));
        case Item::Kind::Lattice: {
            const boost::shared_ptr<lattice::Lattice> made = boost::make_shared<lattice::Lattice>();
            made->cage(static_cast<const lattice::Lattice&>(item).cage());
            return made;
        }
    }
    throw std::logic_error("an item of a kind that is not one of Item::Kind");
}

};  // namespace

/**
 **/
boost::shared_ptr<Item> copyOf(const Item& item) {
    boost::shared_ptr<Item> made = ofKind(item);
    made->name(item.name());
    made->placement(item.placement());
    made->order(item.order());
    made->shown(item.shown());
    return made;
}

};  // namespace v3d::editor::scene::item
