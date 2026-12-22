/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "ChangedGlb.h"

#include <api/animation/Clip.h>
#include <api/animation/Event.h>
#include <api/animation/Mixer.h>
#include <api/animation/rig/Clip.h>
#include <api/animation/rig/Rig.h>
#include <api/asset/Manager.h>
#include <api/asset/media/Loaders.h>
#include <api/asset/media/kind/Model.h>
#include <api/asset/media/kind/Rig.h>
#include <api/log/Logger.h>
#include <api/model/Model.h>
#include <api/type/Failure.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <iterator>
#include <limits>
#include <string>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/json.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>

namespace {

namespace kind = v3d::asset::media::kind;
namespace json = boost::json;
using v3d::animation::Event;
using v3d::animation::Mixer;

// a figure whose clip keys a sound twice and a grab between them, from markers on Blender's
// timeline - api/asset/tests/generators/make_rig_fixtures.py
const char* const FIGURE = "rigs/figure.glb";

// a strip with a skeleton and three clips, and a model with neither, which hold no events
const char* const SKINNED = "skins/bending_strip.glb";
const char* const STILL = "models/three_primitives.glb";

using Change = std::function<void(json::object&)>;

template <typename T>
std::expected<boost::shared_ptr<T>, v3d::type::Failure> loadFrom(const std::string& root, const char* name) {
    const auto logger = boost::make_shared<v3d::log::Logger>();
    v3d::asset::Manager assets(root, logger);
    v3d::asset::media::registerLoaders(assets, logger);
    return assets.load<T>(name);
}

/**
 * Load a fixture with its JSON changed.
 **/
template <typename T>
std::expected<boost::shared_ptr<T>, v3d::type::Failure> loadChanged(const char* name, const Change& change) {
    const boost::filesystem::path directory = boost::filesystem::temp_directory_path() / "v3d_gltf_events";
    fixtures::writeChanged(name, directory, change);
    const auto loaded = loadFrom<T>(directory.string(), fixtures::CHANGED);
    boost::filesystem::remove_all(directory);
    return loaded;
}

/**
 * Check that a changed fixture is refused, and that the reason says why.
 **/
template <typename T>
void refused(const char* name, const std::string& says, const Change& change) {
    const auto loaded = loadChanged<T>(name, change);
    BOOST_REQUIRE_MESSAGE(!loaded.has_value(), "the file loaded, and should have been refused for: " << says);
    const std::string& said = loaded.error().reason;
    BOOST_TEST_MESSAGE(said);
    BOOST_TEST(said.find(says) != std::string::npos, "the refusal \"" << said << "\" does not say \"" << says << "\"");
}

json::object& extensionOf(json::object& holder) {
    if (!holder.contains("extensions")) {
        holder["extensions"] = json::object();
    }
    json::object& extensions = holder["extensions"].as_object();
    if (!extensions.contains("V3D_rig")) {
        extensions["V3D_rig"] = json::object();
    }
    return extensions["V3D_rig"].as_object();
}

json::object& animationOf(json::object& document, std::size_t index) {
    return document["animations"].as_array()[index].as_object();
}

/** The events the figure's rig defines. **/
json::array& eventsOf(json::object& document) {
    return extensionOf(document)["rigs"].as_array()[0].as_object()["events"].as_array();
}

/** The keys the figure's clip gives them. **/
json::array& keysOf(json::object& document) {
    return extensionOf(animationOf(document, 0))["rigs"].as_array()[0].as_object()["events"].as_array();
}

/** The strip with an event, and a key of it past the end of the first clip's channels. **/
void addEvent(json::object& document) {
    extensionOf(document)["events"] = json::parse(R"([{ "name": "land", "integer": 4, "text": "soft" }])");
    extensionOf(animationOf(document, 0))["events"] = json::parse(R"([{ "time": 0.25, "event": 0 }, { "time": 1.5, "event": 0, "number": 2.5 }])");
}

/** What a mixer reports as it plays a clip once, in steps of an eighth of a second. **/
template <typename T>
std::vector<Mixer::Notice> fired(const std::vector<T>& clips) {
    Mixer mixer;
    mixer.play(0, { .clip = 0, .end = clips[0].duration });
    std::vector<Mixer::Notice> found;
    constexpr float STEP = 0.125F;
    const auto steps = static_cast<std::size_t>(std::ceil(clips[0].duration / STEP));
    for (std::size_t step = 0; step < steps; step++) {
        mixer.step(STEP, clips);
        std::copy_if(mixer.notices().begin(), mixer.notices().end(), std::back_inserter(found),
            [](const Mixer::Notice& notice) { return notice.kind == Mixer::Notice::Kind::Fired; });
    }
    return found;
}

/**
 * The figure's events are read with the defaults the script gave them, and its clip's keys with
 * the times of Blender's markers and the values each overrides.
 **/
BOOST_AUTO_TEST_CASE(gltf_events_of_a_rig_test) {
    const auto asset = loadFrom<kind::Rig>("data", FIGURE);
    BOOST_REQUIRE(asset.has_value());
    const std::vector<Event>& events = (*asset)->figures()[0].rig->events;
    BOOST_REQUIRE_EQUAL(events.size(), 2U);
    BOOST_TEST(events[0].name == "swish");
    BOOST_TEST(events[0].sound == "sounds/swish.wav");
    BOOST_TEST(events[0].defaults.volume == 0.5F);
    BOOST_TEST(events[0].defaults.balance == -0.25F);
    BOOST_TEST(events[1].name == "grab");
    BOOST_TEST(events[1].sound.empty());
    BOOST_TEST(events[1].defaults.integer == 1);
    BOOST_TEST(events[1].defaults.number == 0.25F);
    BOOST_TEST(events[1].defaults.text == "soft");
    BOOST_TEST(events[1].defaults.volume == 1.0F);

    const std::vector<Event::Key>& keys = (*asset)->figures()[0].clips[0].events;
    BOOST_REQUIRE_EQUAL(keys.size(), 3U);
    BOOST_TEST(keys[0].time == 0.25F);
    BOOST_TEST(keys[0].event == 0U);
    BOOST_TEST(!keys[0].volume.has_value());
    BOOST_TEST(keys[1].time == 0.5F);
    BOOST_TEST(keys[1].event == 1U);
    BOOST_TEST(!keys[1].number.has_value());
    BOOST_TEST(keys[2].time == 0.75F);

    const Event::Values grabbed = events[1].at(keys[1]);
    BOOST_TEST(grabbed.integer == 3);
    BOOST_TEST(grabbed.number == 0.25F);
    BOOST_TEST(grabbed.text == "firm");
    const Event::Values swished = events[0].at(keys[2]);
    BOOST_TEST(swished.volume == 0.75F);
    BOOST_TEST(swished.balance == 0.5F);
}

/**
 * A mixer playing the figure's clip reports its events in order, each once.
 **/
BOOST_AUTO_TEST_CASE(gltf_events_of_a_rig_play_test) {
    const auto asset = loadFrom<kind::Rig>("data", FIGURE);
    BOOST_REQUIRE(asset.has_value());
    const std::vector<Mixer::Notice> notices = fired((*asset)->figures()[0].clips);
    BOOST_REQUIRE_EQUAL(notices.size(), 3U);
    BOOST_TEST(notices[0].event == 0U);
    BOOST_TEST(notices[1].event == 1U);
    BOOST_TEST(notices[2].event == 0U);
    BOOST_TEST(notices[2].key == 2U);
}

/**
 * An event past a rig's last channel key lengthens its clip, and an animation that keys only a
 * rig's events is a clip of it.
 **/
BOOST_AUTO_TEST_CASE(gltf_events_lengthen_a_rig_clip_test) {
    const auto longer = loadChanged<kind::Rig>(FIGURE, [](json::object& document) {
        keysOf(document)[2].as_object()["time"] = 2.0;
    });
    BOOST_REQUIRE(longer.has_value());
    BOOST_TEST((*longer)->figures()[0].clips[0].duration == 2.0F);

    const auto alone = loadChanged<kind::Rig>(FIGURE, [](json::object& document) {
        animationOf(document, 0)["channels"] = json::array();
        animationOf(document, 0)["samplers"] = json::array();
    });
    BOOST_REQUIRE_MESSAGE(alone.has_value(), (alone.has_value() ? std::string() : alone.error().reason));
    BOOST_REQUIRE_EQUAL((*alone)->figures()[0].clips.size(), 1U);
    BOOST_TEST((*alone)->figures()[0].clips[0].joints.empty());
    BOOST_TEST((*alone)->figures()[0].clips[0].events.size() == 3U);
    BOOST_TEST((*alone)->figures()[0].clips[0].duration == 0.75F);
}

/**
 * A model's events and keys are read from the top of the extension, a mixer reports them, and a
 * key past the last channel's lengthens the clip. The clips with no keys are as they were.
 **/
BOOST_AUTO_TEST_CASE(gltf_events_of_a_model_test) {
    const auto asset = loadChanged<kind::Model>(SKINNED, &addEvent);
    BOOST_REQUIRE_MESSAGE(asset.has_value(), (asset.has_value() ? std::string() : asset.error().reason));
    const v3d::model::Model& model = *(*asset)->model();
    BOOST_REQUIRE_EQUAL(model.events().size(), 1U);
    BOOST_TEST(model.events()[0].name == "land");
    BOOST_TEST(model.events()[0].defaults.integer == 4);

    BOOST_REQUIRE_EQUAL(model.clips().size(), 3U);
    const v3d::animation::Clip& clip = model.clips()[0];
    BOOST_REQUIRE_EQUAL(clip.events.size(), 2U);
    BOOST_TEST(clip.duration == 1.5F);
    const Event::Values values = model.events()[0].at(clip.events[1]);
    BOOST_TEST(values.integer == 4);
    BOOST_TEST(values.number == 2.5F);
    BOOST_TEST(values.text == "soft");
    BOOST_TEST(model.clips()[1].events.empty());

    const std::vector<Mixer::Notice> notices = fired(model.clips());
    BOOST_REQUIRE_EQUAL(notices.size(), 2U);
    BOOST_TEST(notices[0].key == 0U);
    BOOST_TEST(notices[1].key == 1U);
}

/**
 * A file read as a model leaves its rig's events to the rig, and a model with no skeleton has no
 * clip to key events in, which is noted.
 **/
BOOST_AUTO_TEST_CASE(gltf_events_a_model_leaves_out_test) {
    const auto figure = loadFrom<kind::Model>("data", FIGURE);
    BOOST_REQUIRE(figure.has_value());
    BOOST_TEST((*figure)->model()->events().empty());
    BOOST_REQUIRE(!(*figure)->model()->clips().empty());
    BOOST_TEST((*figure)->model()->clips()[0].events.empty());

    const auto still = loadChanged<kind::Model>(STILL, [](json::object& document) {
        extensionOf(document)["events"] = json::parse(R"([{ "name": "land" }])");
        document["animations"] = json::parse(R"([{ "channels": [], "samplers": [], "extensions": { "V3D_rig": { "events": [{ "time": 0, "event": 0 }] } } }])");
    });
    BOOST_REQUIRE_MESSAGE(still.has_value(), (still.has_value() ? std::string() : still.error().reason));
    BOOST_TEST((*still)->model()->events().size() == 1U);
    BOOST_TEST((*still)->model()->clips().empty());
    const std::vector<std::string>& notes = (*still)->notes();
    BOOST_TEST(std::any_of(notes.begin(), notes.end(), [](const std::string& note) { return note.find("event keys are left out") != std::string::npos; }));
}

/**
 * A rig with a broken event or event key is refused, with the reason.
 **/
BOOST_AUTO_TEST_CASE(gltf_events_broken_in_a_rig_test) {
    refused<kind::Rig>(FIGURE, "two events are named \"swish\"", [](json::object& document) { eventsOf(document)[1].as_object()["name"] = "swish"; });
    refused<kind::Rig>(FIGURE, "the event at index 1 has no name", [](json::object& document) { eventsOf(document)[1].as_object().erase("name"); });
    refused<kind::Rig>(FIGURE, "the event at index 1's integer is not a whole number", [](json::object& document) { eventsOf(document)[1].as_object()["integer"] = 1.5; });
    refused<kind::Rig>(FIGURE, "the event at index 0's sound is not a string", [](json::object& document) { eventsOf(document)[0].as_object()["sound"] = 7; });
    refused<kind::Rig>(FIGURE, "the event at index 0 is not an object", [](json::object& document) { eventsOf(document)[0] = "swish"; });

    refused<kind::Rig>(FIGURE, "the event key at index 1 names no event", [](json::object& document) { keysOf(document)[1].as_object()["event"] = 2; });
    refused<kind::Rig>(FIGURE, "the event key at index 1 names no event", [](json::object& document) { keysOf(document)[1].as_object().erase("event"); });
    refused<kind::Rig>(FIGURE, "the event key at index 1 has no time", [](json::object& document) { keysOf(document)[1].as_object().erase("time"); });
    refused<kind::Rig>(FIGURE, "the event key at index 2 comes before the one before it", [](json::object& document) { keysOf(document)[2].as_object()["time"] = 0.1; });
    refused<kind::Rig>(FIGURE, "the event key at index 1's text is not a string", [](json::object& document) { keysOf(document)[1].as_object()["text"] = 3; });
    refused<kind::Rig>(FIGURE, "the event key at index 1's volume is not a number", [](json::object& document) { keysOf(document)[1].as_object()["volume"] = "loud"; });

    refused<kind::Rig>(FIGURE, "a rig the file does not hold", [](json::object& document) {
        extensionOf(animationOf(document, 0))["rigs"].as_array().push_back(json::object());
    });
}

/**
 * A model with a broken event or event key is refused, with the reason. An integer has 32 bits, and
 * a number is one a float can hold.
 **/
BOOST_AUTO_TEST_CASE(gltf_events_broken_in_a_model_test) {
    const auto keys = [](json::object& document) -> json::array& {
        addEvent(document);
        return extensionOf(animationOf(document, 0))["events"].as_array();
    };
    refused<kind::Model>(SKINNED, "the event key at index 0 names no event", [&](json::object& document) { keys(document)[0].as_object()["event"] = 1; });
    refused<kind::Model>(SKINNED, "the event key at index 0's integer is out of range", [&](json::object& document) {
        keys(document)[0].as_object()["integer"] = std::int64_t{ std::numeric_limits<std::int32_t>::max() } + 1;
    });
    refused<kind::Model>(SKINNED, "the event key at index 0's number is out of range", [&](json::object& document) { keys(document)[0].as_object()["number"] = 1e300; });
    refused<kind::Model>(SKINNED, "two events are named \"land\"", [&](json::object& document) {
        addEvent(document);
        json::array& events = extensionOf(document)["events"].as_array();
        events.push_back(json::value(events[0]));
    });
    refused<kind::Model>(SKINNED, "its events are not an array", [](json::object& document) { extensionOf(document)["events"] = json::object(); });
}

};  // namespace
