/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Mixer.h"

#include <api/animation/constraint/Keys.h>
#include <api/animation/constraint/Values.h>
#include <api/animation/internal/Constraints.h>
#include <api/animation/internal/Steps.h>
#include <api/animation/rig/Clip.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include <boost/shared_ptr.hpp>

#include <glm/common.hpp>

#include "Clip.h"
#include "Clock.h"
#include "Curve.h"
#include "Event.h"
#include "Fades.h"
#include "Pose.h"

namespace v3d::animation {

namespace {

const float never = std::numeric_limits<float>::infinity();

/**
 * A length or a rate, with one that is negative or not finite as 0.
 **/
float positive(float value) {
    return std::isfinite(value) && value > 0.0F ? value : 0.0F;
}

/**
 * A weight held between 0 and 1, with one that is not finite as 0.
 **/
float unit(float value) {
    return std::min(positive(value), 1.0F);
}

/**
 * Whether an entry is a still pose at the end already, or holds the last pose of its clip.
 **/
bool ended(const Mixer::Entry& entry) {
    return entry.length <= 0.0F || (!entry.loops && entry.time >= entry.length);
}

/**
 * The pose an entry gives alone, at its weight, over the pose of the layers below.
 **/
Pose posed(const Mixer::Entry& entry, std::span<const Clip> clips, const Pose& below) {
    if (entry.clip >= clips.size()) {
        return below;
    }
    const Clip& clip = clips[entry.clip];
    const float time = entry.begin + entry.time;
    if (entry.adds) {
        // both are sampled over default joints, so a joint the clip does not key has no change
        Pose reference;
        reference.joints.resize(below.joints.size());
        reference.constraints = below.constraints;
        Pose moved = reference;
        sample(clip, entry.begin, &reference);
        sample(clip, time, &moved);
        const Pose change = difference(moved, reference);
        return entry.mask ? add(below, change, *entry.mask, entry.weight) : add(below, change, entry.weight);
    }
    Pose over = below;
    sample(clip, time, &over);
    return entry.mask ? blend(below, over, *entry.mask, entry.weight) : blend(below, over, entry.weight);
}

/**
 * Whether any of an entry shows on a joint.
 **/
bool reaches(const Mixer::Entry& entry, std::size_t joint) {
    return entry.weight > 0.0F && (!entry.mask || (joint < entry.mask->size() && unit((*entry.mask)[joint]) > 0.0F));
}

/**
 * Set the constraints' switches on a layer: those of the layers below, and over them what the
 * newest entry's clip keys.
 **/
void switchOver(std::span<const Mixer::Entry> entries, std::span<const Clip> clips, const Pose& below, Pose* pose) {
    std::vector<constraint::Values> keyed = below.constraints;
    if (!entries.empty() && entries.back().clip < clips.size()) {
        const Mixer::Entry& newest = entries.back();
        internal::sampleSwitches(clips[newest.clip].constraints, newest.begin + newest.time, &keyed);
    }
    for (std::size_t index = 0; index < keyed.size(); index++) {
        const bool shows = !entries.empty() && reaches(entries.back(), keyed[index].joint);
        pose->constraints[index].switches = shows ? keyed[index].switches : below.constraints[index].switches;
    }
}

/**
 * An entry as it was when it started.
 **/
Mixer::Entry started(const Mixer::Entry& entry) {
    Mixer::Entry start = entry;
    start.time = 0.0F;
    start.completed = 0;
    start.faded = 0.0F;
    return start;
}

/**
 * An entry alpha of the way from one step to the next.
 **/
Mixer::Entry between(const Mixer::Entry& from, const Mixer::Entry& to, float alpha) {
    Mixer::Entry drawn = to;
    // moved back by the loops completed since, the earlier time runs forwards to the later one
    const float earlier = to.loops ? from.time - (static_cast<float>(to.completed - from.completed) * to.length) : from.time;
    const float time = glm::mix(earlier, to.time, alpha);
    drawn.time = to.loops ? Clock(to.length, true).sample(time) : time;
    drawn.weight = glm::mix(from.weight, to.weight, alpha);
    drawn.faded = glm::mix(from.faded, to.faded, alpha);
    return drawn;
}

/**
 * A layer's entries alpha of the way from one step to the next, with those that ended during it.
 *
 * Entries start in the order of their ids, so both lists rise by id.
 **/
std::vector<Mixer::Entry> between(const internal::Steps& steps, float alpha) {
    std::vector<Mixer::Entry> drawn;
    std::size_t earlier = 0;
    for (const Mixer::Entry& entry : steps.to) {
        for (; earlier < steps.from.size() && steps.from[earlier].id < entry.id; earlier++) {
            drawn.push_back(steps.from[earlier]);
        }
        if (earlier < steps.from.size() && steps.from[earlier].id == entry.id) {
            drawn.push_back(between(steps.from[earlier], entry, alpha));
            earlier++;
        } else {
            drawn.push_back(between(started(entry), entry, alpha));
        }
    }
    return drawn;
}

};  // namespace

float Mixer::Entry::share(float ahead) const {
    if (faded + ahead >= fade) {
        return 1.0F;
    }
    const float passed = (faded + ahead) / fade;
    return easing ? unit(easing->sample(passed)) : passed;
}

std::span<const Mixer::Entry> Mixer::Layer::showing() const {
    const std::span<const Entry> all(entries);
    std::size_t first = all.empty() ? 0 : all.size() - 1;
    // an entry that has faded in covers every one before it
    while (first > 0 && all[first].share() < 1.0F) {
        first--;
    }
    return all.subspan(first);
}

std::span<const Event::Key> Mixer::Sources::keys(uint32_t clip) const {
    if (clip < clips.size()) {
        return clips[clip].events;
    }
    return clip < figures.size() ? std::span<const Event::Key>(figures[clip].events) : std::span<const Event::Key>();
}

std::span<const constraint::Keys::Reset> Mixer::Sources::resets(uint32_t clip) const {
    if (clip < clips.size()) {
        return clips[clip].constraints.resets;
    }
    return clip < figures.size() ? std::span<const constraint::Keys::Reset>(figures[clip].constraints.resets) : std::span<const constraint::Keys::Reset>();
}

void Mixer::Report::add(Notice::Kind kind, const Entry& entry, float at) const {
    list->push_back(Notice{ .kind = kind, .layer = layer, .entry = entry.id, .clip = entry.clip, .at = at });
}

template <typename When>
void Mixer::Stretch::fire(const Entry& entry, const When& when) const {
    for (std::size_t key = 0; key < keys.size(); key++) {
        const std::optional<float> at = when(keys[key].time);
        if (at.has_value() && holds(above, entry.eventThreshold, *at - from)) {
            report.list->push_back(Notice{ .kind = Notice::Kind::Fired, .layer = report.layer, .entry = entry.id, .clip = entry.clip,
                .at = *at, .key = key, .event = keys[key].event });
        }
    }
    for (std::size_t key = 0; key < resets.size(); key++) {
        const std::optional<float> at = when(resets[key].time);
        if (at.has_value() && holds(above, entry.eventThreshold, *at - from)) {
            report.list->push_back(Notice{ .kind = Notice::Kind::Reset, .layer = report.layer, .entry = entry.id, .clip = entry.clip,
                .at = *at, .key = key });
        }
    }
}

Mixer::Mixer() = default;

Mixer::Mixer(const boost::shared_ptr<const Fades>& fades) :
    fades_(fades) {
}

uint32_t Mixer::play(std::size_t layer, const Start& start) {
    Layer& played = reach(layer);
    if (!start.restart && !played.entries.empty() && played.entries.back().clip == start.clip) {
        return played.entries.back().id;
    }
    played.queued.clear();
    const Queued now{ .id = ++ids_, .start = start };
    enter(now, Report{ .layer = layer, .list = &pending_ }, 0.0F);
    return now.id;
}

uint32_t Mixer::queue(std::size_t layer, const Start& start, float delay) {
    reach(layer).queued.push_back(Queued{ .id = ++ids_, .start = start, .delay = positive(delay) });
    return ids_;
}

void Mixer::weight(std::size_t layer, float value) {
    if (layer < layers_.size() && !layers_[layer].entries.empty()) {
        layers_[layer].entries.back().weight = unit(value);
    }
}

void Mixer::speed(std::size_t layer, float value) {
    if (layer < layers_.size() && !layers_[layer].entries.empty()) {
        layers_[layer].entries.back().speed = positive(value);
    }
}

void Mixer::step(float seconds, std::span<const Clip> clips) {
    run({ .clips = clips, .figures = {} }, seconds);
}

void Mixer::step(float seconds, std::span<const rig::Clip> clips) {
    run({ .clips = {}, .figures = clips }, seconds);
}

void Mixer::run(const Sources& sources, float seconds) {
    notices_.clear();
    std::swap(notices_, pending_);
    if (std::isfinite(seconds) && seconds > 0.0F) {
        for (std::size_t layer = 0; layer < layers_.size(); layer++) {
            travel(Report{ .layer = layer, .list = &notices_ }, sources, seconds);
        }
    }
    std::ranges::stable_sort(notices_, [](const Notice& one, const Notice& other) {
        return one.at < other.at || (one.at == other.at && one.layer < other.layer);
    });
}

const std::vector<Mixer::Notice>& Mixer::notices() const noexcept {
    return notices_;
}

const std::vector<Mixer::Layer>& Mixer::layers() const noexcept {
    return layers_;
}

bool Mixer::holds(std::span<const Entry> above, float threshold, float ahead) {
    return std::ranges::all_of(above, [&](const Entry& over) { return over.share(ahead) < threshold; });
}

Mixer::Entry Mixer::entered(uint32_t id, const Start& start) {
    Entry entry;
    entry.id = id;
    entry.clip = start.clip;
    entry.begin = positive(start.begin);
    const float length = positive(start.end - entry.begin);
    entry.length = start.clip != none && length >= SHORTEST ? length : 0.0F;
    entry.loops = start.loops;
    entry.weight = unit(start.weight);
    entry.speed = positive(start.speed);
    entry.adds = start.adds;
    entry.mask = start.mask;
    entry.easing = start.easing;
    entry.eventThreshold = unit(start.eventThreshold);
    entry.attachmentThreshold = unit(start.attachmentThreshold);
    entry.drawOrderThreshold = unit(start.drawOrderThreshold);
    return entry;
}

float Mixer::untilEnd(const Entry& entry) {
    if (ended(entry)) {
        return 0.0F;
    }
    return entry.speed > 0.0F ? (entry.length - entry.time) / entry.speed : never;
}

float Mixer::untilTurn(const Layer& layer) {
    if (layer.queued.empty()) {
        return never;
    }
    if (layer.queued.front().released) {
        return layer.queued.front().delay;
    }
    return layer.entries.empty() ? 0.0F : untilEnd(layer.entries.back());
}

Mixer::Finishing Mixer::finishing(const Layer& layer) {
    Finishing first{ .until = never, .covering = 0 };
    // the lowest entry has nothing before it to fade from
    for (std::size_t entry = 1; entry < layer.entries.size(); entry++) {
        const float left = layer.entries[entry].fade - layer.entries[entry].faded;
        if (left <= first.until) {
            first = { .until = left, .covering = entry };
        }
    }
    return first;
}

void Mixer::open(Entry* entry, const Stretch& stretch, float at) {
    if (entry->opened || (stretch.replaced && at >= stretch.from + stretch.seconds)) {
        return;
    }
    entry->opened = true;
    stretch.fire(*entry, [&](float key) { return key == entry->begin ? std::optional<float>(at) : std::nullopt; });
}

void Mixer::pass(Entry* entry, const Stretch& stretch, float time, float at) {
    stretch.fire(*entry, [&](float key) -> std::optional<float> {
        const float keyed = key - entry->begin;
        if (entry->time < keyed && keyed <= time) {
            // rounding could put the key just outside the stretch
            return std::clamp(at - ((time - keyed) / entry->speed), stretch.from, at);
        }
        return std::nullopt;
    });
    entry->time = time;
}

void Mixer::finish(Entry* entry, const Stretch& stretch, float at) {
    // an empty entry has no end to report, and a clip that holds its end reached it once
    if (entry->clip == none || (ended(*entry) && entry->completed > 0)) {
        return;
    }
    pass(entry, stretch, entry->length, at);
    if (entry->loops) {
        entry->time = 0.0F;
        // a still pose has no loop to begin again
        entry->opened = entry->length <= 0.0F;
    }
    entry->completed++;
    stretch.report.add(Notice::Kind::Completed, *entry, at);
}

void Mixer::advance(Entry* entry, const Stretch& stretch) {
    float left = stretch.seconds;
    // a step can pass the end of a short loop several times
    for (uint32_t ends = 0; untilEnd(*entry) <= left; ends++) {
        if (ends == MOST_ENDS) {
            return;
        }
        left -= untilEnd(*entry);
        const float at = stretch.from + (stretch.seconds - left);
        finish(entry, stretch, at);
        if (ended(*entry)) {
            return;
        }
        open(entry, stretch, at);
    }
    pass(entry, stretch, std::min(entry->time + (left * entry->speed), entry->length), stretch.from + stretch.seconds);
}

void Mixer::settle(Layer* layer, std::size_t covering, const Report& report, float at) {
    std::vector<Entry>& entries = layer->entries;
    for (std::size_t entry = 0; entry < covering; entry++) {
        report.add(Notice::Kind::Ended, entries[entry], at);
    }
    // rounding could leave the fade just short of its length
    entries[covering].faded = entries[covering].fade;
    entries.erase(entries.begin(), entries.begin() + static_cast<std::ptrdiff_t>(covering));
}

void Mixer::enter(const Queued& queued, const Report& report, float at) {
    Layer& layer = layers_[report.layer];
    std::vector<Entry>& entries = layer.entries;
    Entry entry = entered(queued.id, queued.start);
    if (!entries.empty()) {
        report.add(Notice::Kind::Interrupted, entries.back(), at);
        // an entry whose fade has not begun shows nothing yet, so there is nothing to fade from
        if (entries.size() > 1 && entries.back().faded <= 0.0F) {
            report.add(Notice::Kind::Ended, entries.back(), at);
            entries.pop_back();
        }
        const float usual = fades_ ? fades_->between({ .from = entries.back().clip, .to = entry.clip }) : 0.0F;
        entry.fade = positive(queued.start.fade.value_or(usual));
    }
    if (!entry.easing && fades_) {
        entry.easing = fades_->easing();
    }
    report.add(Notice::Kind::Started, entry, at);
    entries.push_back(entry);
    if (entry.fade <= 0.0F) {
        settle(&layer, entries.size() - 1, report, at);
    }
}

void Mixer::turn(const Report& report, float at) {
    std::vector<Queued>& queued = layers_[report.layer].queued;
    if (!queued.front().released) {
        queued.front().released = true;
        return;
    }
    const Queued next = queued.front();
    queued.erase(queued.begin());
    enter(next, report, at);
}

void Mixer::travel(const Report& report, const Sources& sources, float seconds) {
    Layer& layer = layers_[report.layer];
    float at = 0.0F;
    // the step is cut at each moment a fade finishes or a queued clip's wait changes, so that
    // each happens at its own time
    for (bool cut = true; cut;) {
        const Finishing fade = finishing(layer);
        const float untilTurned = untilTurn(layer);
        const float span = std::min({ std::max(seconds - at, 0.0F), fade.until, untilTurned });
        const bool settles = fade.until <= span;
        const bool turns = untilTurned <= span;
        const bool waits = !layer.queued.empty() && layer.queued.front().released;

        for (std::size_t index = 0; index < layer.entries.size(); index++) {
            Entry& entry = layer.entries[index];
            const std::span<const Entry> above = std::span<const Entry>(layer.entries).subspan(index + 1);
            const Stretch stretch{
                .report = report,
                .keys = sources.keys(entry.clip),
                .resets = sources.resets(entry.clip),
                .above = above,
                .from = at,
                .seconds = span,
                .replaced = turns && waits && above.empty()
            };
            open(&entry, stretch, at);
            // rounding could leave the entry just short of the end a queued clip waits for
            if (turns && !waits && above.empty()) {
                finish(&entry, stretch, at + span);
            } else {
                advance(&entry, stretch);
            }
        }
        // the fades move once every entry has read those above it
        for (Entry& entry : layer.entries) {
            entry.faded = std::min(entry.faded + span, entry.fade);
        }
        if (waits) {
            layer.queued.front().delay -= span;
        }
        at += span;
        if (settles) {
            settle(&layer, fade.covering, report, at);
        }
        if (turns) {
            turn(report, at);
        }
        cut = settles || turns;
    }
}

Mixer::Layer& Mixer::reach(std::size_t layer) {
    if (layer >= layers_.size()) {
        layers_.resize(layer + 1);
    }
    return layers_[layer];
}

Mixer interpolate(const Mixer& from, const Mixer& to, float alpha) {
    Mixer drawn;
    drawn.layers_.resize(to.layers_.size());
    for (std::size_t layer = 0; layer < to.layers_.size(); layer++) {
        const std::span<const Mixer::Entry> earlier =
            layer < from.layers_.size() ? std::span<const Mixer::Entry>(from.layers_[layer].entries) : std::span<const Mixer::Entry>();
        drawn.layers_[layer].entries = between({ .from = earlier, .to = to.layers_[layer].entries }, alpha);
    }
    return drawn;
}

void sample(const Mixer& mixer, std::span<const Clip> clips, Pose* pose) {
    for (const Mixer::Layer& layer : mixer.layers()) {
        const Pose below = *pose;
        bool lowest = true;
        for (const Mixer::Entry& entry : layer.showing()) {
            const Pose alone = posed(entry, clips, below);
            *pose = lowest ? alone : blend(*pose, alone, entry.share());
            lowest = false;
        }
        switchOver(layer.showing(), clips, below, pose);
    }
}

};  // namespace v3d::animation
