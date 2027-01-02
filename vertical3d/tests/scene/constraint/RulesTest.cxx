/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/type/Failure.h>
#include <vertical3d/src/command/constraint/Change.h>
#include <vertical3d/src/scene/constraint/Constraint.h>
#include <vertical3d/src/scene/constraint/Kind.h>
#include <vertical3d/src/scene/constraint/Kinds.h>
#include <vertical3d/src/scene/constraint/List.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/tests/support/constraint/Leg.h>

#include <cstdint>
#include <functional>
#include <limits>
#include <set>
#include <string>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>

namespace v3d::editor::scene::constraint {
namespace {

/**
 * Why a scene refuses one constraint, or nothing when it takes it.
 **/
std::string refusal(const v3d::editor::test::Leg& leg, Constraint wanted) {
    List list;
    wanted.id = leg.scene->nextDocumentId();
    list.add(wanted);
    const auto allowed = leg.scene->constrainable(list);
    BOOST_CHECK_EQUAL(leg.scene->constraints(list).has_value(), allowed.has_value());
    BOOST_CHECK_EQUAL(leg.scene->constraints().empty(), !allowed.has_value());
    return allowed ? std::string() : allowed.error().reason;
}

/**
 * Every kind has a name of its own and a weight, and each setting starts within its range.
 **/
BOOST_AUTO_TEST_CASE(constraint_kinds_test) {
    std::set<std::string> names;
    for (const boost::shared_ptr<const Kind>& kind : kinds()) {
        BOOST_CHECK(names.insert(kind->name()).second);
        BOOST_CHECK(kindNamed(kind->name()) == kind);
        BOOST_CHECK(!kind->title().empty());
        BOOST_CHECK_EQUAL(kind->settings().front().name, "weight");
        std::set<std::string> settings;
        for (const Kind::Setting& setting : kind->settings()) {
            BOOST_CHECK(settings.insert(setting.name).second);
            BOOST_CHECK(setting.initial >= setting.minimum && setting.initial <= setting.maximum);
        }
    }
    BOOST_CHECK((names == std::set<std::string>{ "aim", "ik", "parent" }));
    BOOST_CHECK(!kindNamed("IK"));
}

/**
 * A constraint that breaks a rule is refused, the reason names the items, and the scene keeps what
 * it had.
 **/
BOOST_AUTO_TEST_CASE(constraint_refusals_name_the_items_test) {
    const v3d::editor::test::Leg leg;
    const boost::shared_ptr<item::flat::Joint> flat = boost::make_shared<item::flat::Joint>();
    flat->name("Paper");
    leg.scene->add(flat);
    BOOST_REQUIRE(leg.scene->parent(leg.knee->id(), leg.shin->id()));
    struct Wrong final {
        const char* said;
        Constraint constraint;
        std::function<void(Constraint*)> change;
    };
    const auto ik = leg.ik();
    const std::vector<Wrong> wrongs = {
        { "Leg.L poses Shin.L twice", ik, [&](Constraint* each) { each->items.push_back(leg.shin->documentId()); } },
        { "Leg.L poses no item", ik, [](Constraint* each) { each->items.clear(); } },
        { "Leg.L poses item 900, which is not in the scene", ik, [](Constraint* each) { each->items = { 900 }; } },
        { "Leg.L bends a chain, in which Thigh.L has to be beneath Shin.L", ik,
            [&](Constraint* each) { each->items = { leg.shin->documentId(), leg.thigh->documentId() }; } },
        { "Leg.L bends a chain of joints, and Prop is not a joint", ik, [&](Constraint* each) { each->items = { leg.prop->documentId() }; } },
        { "Leg.L cannot follow Thigh.L, which it poses", ik, [&](Constraint* each) { each->target = leg.thigh->documentId(); } },
        { "Leg.L cannot follow Foot.L, which is beneath Thigh.L, an item it poses", ik, [&](Constraint* each) { each->target = leg.foot->documentId(); } },
        { "Leg.L cannot follow Knee, which is beneath Thigh.L, an item it poses", ik, [&](Constraint* each) { each->pole = leg.knee->documentId(); } },
        { "Leg.L cannot follow Paper, which is a 2D joint", ik, [&](Constraint* each) { each->target = flat->documentId(); } },
        { "Held cannot pose Paper, which is a 2D joint", leg.parent(), [&](Constraint* each) { each->items = { flat->documentId() }; } },
        { "Held cannot have Goal.L as a pole, since its kind has none", leg.parent(), [&](Constraint* each) { each->pole = leg.goal->documentId(); } },
        { "Look poses one item, and was given Camera and Prop", leg.aim(), [&](Constraint* each) { each->items.push_back(leg.prop->documentId()); } },
        { "the weight of Leg.L is missing or out of range", ik, [](Constraint* each) { each->numbers["weight"] = 1.5F; } },
        { "the axis.x of Look is missing or out of range", leg.aim(),
            [](Constraint* each) { each->numbers["axis.x"] = std::numeric_limits<float>::infinity(); } },
        { "Look has a number its kind does not", leg.aim(), [](Constraint* each) { each->numbers["roll"] = 0.0F; } },
    };
    for (const Wrong& wrong : wrongs) {
        BOOST_TEST_CONTEXT(wrong.said) {
            Constraint given = wrong.constraint;
            given.pole = 0;
            wrong.change(&given);
            BOOST_CHECK_EQUAL(refusal(leg, given), wrong.said);
        }
    }
    Constraint allowed = ik;
    allowed.pole = 0;
    BOOST_CHECK_EQUAL(refusal(leg, allowed), "");
}

/**
 * A constraint cannot follow an item whose place depends on one it poses, whether through parents,
 * through other constraints or both, and whichever of them is made last. One that is off counts.
 **/
BOOST_AUTO_TEST_CASE(constraint_cycles_are_refused_test) {
    const v3d::editor::test::Leg leg;
    BOOST_REQUIRE(leg.scene->parent(leg.goal->id(), leg.prop->id()));
    Constraint ik = leg.ik();
    ik.on = false;
    const std::int64_t bent = leg.add(ik);
    const auto held = v3d::editor::command::constraint::Change::add(leg.scene, leg.parent());
    BOOST_REQUIRE(!held.has_value());
    BOOST_CHECK_NE(held.error().reason.find("Leg.L cannot follow Goal.L, whose place depends on Shin.L, an item it poses, through Prop and Foot.L"), std::string::npos);

    // with the goal apart both are allowed, and it cannot then be put beneath the prop
    BOOST_REQUIRE(leg.scene->parent(leg.goal->id(), 0));
    leg.add(leg.parent());
    BOOST_CHECK(!leg.scene->parentable(leg.goal->id(), leg.prop->id()).has_value());
    BOOST_CHECK(!leg.scene->parent(leg.goal->id(), leg.prop->id()));
    List list = leg.scene->constraints();
    Constraint round = *list.at(bent);
    round.pole = leg.prop->documentId();
    BOOST_REQUIRE(list.replace(round));
    BOOST_CHECK(!leg.scene->constrainable(list).has_value());

    // the same item read by both makes no circle
    round.pole = leg.hip->documentId();
    BOOST_REQUIRE(list.replace(round));
    BOOST_CHECK(leg.scene->constrainable(list).has_value());
}

/**
 * Two constraints of a scene do not share a name, and a target that is not there is allowed.
 **/
BOOST_AUTO_TEST_CASE(constraint_names_and_missing_targets_test) {
    const v3d::editor::test::Leg leg;
    List list;
    Constraint first = leg.aim();
    first.id = 20;
    first.target = 900;
    Constraint second = leg.parent();
    second.id = 21;
    list.add(first);
    list.add(second);
    BOOST_CHECK(leg.scene->constrainable(list).has_value());
    second.name = first.name;
    BOOST_REQUIRE(list.replace(second));
    BOOST_REQUIRE(!leg.scene->constrainable(list).has_value());
    BOOST_CHECK_EQUAL(leg.scene->constrainable(list).error().reason, "another constraint has the name or the id of Look");
}

};  // namespace
};  // namespace v3d::editor::scene::constraint
