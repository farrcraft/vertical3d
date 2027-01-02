/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Reading.h"

#include <vertical3d/src/scene/exchange/painted/Layer.h>
#include <vertical3d/src/scene/Figures.h>
#include <vertical3d/src/scene/image/File.h>
#include <vertical3d/src/scene/image/Layer.h>
#include <vertical3d/src/scene/image/Part.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/flat/Slot.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <map>
#include <set>
#include <string>
#include <unordered_set>
#include <vector>

#include "Follow.h"
#include "Match.h"
#include "Newcomers.h"

#include <boost/shared_ptr.hpp>
#include <glm/vec2.hpp>

namespace v3d::editor::scene::exchange::painted::again {

namespace {

/**
 * How many of some parts a figure shows, in any skin.
 **/
std::size_t shownOf(const item::flat::Setup& setup, const std::set<std::int64_t>& parts) {
    std::set<std::int64_t> shown;
    for (const item::flat::Attachment& each : setup.attachments) {
        std::ranges::copy_if(each.images(), std::inserter(shown, shown.end()), [&parts](std::int64_t part) { return parts.contains(part); });
    }
    return shown.size();
}

std::string sized(const glm::uvec2& size) {
    return std::to_string(size.x) + " by " + std::to_string(size.y);
}

/**
 * Give each part the layer it is, and each new layer a part.
 *
 * @param made whose file is the record as it is
 * @param parts receives the id of each layer's part
 * @return each layer that grew
 **/
std::map<std::int64_t, Growth> take(const std::vector<Layer>& layers, const std::vector<Match>& matches, std::vector<std::int64_t>* parts, Reading* made) {
    std::map<std::int64_t, Growth> grown;
    std::unordered_set<std::string> names;
    for (const image::Part& part : made->file.parts) {
        names.insert(part.name);
    }
    for (std::size_t each = 0; each < layers.size(); each++) {
        const Match& match = matches[each];
        const image::Layer now{ .id = layers[each].id, .name = layers[each].name, .frame = match.frame, .image = match.image };
        if (!match.part) {
            const std::string name = Scene::unused(layers[each].called, names);
            names.insert(name);
            made->file.parts.push_back({ .id = made->next++, .name = name, .layer = now });
            parts->push_back(made->file.parts.back().id);
            made->added++;
            continue;
        }
        image::Part& part = made->file.parts[*match.part];
        const image::Layer before = part.layer.value_or(image::Layer());
        if (match.by == Match::By::Pixels || match.by == Match::By::Id) {
            made->notes.push_back("the layer " + now.name + " is taken for the layer " + before.name + ", by its " +
                (match.by == Match::By::Id ? "id alone" : "pixels"));
        }
        made->repainted += now.image == before.image ? 0 : 1;
        made->renamed += now.name == before.name ? 0 : 1;
        if (now.frame != before.frame) {
            grown.emplace(part.id, Growth{ .before = before.frame, .after = now.frame });
        }
        part.layer = now;
        parts->push_back(part.id);
    }
    return grown;
}

/**
 * Mark each part whose layer is gone.
 * @param there the ids of the parts whose layer is not
 **/
void lose(const std::set<std::int64_t>& there, Reading* made) {
    for (image::Part& part : made->file.parts) {
        if (part.layer && !part.layer->missing && !there.contains(part.id)) {
            part.layer->missing = true;
            made->missing++;
            made->notes.push_back("the layer " + part.layer->name + " is missing. The part " + part.name + " keeps the picture it had");
        }
    }
}

/**
 * Take what shows a part out of a figure, with each slot that is left with nothing by it.
 **/
void takeOut(std::int64_t part, item::flat::Setup* setup, std::vector<std::string>* notes) {
    std::set<std::int64_t> showing;
    std::set<std::int64_t> slots;
    for (const item::flat::Attachment& each : setup->attachments) {
        if (std::ranges::find(each.images(), part) != each.images().end()) {
            showing.insert(each.id);
            slots.insert(each.slot);
        }
    }
    if (showing.empty()) {
        return;
    }
    const item::flat::Setup before = *setup;
    setup->withoutAttachments(showing);
    setup->withoutSlots([&](const item::flat::Slot& slot) {
        return slots.contains(slot.id) && std::ranges::find(setup->attachments, slot.id, &item::flat::Attachment::slot) == setup->attachments.end();
    });
    for (const item::flat::Attachment& each : before.attachments) {
        if (setup->attachment(each.id) == nullptr) {
            notes->push_back("the " + std::string(each.kind()) + " " + each.name + " is taken out of the slot " + before.slot(each.slot)->name +
                (setup->slot(each.slot) == nullptr ? ", and the slot with it" : ""));
        }
    }
}

};  // namespace

/**
 **/
Reading Reading::of(const Scene& scene, const image::File& held, const glm::uvec2& canvas, const std::vector<Layer>& layers, const std::vector<Match>& matches,
    std::int64_t gone) {
    Reading made{ .file = held, .next = scene.nextDocumentId() };
    if (canvas != held.size) {
        made.notes.push_back("the canvas has " + sized(canvas) + " pixels, and had " + sized(held.size) + ". A layer's place is measured from its top left corner");
    }
    made.file.size = canvas;
    std::set<std::int64_t> known;
    for (const image::Part& part : held.parts) {
        if (part.layer) {
            known.insert(part.id);
        }
    }
    std::vector<std::int64_t> parts;
    const std::map<std::int64_t, Growth> grown = take(layers, matches, &parts, &made);
    std::erase_if(made.file.parts, [gone](const image::Part& part) { return part.id == gone; });
    lose(std::set<std::int64_t>(parts.begin(), parts.end()), &made);

    const std::vector<boost::shared_ptr<item::flat::Figure>> figures = figuresOf(scene);
    std::size_t most = 0;
    for (const boost::shared_ptr<item::flat::Figure>& figure : figures) {
        most = std::max(most, shownOf(figure->setup(), known));
    }
    for (const boost::shared_ptr<item::flat::Figure>& figure : figures) {
        item::flat::Setup setup = figure->setup();
        follow(grown, &setup, &made.notes);
        if (gone != 0) {
            takeOut(gone, &setup, &made.notes);
        }
        if (most > 0 && shownOf(figure->setup(), known) == most) {
            Newcomers newcomers(scene, *figure, made.file, layers, parts);
            for (std::size_t each = 0; each < layers.size(); each++) {
                if (!matches[each].part) {
                    newcomers.add(each, &setup, &made.next, &made.notes);
                }
            }
        }
        if (setup != figure->setup()) {
            made.figures.emplace_back(figure, setup);
        }
    }
    if (most == 0 && made.added > 0) {
        made.notes.emplace_back("no figure shows the file, so nothing shows its new layers");
    }
    return made;
}

};  // namespace v3d::editor::scene::exchange::painted::again
