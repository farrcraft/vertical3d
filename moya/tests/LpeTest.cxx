/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/type/Failure.h>
#include <api/type/Place.h>
#include <moya/libmoya/kernel/Array.h>
#include <moya/libmoya/kernel/Constants.h>
#include <moya/libmoya/kernel/integrate/Event.h>
#include <moya/libmoya/kernel/integrate/Expressions.h>
#include <moya/libmoya/lpe/Automaton.h>
#include <moya/libmoya/lpe/Compile.h>
#include <moya/libmoya/lpe/Expression.h>
#include <moya/libmoya/lpe/Pattern.h>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include <boost/test/unit_test.hpp>

namespace {

namespace events = v3d::moya::kernel::integrate;
namespace kernel = v3d::moya::kernel;
namespace lpe = v3d::moya::lpe;

/** The symbols of a light in each of the render's light groups, fill then key. **/
constexpr std::uint32_t kFill = events::kLabelled;
constexpr std::uint32_t kKey = events::kLabelled + events::kLabelSymbols;

/** The symbols of the other events. **/
constexpr std::uint32_t kC = events::kCameraSymbol;
constexpr std::uint32_t kRD = events::kReflectionSymbol;
constexpr std::uint32_t kRG = events::kReflectionSymbol + 1U;
constexpr std::uint32_t kRS = events::kReflectionSymbol + 2U;
constexpr std::uint32_t kTD = events::kTransmissionSymbol;
constexpr std::uint32_t kTG = events::kTransmissionSymbol + 1U;
constexpr std::uint32_t kTS = events::kTransmissionSymbol + 2U;
constexpr std::uint32_t kV = events::kVolumeSymbol;
constexpr std::uint32_t kO = events::kObjectSymbol;
constexpr std::uint32_t kL = events::kLightSymbol;

/** The places of the labels key and coat among closured()'s labels. **/
constexpr std::uint32_t kKeyLabel = 1;
constexpr std::uint32_t kCoat = 2;

using Path = std::vector<std::uint32_t>;

/** An expression, the paths it matches, and the paths it does not. **/
struct Case {
    std::string expression;
    std::vector<Path> matched;
    std::vector<Path> missed;
};

/** The symbol of an event of a type and a scattering, carrying a label or kNoLabel. **/
std::uint32_t symbolOf(events::EventType type, events::Scattering scattering, std::uint32_t label) {
    return events::symbolOf(events::Event { .type = type, .scattering = scattering, .label = label });
}

/** The render's light groups. **/
std::vector<std::string> labels() {
    return { "fill", "key" };
}

/** The render's light groups, then a label its closures carry. **/
std::vector<std::string> closured() {
    return { "fill", "key", "coat" };
}

/** The expressions an automaton accepts after a path's events. **/
std::vector<std::uint32_t> accepted(const lpe::Automaton & automaton, const Path & path) {
    std::uint32_t state = 0;
    for (const std::uint32_t symbol : path) {
        state = automaton.step(state, symbol);
    }
    return automaton.accepts[state];
}

/** Whether an expression, which reads under the labels, matches a path. **/
bool matches(const std::string & expression, const Path & path, const std::vector<std::string> & under) {
    const lpe::Compiled compiled = lpe::compile({ expression }, under).value();
    BOOST_TEST_REQUIRE(compiled.unread.empty(), expression);
    return accepted(compiled.automaton, path) == std::vector<std::uint32_t> { 0U };
}

void check(const std::vector<Case> & cases, const std::vector<std::string> & under = labels()) {
    for (const Case & each : cases) {
        BOOST_TEST_CONTEXT(each.expression) {
            for (std::size_t i = 0; i < each.matched.size(); ++i) {
                BOOST_TEST(matches(each.expression, each.matched[i], under), "matches path " << i);
            }
            for (std::size_t i = 0; i < each.missed.size(); ++i) {
                BOOST_TEST(!matches(each.expression, each.missed[i], under), "misses path " << i);
            }
        }
    }
}

// a type's letter alone is any event of that type, and a scattering's any event of that
// scattering. An event in angle brackets holds both, and '.' anything
BOOST_AUTO_TEST_CASE(moya_lpe_letters_and_events_match_their_types_and_scatterings_test) {
    check({
        { "CRL", { { kC, kRD, kL }, { kC, kRS, kKey } }, { { kC, kTD, kL }, { kC, kL }, { kC, kRD, kO } } },
        { "CDL", { { kC, kRD, kL }, { kC, kTD, kL } }, { { kC, kRG, kL }, { kC, kRS, kL } } },
        { "C<RD>L", { { kC, kRD, kL } }, { { kC, kTD, kL }, { kC, kRG, kL } } },
        { "C<T.>L", { { kC, kTD, kL }, { kC, kTS, kL } }, { { kC, kRS, kL } } },
        { "C.L", { { kC, kRG, kL }, { kC, kTS, kFill } }, { { kC, kL }, { kC, kRD, kRD, kL } } },
        { "C<.S>O", { { kC, kRS, kO }, { kC, kTS, kO } }, { { kC, kRS, kL } } },
        { "C L", { { kC, kL } }, { { kC, kRD, kL } } },
    });
}

// an event in a medium is V, of no scattering. It matches V, '.' and <V.>, and no scattering's
// letter, so D matches a diffuse reflection or transmission and no event in a medium
BOOST_AUTO_TEST_CASE(moya_lpe_an_event_in_a_medium_is_v_of_no_scattering_test) {
    check({
        { "CVL", { { kC, kV, kL }, { kC, kV, kKey } }, { { kC, kRD, kL }, { kC, kTD, kL }, { kC, kV, kO } } },
        { "C<V.>L", { { kC, kV, kL } }, { { kC, kTD, kL } } },
        { "C<VD>L", {}, { { kC, kV, kL } } },
        { "C<.D>L", { { kC, kRD, kL } }, { { kC, kV, kL } } },
        { "CDL", { { kC, kTD, kL } }, { { kC, kV, kL } } },
        { "C.L", { { kC, kV, kL } }, {} },
        { "CV+L", { { kC, kV, kL }, { kC, kV, kV, kV, kL } }, { { kC, kL }, { kC, kV, kRD, kL } } },
        { "C[^V]L", { { kC, kRD, kL } }, { { kC, kV, kL } } },
    });
}

// alternatives, groups and sets of events match any of what they hold, and a negated set any
// event but what it holds. Letters outside angle brackets are events of their own, so RD is a
// reflection then a diffuse event
BOOST_AUTO_TEST_CASE(moya_lpe_alternatives_groups_and_sets_match_any_of_theirs_test) {
    check({
        { "C(R|T)L", { { kC, kRD, kL }, { kC, kTS, kL } }, { { kC, kL } } },
        { "C(RD|TS)L", { { kC, kRS, kTD, kL }, { kC, kTD, kRS, kL } }, { { kC, kRD, kL }, { kC, kTS, kL } } },
        { "C[DS]L", { { kC, kRD, kL }, { kC, kTS, kL } }, { { kC, kRG, kL }, { kC, kTG, kL } } },
        { "C[^D]L", { { kC, kRG, kL }, { kC, kTS, kL } }, { { kC, kRD, kL }, { kC, kTD, kL } } },
        { "C<[RT][^G]>L", { { kC, kRD, kL }, { kC, kTS, kL } }, { { kC, kRG, kL }, { kC, kTG, kL } } },
        { "C[<RD><TS>]L", { { kC, kRD, kL }, { kC, kTS, kL } }, { { kC, kRS, kL } } },
        { "C(D|)L", { { kC, kL }, { kC, kTD, kL } }, { { kC, kRD, kRD, kL } } },
    });
}

// each repetition matches its pattern from its least to its most times
BOOST_AUTO_TEST_CASE(moya_lpe_repetitions_match_their_counts_test) {
    check({
        { "CD*L", { { kC, kL }, { kC, kRD, kTD, kRD, kL } }, { { kC, kRG, kL } } },
        { "CD+L", { { kC, kRD, kL }, { kC, kRD, kRD, kL } }, { { kC, kL } } },
        { "CD?L", { { kC, kL }, { kC, kRD, kL } }, { { kC, kRD, kRD, kL } } },
        { "CD{2}L", { { kC, kRD, kTD, kL } }, { { kC, kRD, kL }, { kC, kRD, kRD, kRD, kL } } },
        { "CD{1,2}L", { { kC, kRD, kL }, { kC, kRD, kRD, kL } }, { { kC, kL }, { kC, kRD, kRD, kRD, kL } } },
        { "CD{2,}L", { { kC, kRD, kRD, kL }, { kC, kRD, kRD, kRD, kRD, kL } }, { { kC, kRD, kL } } },
        { "C(SD)*L", { { kC, kL }, { kC, kRS, kRD, kTS, kTD, kL } }, { { kC, kRS, kL } } },
        { "C.*L", { { kC, kL }, { kC, kRS, kTG, kRD, kL } }, { { kC, kRD, kO } } },
    });
}

// a quoted label matches a light in that group alone, in an event's third place or alone. A
// light in no group carries no label, and a label no group holds matches no light
BOOST_AUTO_TEST_CASE(moya_lpe_a_label_matches_the_lights_of_its_group_test) {
    check({
        { "C.*<L.'key'>", { { kC, kKey }, { kC, kRD, kKey } }, { { kC, kFill }, { kC, kL } } },
        { "C.*'fill'", { { kC, kRD, kFill } }, { { kC, kRD, kKey }, { kC, kRD, kL } } },
        { "C.*<L.['fill''key']>", { { kC, kFill }, { kC, kKey } }, { { kC, kL } } },
        { "C.*<L.[^'key']>", { { kC, kFill }, { kC, kL } }, { { kC, kKey } } },
        { "C.*<L.'rim'>", {}, { { kC, kKey }, { kC, kFill }, { kC, kL } } },
        { "C.*L", { { kC, kL }, { kC, kKey }, { kC, kFill } }, {} },
    });
}

// a quoted label matches a reflection or a transmission by a closure of that label, in an event's
// third place or alone, as it matches a light of its group. A closure's event of a label matches
// its type and scattering as one of no label does. A label no closure or group carries matches
// nothing, and a light's label is not a closure's
BOOST_AUTO_TEST_CASE(moya_lpe_a_label_matches_the_events_of_its_closures_test) {
    const std::uint32_t coatRD = symbolOf(events::EventType::Reflection, events::Scattering::Diffuse, kCoat);
    const std::uint32_t coatRG = symbolOf(events::EventType::Reflection, events::Scattering::Glossy, kCoat);
    const std::uint32_t coatRS = symbolOf(events::EventType::Reflection, events::Scattering::Singular, kCoat);
    const std::uint32_t coatTG = symbolOf(events::EventType::Transmission, events::Scattering::Glossy, kCoat);
    const std::uint32_t coatTS = symbolOf(events::EventType::Transmission, events::Scattering::Singular, kCoat);
    const std::uint32_t keyRG = symbolOf(events::EventType::Reflection, events::Scattering::Glossy, kKeyLabel);
    check(
        {
            { "C<R.'coat'>.*", { { kC, coatRG, kL }, { kC, coatRS, kRD, kKey } }, { { kC, kRG, kL }, { kC, coatTG, kL }, { kC, keyRG, kL } } },
            { "C'coat'L", { { kC, coatRD, kL }, { kC, coatTS, kL } }, { { kC, kRD, kL }, { kC, keyRG, kL } } },
            { "C<RG>L", { { kC, coatRG, kL }, { kC, kRG, kL }, { kC, keyRG, kL } }, { { kC, coatRD, kL } } },
            { "C<R.[^'coat']>.*", { { kC, kRG, kL }, { kC, keyRG, kL } }, { { kC, coatRG, kL } } },
            { "C.*'key'", { { kC, kKey }, { kC, keyRG, kKey } }, { { kC, keyRG, kL } } },
            { "C.*<..'rim'>.*", {}, { { kC, coatRG, kL }, { kC, kRG, kL }, { kC, kKey } } },
        },
        closured());
}

// each event has a symbol of its own, below the count of symbols under its labels. The events
// are the camera, an event in a medium and an object. Then come a light, and a reflection and a
// transmission of each scattering, of no label and of each label
BOOST_AUTO_TEST_CASE(moya_lpe_each_event_has_a_symbol_of_its_own_test) {
    constexpr std::uint32_t kLabels = 3;
    std::set<std::uint32_t> seen;
    std::size_t events = 0;
    const auto add = [&](events::EventType type, events::Scattering scattering, std::uint32_t label) {
        const std::uint32_t symbol = symbolOf(type, scattering, label);
        BOOST_TEST(symbol < events::symbolsOf(kLabels));
        seen.insert(symbol);
        ++events;
    };
    add(events::EventType::Camera, events::Scattering::None, kernel::kNoLabel);
    add(events::EventType::Volume, events::Scattering::None, kernel::kNoLabel);
    add(events::EventType::Object, events::Scattering::None, kernel::kNoLabel);
    for (std::uint32_t label = 0; label <= kLabels; ++label) {
        const std::uint32_t carried = label == kLabels ? kernel::kNoLabel : label;
        add(events::EventType::Light, events::Scattering::None, carried);
        for (const events::EventType type : { events::EventType::Reflection, events::EventType::Transmission }) {
            for (const events::Scattering scattering : { events::Scattering::Diffuse, events::Scattering::Glossy, events::Scattering::Singular }) {
                add(type, scattering, carried);
            }
        }
    }
    BOOST_TEST(seen.size() == events);
    BOOST_TEST(seen.size() == events::symbolsOf(kLabels));
}

// a render's labels are its light groups', then each label its expressions quote besides, once,
// in the order they are first quoted. A quote that is not closed names nothing
BOOST_AUTO_TEST_CASE(moya_lpe_a_renders_labels_follow_its_groups_test) {
    const std::vector<std::string> gathered = lpe::labelsOf({ "C<R.'coat'>.*'key'", "C.*<L.['rim''coat']>", "C'base" }, labels());
    BOOST_TEST((gathered == std::vector<std::string> { "fill", "key", "coat", "rim" }));
    BOOST_TEST((lpe::labelsOf({}, labels()) == labels()));
}

// an event of a label past those an automaton was compiled under steps as one of no label does
BOOST_AUTO_TEST_CASE(moya_lpe_a_label_past_the_automatons_is_none_test) {
    const lpe::Compiled compiled = lpe::compile({ "C<RG>L" }, labels()).value();
    std::vector<std::uint32_t> next = compiled.automaton.next;
    const events::Expressions expressions { .next = kernel::Array<std::uint32_t> { .data = next.data(), .size = static_cast<std::uint32_t>(next.size()) },
        .accepts = {},
        .channels = {},
        .symbols = compiled.automaton.symbols };
    const std::uint32_t camera = expressions.step(0U, events::Event {});
    const events::Event plain { .type = events::EventType::Reflection, .scattering = events::Scattering::Glossy, .label = kernel::kNoLabel };
    events::Event past = plain;
    past.label = 7U;
    BOOST_TEST(expressions.step(camera, past) == expressions.step(camera, plain));
    BOOST_TEST(expressions.step(camera, past) != expressions.step(camera, events::Event { .type = events::EventType::Reflection, .scattering = events::Scattering::Diffuse }));
}

// expressions OSL's grammar makes equal match the same paths, so they compile to the same
// automaton, state for state
BOOST_AUTO_TEST_CASE(moya_lpe_equal_expressions_compile_to_one_automaton_test) {
    const std::vector<std::pair<std::string, std::string>> equal {
        { "C[DS]*L", "C(D|S)*L" },
        { "CD+L", "CDD*L" },
        { "CD{2}L", "CDDL" },
        { "CD{1,2}L", "C(D|DD)L" },
        { "CD?L", "C(D|)L" },
        { "CRL", "C<R.>L" },
        { "C<R.>L", "C<R>L" },
        { "C.L", "C[RTCLOVB]L" },
        { "C<RD>L", "C<R[D]>L" },
        { "C(R|T)*L", "C(R*T*)*L" },
        { "C.*'key'", "C.*<..'key'>" },
    };
    for (const auto & [left, right] : equal) {
        BOOST_TEST_CONTEXT(left << " and " << right) {
            const lpe::Compiled one = lpe::compile({ left }, labels()).value();
            const lpe::Compiled other = lpe::compile({ right }, labels()).value();
            BOOST_TEST(one.unread.empty());
            BOOST_TEST(other.unread.empty());
            BOOST_TEST((one.automaton == other.automaton));
        }
    }
    BOOST_TEST(!(lpe::compile({ "CD*L" }, labels()).value().automaton == lpe::compile({ "CD+L" }, labels()).value().automaton));
}

// one automaton holds every expression of a set: a path's state accepts each expression it
// matches, by its place in the set. An expression that cannot be read matches nothing, and is
// named with the place where reading it stopped
BOOST_AUTO_TEST_CASE(moya_lpe_a_set_accepts_each_expression_a_path_matches_test) {
    const lpe::Compiled compiled = lpe::compile({ "C<RD>L", "CD*L", "C<RD L", "C.*'key'" }, labels()).value();
    BOOST_TEST_REQUIRE(compiled.unread.size() == 1U);
    BOOST_TEST(compiled.unread.front().expression == 2U);
    BOOST_TEST(compiled.unread.front().failure.place.value_or(v3d::type::Place {}).column == 6U);
    BOOST_TEST((accepted(compiled.automaton, { kC, kRD, kL }) == std::vector<std::uint32_t> { 0U, 1U }));
    BOOST_TEST((accepted(compiled.automaton, { kC, kTD, kL }) == std::vector<std::uint32_t> { 1U }));
    BOOST_TEST((accepted(compiled.automaton, { kC, kRD, kKey }) == std::vector<std::uint32_t> { 0U, 1U, 3U }));
    BOOST_TEST((accepted(compiled.automaton, { kC, kRG, kKey }) == std::vector<std::uint32_t> { 3U }));
    BOOST_TEST(accepted(compiled.automaton, { kC, kRG, kL }).empty());
    BOOST_TEST(compiled.automaton.symbols == events::symbolsOf(static_cast<std::uint32_t>(labels().size())));
}

// an expression that cannot be read is reported on line 1, at the column, from 1, where reading
// it stopped
BOOST_AUTO_TEST_CASE(moya_lpe_an_expression_that_cannot_be_read_names_its_place_test) {
    const std::vector<std::pair<std::string, std::size_t>> unread {
        { "", 1U },
        { "C(DL", 5U },
        { "CD)L", 3U },
        { "CXL", 2U },
        { "C<Q>L", 3U },
        { "C<RX>L", 4U },
        { "C<R.'a'.>L", 8U },
        { "C<R.key>L", 5U },
        { "C.*'key", 4U },
        { "C[]L", 3U },
        { "C[DL", 5U },
        { "CD{3,1}L", 7U },
        { "CD{33}L", 4U },
        { "CD{x}L", 4U },
        { "C|*L", 3U },
    };
    for (const auto & [expression, column] : unread) {
        BOOST_TEST_CONTEXT(expression) {
            const std::expected<lpe::Pattern, v3d::type::Failure> read = lpe::parse(expression, labels());
            BOOST_TEST_REQUIRE(!read.has_value());
            const v3d::type::Place place = read.error().place.value_or(v3d::type::Place {});
            BOOST_TEST(place.line == 1U);
            BOOST_TEST(place.column == column);
            BOOST_TEST(!read.error().reason.empty());
        }
    }
}

// a set of no expression, or of none that reads, gives an automaton that accepts nothing
BOOST_AUTO_TEST_CASE(moya_lpe_a_set_of_nothing_accepts_nothing_test) {
    for (const std::vector<std::string> & set : { std::vector<std::string> {}, std::vector<std::string> { "C(" } }) {
        const lpe::Compiled compiled = lpe::compile(set, labels()).value();
        BOOST_TEST(compiled.automaton.states() == 1U);
        BOOST_TEST(accepted(compiled.automaton, { kC, kRD, kL }).empty());
    }
}

// an automaton that grows past kMostStates is refused, and says so. A diffuse event some count
// of events before the light needs about twice the states for each one more: eight give 770
// states, within the limit, and nine more than it allows
BOOST_AUTO_TEST_CASE(moya_lpe_an_automaton_past_its_limit_is_refused_test) {
    BOOST_TEST(lpe::compile({ "C.*D.{8}L" }, labels()).value().automaton.states() == 770U);
    const std::expected<lpe::Compiled, v3d::type::Failure> refused = lpe::compile({ "C.*D.{9}L" }, labels());
    BOOST_TEST_REQUIRE(!refused.has_value());
    BOOST_TEST(refused.error().reason == "the light path expressions' automaton holds more than 1024 states");
}

};  // namespace
