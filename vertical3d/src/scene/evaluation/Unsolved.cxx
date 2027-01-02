/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Unsolved.h"

#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <iterator>

#include "Evaluation.h"
#include "Placed.h"

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::editor::scene::evaluation {

/**
 **/
Evaluation unsolved(const Scene& scene, const Evaluation& shown) {
    const auto solved = [&shown](const boost::shared_ptr<item::Item>& item) { return shown.placed(item->id()).solved.has_value(); };
    if (std::ranges::none_of(scene.items(), solved)) {
        return shown;
    }
    Evaluation made(boost::make_shared<Evaluation>(shown));
    Items open;
    for (const boost::shared_ptr<item::Item>& each : scene.items()) {
        // one beneath another that is solved is come to from that one
        if (solved(each) && std::ranges::none_of(scene.ancestors(each->id()), solved)) {
            open.push_back(each);
        }
    }
    while (!open.empty()) {
        const boost::shared_ptr<item::Item> item = open.back();
        open.pop_back();
        const boost::shared_ptr<item::Item> parent = scene.parent(item->id());
        const Placed above = parent ? made.placed(parent->id()) : Placed();
        made.place(item->id(), under(shown.pose(*item), parent ? &above : nullptr));
        std::ranges::copy(scene.children(item->id()), std::back_inserter(open));
    }
    return made;
}

};  // namespace v3d::editor::scene::evaluation
