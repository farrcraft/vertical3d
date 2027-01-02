/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Curve.h>
#include <vertical3d/src/scene/constraint/Constraint.h>
#include <vertical3d/src/scene/constraint/Kind.h>
#include <vertical3d/src/scene/constraint/Kinds.h>
#include <vertical3d/src/scene/constraint/List.h>
#include <vertical3d/src/scene/evaluation/Evaluator.h>
#include <vertical3d/src/scene/graph/Name.h>
#include <vertical3d/src/scene/item/Group.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Joint.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/scene/Timeline.h>
#include <vertical3d/tests/support/constraint/Hold.h>
#include <vertical3d/tests/support/Evaluations.h>
#include <vertical3d/tests/support/Limb.h>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <random>
#include <set>
#include <string>
#include <thread>
#include <tuple>
#include <utility>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec3.hpp>

namespace {

namespace constraint = v3d::editor::scene::constraint;
using v3d::editor::scene::evaluation::Evaluator;
using v3d::editor::scene::item::Group;
using v3d::editor::scene::item::Item;
using v3d::editor::scene::item::Joint;
using v3d::editor::scene::Scene;
using v3d::editor::scene::Timeline;
using v3d::editor::test::bits;
using v3d::editor::test::hold;
using v3d::editor::test::Limb;
using v3d::editor::test::scratch;

/**
 * Two cups, each held at a hand of its own.
 **/
struct Pair {
    Pair() {
        for (const auto& [name, item] : { std::pair("left", left), std::pair("leftHand", leftHand), std::pair("right", right), std::pair("rightHand", rightHand) }) {
            item->name(name);
            scene.add(item);
        }
        hold(&scene, *left, *leftHand);
        hold(&scene, *right, *rightHand);
        computed();
    }

    /** What the next evaluation computes, in words. **/
    std::set<std::string> computed() {
        if (!evaluator) {
            evaluator = boost::make_shared<Evaluator>(0U);
            v3d::editor::test::enter(scene, evaluator.get());
        }
        for (const boost::shared_ptr<Item>& each : scene.items()) {
            evaluator->update(*each, {});
        }
        std::ignore = evaluator->evaluate(1.0F);
        std::set<std::string> found;
        for (const v3d::editor::scene::graph::Name& name : evaluator->computed()) {
            found.insert(scene.item(name.item)->name() + " " + name.value);
        }
        return found;
    }

    Scene scene;
    boost::shared_ptr<Group> left = boost::make_shared<Group>();
    boost::shared_ptr<Group> leftHand = boost::make_shared<Group>();
    boost::shared_ptr<Group> right = boost::make_shared<Group>();
    boost::shared_ptr<Group> rightHand = boost::make_shared<Group>();
    boost::shared_ptr<Evaluator> evaluator;
};

/**
 * A scene of joints and groups with constraints, changed by a run of random edits.
 **/
class Edited final {
 public:
    explicit Edited(std::uint32_t seed) : random_(seed) {
        for (int each = 0; each < 10; each++) {
            add();
        }
    }

    void edit() {
        const boost::shared_ptr<Item> item = any();
        constraint::List list = scene_.constraints();
        const std::size_t held = list.constraints().size();
        switch (below(10)) {
            case 0:
                add();
                break;
            case 1:
                if (scene_.items().size() > 6) {
                    scene_.remove(item->id());
                }
                break;
            case 2:
            case 3:
                scene_.parent(item->id(), below(3) == 0 ? 0 : any()->id());
                break;
            case 4:
                if (item->kind() == Item::Kind::Joint) {
                    static_cast<Joint&>(*item).length(number());
                }
                break;
            case 5:
            case 6:
                constrain(&list, *item);
                break;
            case 7:
                if (held > 0) {
                    change(&list, below(held));
                }
                break;
            default:
                item->translation(glm::vec3(number(), number(), number()));
                item->rotation(Limb::turn(number() * 40.0F));
                item->scale(glm::vec3(number(), 1.0F, number()));
                break;
        }
    }

    const Scene& scene() const {
        return scene_;
    }

 private:
    void constrain(constraint::List* list, const Item& item) {
        const std::vector<const char*> kinds = { "ik", "aim", "parent" };
        constraint::Constraint made{ .id = scene_.nextDocumentId(), .kind = constraint::kindNamed(kinds[below(kinds.size())]), .items = { item.documentId() },
            .target = any()->documentId() };
        made.name = std::to_string(made.id);
        for (const constraint::Kind::Setting& setting : made.kind->settings()) {
            made.numbers[setting.name] = setting.initial;
        }
        const boost::shared_ptr<Item> above = scene_.parent(item.id());
        if (above && made.kind->chains()) {
            made.items.insert(made.items.begin(), above->documentId());
        }
        list->add(made);
        // one that breaks a rule is refused, which leaves the scene as it was
        if (scene_.constraints(*list).has_value()) {
            scene_.nextDocumentId(made.id + 1);
        }
    }

    void change(constraint::List* list, std::size_t place) {
        constraint::Constraint each = list->constraints()[place];
        switch (below(4)) {
            case 0:
                list->remove(each.id);
                break;
            case 1:
                list->reorder(each.id, 0);
                break;
            case 2:
                each.on = !each.on;
                list->replace(each);
                break;
            default:
                each.numbers.at("weight") = 0.5F * static_cast<float>(below(3));
                list->replace(each);
                break;
        }
        BOOST_REQUIRE(scene_.constraints(*list).has_value());
    }

    void add() {
        boost::shared_ptr<Item> made;
        if (below(3) == 0) {
            made = boost::make_shared<Group>();
        } else {
            made = boost::make_shared<Joint>();
        }
        made->name("item" + std::to_string(scene_.nextDocumentId()));
        made->translation(glm::vec3(number(), number(), number()));
        scene_.add(made);
        scene_.parent(made->id(), any()->id());
    }

    boost::shared_ptr<Item> any() {
        return scene_.items()[below(scene_.items().size())];
    }

    std::size_t below(std::size_t count) {
        return random_() % count;
    }

    float number() {
        return 0.5F + (static_cast<float>(below(100)) * 0.02F);
    }

    Scene scene_;
    std::mt19937 random_;
};

BOOST_AUTO_TEST_SUITE(evaluation_groups_test)

/**
 * A change to an item that one constraint reads computes that constraint's group and nothing of
 * another. A change to an item of neither computes no group.
 **/
BOOST_FIXTURE_TEST_CASE(a_group_is_solved_by_itself, Pair) {
    BOOST_TEST(computed().empty());
    leftHand->translation(glm::vec3(1.0F, 2.0F, 3.0F));
    BOOST_TEST(computed() == std::set<std::string>({ "leftHand pose", "leftHand placed", "left solved", "left placed" }), boost::test_tools::per_element());
    right->translation(glm::vec3(4.0F, 0.0F, 0.0F));
    BOOST_TEST(computed() == std::set<std::string>({ "right pose", "right solved", "right placed" }), boost::test_tools::per_element());

    // the two are one group once the one's target is posed by the other
    hold(&scene, *leftHand, *right);
    evaluator.reset();
    computed();
    rightHand->translation(glm::vec3(0.0F, 7.0F, 0.0F));
    BOOST_TEST(computed() == std::set<std::string>({ "rightHand pose", "rightHand placed", "left solved", "left placed", "leftHand placed", "right placed" }),
        boost::test_tools::per_element());
}

/**
 * Whatever is done to a scene with constraints, what it shows is to the bit what an evaluator that
 * is given the scene as it ends shows.
 **/
BOOST_AUTO_TEST_CASE(edits_show_what_a_new_evaluator_does) {
    std::size_t solved = 0;
    for (const std::uint32_t seed : { 1U, 2U, 3U, 4U, 5U, 6U }) {
        Edited edited(seed);
        for (int each = 0; each < 250; each++) {
            edited.edit();
            BOOST_REQUIRE_MESSAGE(bits(edited.scene(), edited.scene().evaluate()) == bits(edited.scene(), scratch(edited.scene(), 1.0F)),
                "seed " << seed << ", edit " << each);
            for (const boost::shared_ptr<Item>& item : edited.scene().items()) {
                solved += edited.scene().evaluate().placed(item->id()).solved ? 1U : 0U;
            }
        }
    }
    // the runs do solve something
    BOOST_TEST(solved > 1000U);
}

/**
 * Two arms on IK show the same to the bit on any number of threads, and in the frames evaluated
 * ahead.
 **/
BOOST_AUTO_TEST_CASE(groups_on_threads_show_the_same) {
    constexpr int LAST = 8;
    const boost::shared_ptr<Scene> scene = boost::make_shared<Scene>();
    std::vector<Limb> arms;
    for (const float side : { -1.0F, 1.0F }) {
        const Limb& arm = arms.emplace_back(scene);
        const boost::shared_ptr<Group> goal = boost::make_shared<Group>();
        goal->translation(glm::vec3(3.5F, side, 0.5F));
        scene->add(goal);
        v3d::animation::Curve slide;
        slide.set(1.0F, 0.0F);
        slide.set(static_cast<float>(LAST), side);
        BOOST_REQUIRE(scene->curve(arm.spine->id(), "translation.y", slide));
        v3d::editor::test::constrain(scene.get(), { .name = side < 0.0F ? "Right" : "Left", .kind = constraint::kindNamed("ik"),
            .items = { arm.shoulder->documentId(), arm.elbow->documentId() }, .target = goal->documentId() });
    }
    scene->frame(LAST);
    for (const Limb& arm : arms) {
        BOOST_REQUIRE(scene->evaluate().placed(arm.elbow->id()).solved.has_value());
    }
    for (const std::size_t threads : { 1U, 4U }) {
        Evaluator evaluator(threads);
        v3d::editor::test::enter(*scene, &evaluator);
        std::ignore = evaluator.evaluate(1.0F, Evaluator::Edits::LeftOut);
        Timeline range;
        range.start = 1;
        range.end = LAST;
        range.frame = 1;
        const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(30);
        while (evaluator.frames().size() < static_cast<std::size_t>(LAST) && std::chrono::steady_clock::now() < until) {
            evaluator.ahead(range);
            std::this_thread::sleep_for(std::chrono::microseconds(200));
            evaluator.collect();
        }
        for (int frame = 1; frame <= LAST; frame++) {
            const float at = static_cast<float>(frame);
            BOOST_TEST(bits(*scene, evaluator.evaluate(at, Evaluator::Edits::LeftOut)) == bits(*scene, scratch(*scene, at)), "frame " << frame);
            BOOST_TEST(evaluator.computed().empty());
        }
    }
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
