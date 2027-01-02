/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Rigs.h"

#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/Scene.h>

#include <cstddef>
#include <utility>

#include "Source.h"
#include "Translation.h"

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::editor::scene::figure {

/**
 **/
Rigs::Made Rigs::of(const Scene& scene, const item::flat::Figure& figure) {
    const Scene::Revision now = scene.revision();
    const auto kept = kept_.find(figure.id());
    if (kept != kept_.end() && kept->second.revision == now) {
        return kept->second.translation;
    }
    Source source = Source::of(scene, figure);
    if (kept != kept_.end() && kept->second.source == source) {
        kept->second.revision = now;
        return kept->second.translation;
    }
    // a figure that has left the scene is not asked for again, so its rig is dropped here
    std::erase_if(kept_, [&scene](const auto& each) { return !scene.item(each.first); });
    made_++;
    const bool before = kept != kept_.end() && kept->second.translation;
    const Made made = (before ? Translation::of(source, **kept->second.translation, kept->second.source) : Translation::of(source))
        .transform([](Translation&& fresh) { return boost::shared_ptr<const Translation>(boost::make_shared<Translation>(std::move(fresh))); });
    kept_.insert_or_assign(figure.id(), Kept{ .revision = now, .source = std::move(source), .translation = made });
    return made;
}

/**
 **/
std::size_t Rigs::made() const noexcept {
    return made_;
}

};  // namespace v3d::editor::scene::figure
