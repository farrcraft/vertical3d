/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Figures.h"

#include <api/animation/rig/Clip.h>
#include <api/animation/rig/Joint.h>
#include <api/animation/rig/Rig.h>
#include <api/animation/rig/Skin.h>
#include <api/animation/rig/Slot.h>
#include <api/interchange/figure/Figure.h>
#include <api/interchange/Scene.h>
#include <vertical3d/src/scene/exchange/Import.h>
#include <vertical3d/src/scene/exchange/Into.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Blend.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Inherit.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/Placement.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/flat/Skin.h>
#include <vertical3d/src/scene/item/flat/Slot.h>
#include <vertical3d/src/scene/item/Item.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <numeric>
#include <optional>
#include <set>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "Attachments.h"
#include "Channels.h"
#include "Names.h"
#include "Joints.h"

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>

namespace v3d::editor::scene::exchange::cutout {

namespace {

namespace rig = v3d::animation::rig;
namespace flat = item::flat;

/**
 * An attachment of a rig as a slot shows it: the attachment, the slot and the index of the name it
 * has there.
 **/
using Named = std::tuple<std::uint32_t, std::uint16_t, std::uint16_t>;

/**
 * Where a rig's setup has a joint, with angles in degrees.
 **/
flat::Placement placementOf(const rig::Joint& joint) {
    return { .translation = joint.translation, .rotation = glm::degrees(joint.rotation), .scale = joint.scale, .shear = glm::degrees(joint.shear) };
}

/**
 * The rest of a joint that stands somewhere. A scale of zero is no rest, so there it rests at 1.
 **/
flat::Placement restOf(const flat::Placement& stands) {
    flat::Placement rest = stands;
    rest.scale.x = rest.scale.x == 0.0F ? 1.0F : rest.scale.x;
    rest.scale.y = rest.scale.y == 0.0F ? 1.0F : rest.scale.y;
    return flat::valid(rest) ? rest : flat::Placement();
}

flat::Inherit inheritOf(rig::Joint::Inherit inherit) {
    switch (inherit) {
        case rig::Joint::Inherit::Normal:
            return flat::Inherit::Normal;
        case rig::Joint::Inherit::OnlyTranslation:
            return flat::Inherit::OnlyTranslation;
        case rig::Joint::Inherit::NoRotationOrReflection:
            return flat::Inherit::NoRotationOrReflection;
        case rig::Joint::Inherit::NoScale:
            return flat::Inherit::NoScale;
        case rig::Joint::Inherit::NoScaleOrReflection:
            return flat::Inherit::NoScaleOrReflection;
    }
    return flat::Inherit::Normal;
}

flat::Blend blendOf(rig::Slot::Blend blend) {
    switch (blend) {
        case rig::Slot::Blend::Normal:
            return flat::Blend::Normal;
        case rig::Slot::Blend::Additive:
            return flat::Blend::Additive;
        case rig::Slot::Blend::Multiply:
            return flat::Blend::Multiply;
        case rig::Slot::Blend::Screen:
            return flat::Blend::Screen;
    }
    return flat::Blend::Normal;
}

/**
 * The names of a rig's records.
 **/
template <typename Record>
std::vector<std::string> namesOf(const std::vector<Record>& records) {
    std::vector<std::string> names;
    names.reserve(records.size());
    for (const Record& record : records) {
        names.push_back(record.name);
    }
    return names;
}

/**
 * Words with commas between them, and an "and" before the last.
 **/
std::string listed(const std::vector<std::string>& words) {
    std::string said;
    for (std::size_t each = 0; each < words.size(); each++) {
        if (each > 0) {
            said += each + 1 == words.size() ? " and " : ", ";
        }
        said += words[each];
    }
    return said;
}

/**
 * Say what each slot shows at rest, which is nothing when no attachment that was made has the name.
 * @param names the names each slot of the rig can show
 **/
void show(const rig::Rig& source, const std::vector<std::vector<std::string>>& names, flat::Setup* setup) {
    for (std::size_t place = 0; place < source.slots.size(); place++) {
        const std::int32_t shown = source.slots[place].attachment;
        if (shown < 0 || static_cast<std::size_t>(shown) >= names[place].size()) {
            continue;
        }
        flat::Slot& slot = setup->slots[place];
        const std::string& name = names[place][static_cast<std::size_t>(shown)];
        const auto named = [&](const flat::Attachment& each) { return each.slot == slot.id && each.name == name; };
        if (std::ranges::any_of(setup->attachments, named)) {
            slot.shows = name;
        }
    }
}

};  // namespace

/**
 **/
Figures::Figures(const v3d::interchange::Scene& scene, const Into& into, std::vector<std::string>* notes) :
    scene_(scene), rate_(into.rate), clip_(into.clip), notes_(notes), pictures_(into.measure, notes), parts_(scene.nodes.size()) {
    for (const v3d::interchange::figure::Figure& figure : scene.figures) {
        if (const std::string reason = refusal(figure); !reason.empty()) {
            notes->push_back("the figure " + figure.rig.name + " is left out, because " + reason);
            continue;
        }
        take(figure);
    }
    // a joint of one figure can be the node above another's
    for (std::size_t each = 0; each < figures_.size(); each++) {
        stand(each);
    }
}

/**
 **/
std::string Figures::refusal(const v3d::interchange::figure::Figure& figure) const {
    const std::vector<rig::Joint>& joints = figure.rig.joints;
    if (joints.empty() || figure.joints.size() != joints.size()) {
        return "it does not name a node for each joint";
    }
    std::set<std::size_t> nodes;
    for (std::size_t each = 0; each < joints.size(); each++) {
        const std::size_t node = figure.joints[each];
        if (node >= parts_.size() || parts_[node].is != Part::Is::Neither || !nodes.insert(node).second) {
            return "a joint has a node that is not in the scene or is something else already";
        }
        const std::int32_t parent = joints[each].parent;
        if (parent >= 0 && (static_cast<std::size_t>(parent) >= each || figure.joints[static_cast<std::size_t>(parent)] >= node)) {
            return "a joint comes before the one above it";
        }
    }
    return {};
}

/**
 **/
void Figures::take(const v3d::interchange::figure::Figure& figure) {
    const std::size_t index = figures_.size();
    Made made{ .source = &figure, .where = "the figure " + figure.rig.name };
    made.names = distinct("joint", namesOf(figure.rig.joints), made.where, notes_);
    made.joints.assign(figure.joints.size(), 0);
    for (std::size_t each = 0; each < figure.joints.size(); each++) {
        made.rests.push_back(restOf(placementOf(figure.rig.joints[each])));
        parts_[figure.joints[each]] = { .is = Part::Is::Joint, .figure = index, .joint = each };
    }
    figures_.push_back(std::move(made));
}

/**
 **/
void Figures::stand(std::size_t figure) {
    const v3d::interchange::figure::Figure& source = *figures_[figure].source;
    std::set<std::optional<std::size_t>> stages;
    for (std::size_t each = 0; each < source.joints.size(); each++) {
        if (source.rig.joints[each].parent < 0) {
            stages.insert(scene_.nodes[source.joints[each]].parent);
        }
    }
    // a place no node has stands for joints beneath none, or beneath different ones
    const std::size_t stage = stages.size() == 1 ? stages.begin()->value_or(parts_.size()) : parts_.size();
    const auto after = [stage](std::size_t node) { return node > stage; };
    if (stage < parts_.size() && parts_[stage].is == Part::Is::Neither && std::ranges::all_of(source.joints, after)) {
        parts_[stage] = { .is = Part::Is::Figure, .figure = figure };
    }
}

/**
 **/
std::vector<std::size_t> Figures::order() const {
    // what waits on each node, and how many each still waits on
    std::vector<std::vector<std::size_t>> after(scene_.nodes.size());
    std::vector<std::size_t> waits(scene_.nodes.size(), 0);
    const auto follow = [&after, &waits](std::size_t node, std::size_t before) {
        after[before].push_back(node);
        waits[node]++;
    };
    for (std::size_t node = 0; node < scene_.nodes.size(); node++) {
        if (const std::optional<std::size_t>& parent = scene_.nodes[node].parent; parent && *parent < scene_.nodes.size()) {
            follow(node, *parent);
        }
    }
    for (const Made& made : figures_) {
        for (std::size_t each = 1; each < made.source->joints.size(); each++) {
            follow(made.source->joints[each], made.source->joints[each - 1]);
        }
    }
    std::set<std::size_t> ready;
    for (std::size_t node = 0; node < waits.size(); node++) {
        if (waits[node] == 0) {
            ready.insert(node);
        }
    }
    std::vector<std::size_t> found;
    found.reserve(waits.size());
    while (!ready.empty()) {
        const std::size_t node = *ready.begin();
        ready.erase(ready.begin());
        found.push_back(node);
        for (const std::size_t each : after[node]) {
            if (--waits[each] == 0) {
                ready.insert(each);
            }
        }
    }
    if (found.size() < waits.size()) {
        found.resize(waits.size());
        std::iota(found.begin(), found.end(), std::size_t(0));
    }
    return found;
}

/**
 **/
bool Figures::joint(std::size_t node) const {
    return parts_[node].is == Part::Is::Joint;
}

/**
 **/
boost::shared_ptr<item::Item> Figures::figure(std::size_t node) const {
    const rig::Rig& source = figures_[parts_[node].figure].source->rig;
    const boost::shared_ptr<flat::Figure> made = boost::make_shared<flat::Figure>();
    made->name(source.name.empty() ? scene_.nodes[node].name : source.name);
    made->lit(source.lit);
    return made;
}

/**
 **/
boost::shared_ptr<item::Item> Figures::item(std::size_t node) {
    if (parts_[node].is == Part::Is::Neither) {
        return {};
    }
    if (parts_[node].is == Part::Is::Figure) {
        return figure(node);
    }
    const Made& from = figures_[parts_[node].figure];
    const std::size_t index = parts_[node].joint;
    const rig::Joint& joint = from.source->rig.joints[index];
    const boost::shared_ptr<flat::Joint> made = boost::make_shared<flat::Joint>();
    made->name(from.names[index]);
    flat::Placement own;
    if (!flat::valid(placementOf(joint))) {
        own.scale = glm::vec2(joint.scale.x == 0.0F ? 0.0F : 1.0F, joint.scale.y == 0.0F ? 0.0F : 1.0F);
        notes_->push_back(from.where + " has the joint " + made->name() + " with a placement that is no rest, so it is posed from another");
    }
    made->pose({ .own = own, .rest = from.rests[index], .inherit = inheritOf(joint.inherit) });
    made->length(flat::Joint::valid(joint.length) ? joint.length : 0.0F);
    return made;
}

/**
 **/
std::optional<std::size_t> Figures::above(std::size_t node) const {
    const Made& from = figures_[parts_[node].figure];
    const std::int32_t parent = from.source->rig.joints[parts_[node].joint].parent;
    return parent < 0 ? from.item : std::optional<std::size_t>(from.joints[static_cast<std::size_t>(parent)]);
}

/**
 **/
void Figures::became(const item::Item& item, std::size_t node, std::size_t place) {
    if (parts_[node].is == Part::Is::Neither) {
        return;
    }
    Made& made = figures_[parts_[node].figure];
    if (item.kind() == item::Item::Kind::Figure) {
        made.item = place;
    } else if (item.kind() == item::Item::Kind::Joint2D) {
        made.joints[parts_[node].joint] = place;
    }
}

/**
 **/
void Figures::noteLeftOut(const Made& made) {
    const rig::Rig& source = made.source->rig;
    std::vector<std::string> kinds;
    if (!source.constraints.empty()) {
        kinds.emplace_back("constraints");
    }
    if (!source.events.empty()) {
        kinds.emplace_back("events");
    }
    if (!kinds.empty()) {
        notes_->push_back(made.where + " has " + listed(kinds) + ", which are left out");
    }
}

/**
 **/
flat::Setup Figures::setupOf(const Made& made) {
    const rig::Rig& source = made.source->rig;
    Joints joints{ .ids = {}, .names = made.names };
    for (const std::size_t place : made.joints) {
        joints.ids.push_back(static_cast<std::int64_t>(place) + 1);
    }
    std::int64_t next = 1;
    flat::Setup setup;
    const std::vector<std::string> slots = distinct("slot", namesOf(source.slots), made.where, notes_);
    std::vector<std::vector<std::string>> names;
    for (std::size_t each = 0; each < source.slots.size(); each++) {
        const rig::Slot& slot = source.slots[each];
        names.push_back(distinct("attachment", slot.names, made.where + ": the slot " + slots[each], notes_));
        setup.slots.push_back({ .id = next++, .name = slots[each], .joint = joints.ids[slot.joint], .shows = {}, .colour = slot.colour, .dark = slot.dark,
            .blend = blendOf(slot.blend) });
    }

    // each attachment once for each slot and name a skin gives it, in the rig's order
    std::map<Named, std::int64_t> ids;
    for (const rig::Skin& skin : source.skins) {
        for (const auto& [at, attachment] : skin.attachments) {
            ids.emplace(Named(attachment, at.first, at.second), 0);
        }
    }
    std::vector<Attachments::Place> places;
    for (auto& [named, id] : ids) {
        id = next++;
        const auto [attachment, slot, name] = named;
        places.push_back({ .attachment = attachment, .slot = slot, .name = names[slot][name], .id = id });
    }
    setup.attachments = Attachments(source, joints, setup.slots, &pictures_, made.where, notes_).of(places);

    const std::vector<std::string> skins = distinct("skin", namesOf(source.skins), made.where, notes_);
    for (std::size_t each = 0; each < source.skins.size(); each++) {
        flat::Skin skin{ .id = next++, .name = skins[each] };
        for (const auto& [at, attachment] : source.skins[each].attachments) {
            const std::int64_t id = ids.at(Named(attachment, at.first, at.second));
            if (setup.attachment(id) != nullptr) {
                skin.attachments.push_back(id);
            }
        }
        const std::set<std::uint16_t> owned(source.skins[each].joints.begin(), source.skins[each].joints.end());
        for (const std::uint16_t joint : owned) {
            skin.joints.push_back(joints.ids[joint]);
        }
        setup.skins.push_back(skin);
    }
    if (setup.skins.empty()) {
        setup.skins.push_back({ .id = next, .name = "default" });
    }
    show(source, names, &setup);
    if (const auto checked = setup.check(); !checked) {
        notes_->push_back(made.where + " has its joints alone, because " + checked.error().reason);
        setup = flat::Setup();
        setup.skins.push_back({ .id = 1, .name = "default" });
    }
    return setup;
}

/**
 **/
void Figures::addCurves(const Made& made, Import* import) {
    const std::vector<rig::Clip>& clips = made.source->clips;
    const auto read = clip_.empty() ? clips.begin() : std::ranges::find(clips, clip_, &rig::Clip::name);
    std::vector<std::string> others;
    for (auto each = clips.begin(); each != clips.end(); ++each) {
        if (each != read) {
            others.push_back(each->name.empty() ? "one with no name" : each->name);
        }
    }
    if (!others.empty()) {
        notes_->push_back(made.where + " has clips that are left out, since one is read: " + listed(others));
    }
    if (read == clips.end()) {
        return;
    }
    for (const rig::Clip::JointChannel& channel : read->joints) {
        if (const auto added = addKeys(channel, made.rests[channel.joint], rate_, &import->curves[made.joints[channel.joint]]); !added) {
            notes_->push_back(made.where + " has keys of the joint " + made.names[channel.joint] + " that are left out, because " + added.error().reason);
        }
    }
    if (const std::vector<std::string> kinds = unkeyed(*read); !kinds.empty()) {
        notes_->push_back(made.where + " has keys of " + listed(kinds) + ", which are left out");
    }
}

/**
 **/
void Figures::finish(Import* import) {
    std::set<std::int64_t> shown;
    for (const Made& made : figures_) {
        noteLeftOut(made);
        Import::Figure figure{ .item = made.item.value_or(0), .setup = setupOf(made) };
        for (std::size_t each = 0; each < made.joints.size(); each++) {
            figure.joints.push_back({ .item = made.joints[each], .name = made.names[each] });
        }
        for (const flat::Attachment& attachment : figure.setup.attachments) {
            shown.insert(attachment.images().begin(), attachment.images().end());
        }
        import->figures.push_back(figure);
        addCurves(made, import);
    }
    import->pictures = pictures_.files(shown);
}

};  // namespace v3d::editor::scene::exchange::cutout
