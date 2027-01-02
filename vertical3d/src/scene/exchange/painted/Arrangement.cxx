/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Arrangement.h"

#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <cstddef>
#include <functional>
#include <optional>
#include <ranges>
#include <string>
#include <unordered_set>
#include <vector>

#include "Layer.h"

namespace v3d::editor::scene::exchange::painted {

namespace {

using Names = std::unordered_set<std::string>;

/**
 * The slot a layer asks for by name.
 **/
const std::string& wantedBy(const Layer& layer) {
    return layer.slot ? *layer.slot : layer.called;
}

/**
 * The index of a skin, which is added when there is none of its name.
 **/
std::size_t skinOf(const Layer& layer, std::vector<std::string>* skins) {
    if (!layer.skin) {
        return 0;
    }
    const auto found = std::ranges::find(*skins, *layer.skin);
    const std::size_t index = static_cast<std::size_t>(found - skins->begin());
    if (found == skins->end()) {
        skins->push_back(*layer.skin);
    }
    return index;
}

/**
 * The names a skin has in a slot.
 **/
Names namesIn(const Arrangement& made, const Arrangement::Slot& slot, std::size_t skin) {
    Names names;
    for (const std::size_t index : slot.layers) {
        if (made.layers[index].skin == skin) {
            names.insert(made.layers[index].name);
        }
    }
    return names;
}

/**
 * Put the next layer in its slot, which is added when there is none it can go in.
 * @param names those the slots have or ask for
 **/
void put(const Layer& layer, Names* names, Arrangement* made) {
    const std::size_t index = made->layers.size();
    const std::size_t skin = skinOf(layer, &made->skins);
    const std::string& wanted = wantedBy(layer);
    const auto takes = [&](const Arrangement::Slot& slot) {
        return slot.wanted == wanted && (layer.slot || !namesIn(*made, slot, skin).contains(slot.name));
    };
    auto slot = std::ranges::find_if(made->slots, takes);
    if (slot == made->slots.end()) {
        const bool first = std::ranges::find(made->slots, wanted, &Arrangement::Slot::wanted) == made->slots.end();
        const std::string name = first ? wanted : Scene::unused(wanted, *names);
        names->insert(name);
        slot = made->slots.insert(made->slots.end(), { .name = name, .wanted = wanted });
    }
    made->layers.push_back({ .name = layer.slot ? Scene::unused(layer.called, namesIn(*made, *slot, skin)) : slot->name, .skin = skin });
    slot->layers.push_back(index);
}

/**
 * The layer that shows for a name in a slot, or none when neither the skin worn nor the default one
 * has it.
 **/
std::optional<std::size_t> showing(const Arrangement& made, const Arrangement::Slot& slot, const std::string& name) {
    std::optional<std::size_t> found;
    for (const std::size_t index : slot.layers) {
        const Arrangement::Placed& placed = made.layers[index];
        if (placed.name == name && (placed.skin == made.worn || (placed.skin == 0 && !found))) {
            found = index;
        }
    }
    return found;
}

/**
 * The layer whose name a slot shows, or none.
 **/
std::optional<std::size_t> chosenFor(const Arrangement& made, const Arrangement::Slot& slot, const std::vector<Layer>& layers) {
    for (const std::size_t index : slot.layers | std::views::reverse) {
        const std::size_t skin = made.layers[index].skin;
        if (layers[index].visible && (skin == 0 || skin == made.worn)) {
            return index;
        }
    }
    for (const std::size_t index : slot.layers | std::views::reverse) {
        const Arrangement::Placed& placed = made.layers[index];
        if (placed.skin != 0 && placed.skin != made.worn && layers[index].visibleInSkin && !showing(made, slot, placed.name)) {
            return index;
        }
    }
    return std::nullopt;
}

/**
 * Note each layer the painting shows that the figure does not, and each whose blend mode is not
 * its slot's.
 **/
void note(const std::vector<Layer>& layers, Arrangement* made) {
    std::vector<bool> unseen(made->skins.size(), false);
    for (const Arrangement::Slot& slot : made->slots) {
        const std::optional<std::size_t> shown = showing(*made, slot, slot.shows);
        for (const std::size_t index : slot.layers) {
            const std::string what = "the layer " + layers[index].name;
            const std::size_t skin = made->layers[index].skin;
            if (layers[index].blend != slot.blend) {
                made->notes.push_back(what + " is in the slot " + slot.name + ", which has another blend mode");
            }
            if (!layers[index].visible || shown == index) {
                continue;
            }
            if (skin == 0 || skin == made->worn) {
                made->notes.push_back(what + " does not show, since the slot " + slot.name + " shows " + layers[shown.value_or(slot.place)].name);
            } else {
                unseen[skin] = true;
            }
        }
    }
    for (std::size_t skin = 0; skin < unseen.size(); skin++) {
        if (unseen[skin]) {
            made->notes.push_back("the layers of the skin " + made->skins[skin] + " do not show, since the figure wears the skin " + made->skins[made->worn]);
        }
    }
}

};  // namespace

/**
 **/
Arrangement Arrangement::of(const std::vector<Layer>& layers) {
    Arrangement made{ .layers = {}, .slots = {}, .skins = { "default" }, .notes = {} };
    Names names;
    for (const Layer& layer : layers) {
        names.insert(wantedBy(layer));
    }
    for (const Layer& layer : layers) {
        put(layer, &names, &made);
    }
    for (std::size_t index = 0; index < layers.size() && made.worn == 0; index++) {
        made.worn = layers[index].visible ? made.layers[index].skin : 0;
    }
    for (Slot& slot : made.slots) {
        slot.place = slot.layers.front();
        if (const std::optional<std::size_t> chosen = chosenFor(made, slot, layers)) {
            slot.shows = made.layers[*chosen].name;
            slot.place = showing(made, slot, slot.shows).value_or(*chosen);
        }
        slot.blend = layers[slot.place].blend;
    }
    std::ranges::sort(made.slots, std::less<>(), &Slot::place);
    note(layers, &made);
    return made;
}

};  // namespace v3d::editor::scene::exchange::painted
