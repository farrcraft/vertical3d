/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/brep/BRep.h>
#include <api/brep/Primitives.h>
#include <api/brep/Vertex.h>
#include <vertical3d/src/scene/deform/Deformer.h>
#include <vertical3d/src/scene/deform/Kind.h>
#include <vertical3d/src/scene/deform/Reference.h>
#include <vertical3d/src/scene/deform/Stack.h>
#include <vertical3d/src/scene/evaluation/Evaluator.h>
#include <vertical3d/src/scene/graph/Name.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Joint.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/tests/support/Deformers.h>

#include <cstdint>
#include <set>
#include <span>
#include <string>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec3.hpp>

namespace {

using v3d::editor::scene::deform::Deformer;
using v3d::editor::scene::deform::Kind;
using v3d::editor::scene::deform::Reference;
using v3d::editor::scene::deform::Stack;
using v3d::editor::scene::evaluation::Evaluator;
using v3d::editor::scene::item::Joint;
using v3d::editor::scene::item::Mesh;
using v3d::editor::scene::Scene;
using v3d::editor::test::offset;

/**
 * A kind of deformer that adds the first point of another mesh's shape to every point.
 **/
class Follow final : public Kind {
 public:
    explicit Follow(std::int64_t item) : item_(item) {
    }

    const std::string& name() const noexcept override {
        return name_;
    }

    const std::vector<Setting>& settings() const noexcept override {
        return settings_;
    }

    std::vector<Reference> references(const Deformer& /*deformer*/) const override {
        return { { .item = item_, .result = Reference::Result::Shape } };
    }

    void apply(const Given& given, std::span<glm::vec3> points) const override {
        BOOST_REQUIRE_EQUAL(given.found.size(), 1U);
        BOOST_CHECK(given.found.front().world == nullptr);
        if (given.found.front().shape != nullptr) {
            for (glm::vec3& point : points) {
                point += given.found.front().shape->vertex(0)->point();
            }
        }
    }

 private:
    const std::string name_ = "follow";
    const std::vector<Setting> settings_;
    const std::int64_t item_;
};

/**
 * Three cubes, called One, Two and Three.
 **/
struct Bench {
    Bench() {
        for (const boost::shared_ptr<Mesh>& mesh : { one, two, three }) {
            scene.add(mesh);
        }
        one->name("One");
        two->name("Two");
        three->name("Three");
    }

    /** How far x of a cube's first point is from where the cube holds it. **/
    float moved(const Mesh& mesh) const {
        return scene.evaluate().shape(mesh).geometry->vertex(0)->point().x - mesh.geometry()->vertex(0)->point().x;
    }

    boost::shared_ptr<Mesh> one = boost::make_shared<Mesh>(v3d::brep::cube());
    boost::shared_ptr<Mesh> two = boost::make_shared<Mesh>(v3d::brep::cube());
    boost::shared_ptr<Mesh> three = boost::make_shared<Mesh>(v3d::brep::cube());
    Scene scene;
};

Stack follow(std::int64_t id, const v3d::editor::scene::item::Item& item) {
    Stack stack;
    stack.add({ .id = id, .name = "Follow", .kind = boost::make_shared<Follow>(item.documentId()) });
    return stack;
}

BOOST_AUTO_TEST_SUITE(deform_reference_test)

/**
 * A deformer reads another mesh's shape after that mesh's own deformers, and follows a change to
 * its points. An item that is not a mesh has no shape to read.
 **/
BOOST_FIXTURE_TEST_CASE(a_deformer_reads_another_items_shape, Bench) {
    const float held = two->geometry()->vertex(0)->point().x;
    BOOST_REQUIRE(scene.deformers(one->id(), follow(100, *two)));
    BOOST_CHECK_CLOSE(moved(*one), held, 0.001F);
    BOOST_REQUIRE(scene.deformers(two->id(), offset(101, 3.0F)));
    BOOST_CHECK_CLOSE(moved(*one), held + 3.0F, 0.001F);
    two->geometry()->vertex(0)->point(glm::vec3(5.0F, 0.0F, 0.0F));
    two->geometry()->touch();
    BOOST_CHECK_CLOSE(moved(*one), 8.0F, 0.001F);

    BOOST_REQUIRE(scene.remove(two->id()));
    BOOST_CHECK_SMALL(moved(*one), 0.0001F);
    scene.add(two);
    BOOST_CHECK_CLOSE(moved(*one), 8.0F, 0.001F);

    const boost::shared_ptr<Joint> joint = boost::make_shared<Joint>();
    scene.add(joint);
    BOOST_REQUIRE(scene.deformers(one->id(), follow(100, *joint)));
    BOOST_CHECK_SMALL(moved(*one), 0.0001F);
}

/**
 * Each deformer is given what it refers to, whatever the ones before it refer to and whether they
 * are on.
 **/
BOOST_FIXTURE_TEST_CASE(each_deformer_finds_its_own, Bench) {
    two->geometry()->vertex(0)->point(glm::vec3(5.0F, 0.0F, 0.0F));
    three->geometry()->vertex(0)->point(glm::vec3(20.0F, 0.0F, 0.0F));
    Stack stack = follow(100, *two);
    stack.add({ .id = 101, .name = "Other", .kind = boost::make_shared<Follow>(three->documentId()) });
    BOOST_REQUIRE(scene.deformers(one->id(), stack));
    BOOST_CHECK_CLOSE(moved(*one), 25.0F, 0.001F);
    BOOST_REQUIRE(stack.enable(100, false));
    BOOST_REQUIRE(scene.deformers(one->id(), stack));
    BOOST_CHECK_CLOSE(moved(*one), 20.0F, 0.001F);
    BOOST_REQUIRE(scene.remove(two->id()));
    BOOST_REQUIRE(stack.enable(100, true));
    BOOST_REQUIRE(scene.deformers(one->id(), stack));
    BOOST_CHECK_CLOSE(moved(*one), 20.0F, 0.001F);
}

/**
 * A reference that would make a mesh's shape depend on itself is refused, and the reason names the
 * items. No evaluation is needed between the changes.
 **/
BOOST_FIXTURE_TEST_CASE(a_cycle_is_refused, Bench) {
    const auto reason = [this](const Mesh& mesh, const Stack& stack) {
        const auto refused = scene.bendable(mesh.id(), stack);
        BOOST_REQUIRE(!refused.has_value());
        return refused.error().reason;
    };
    BOOST_CHECK_EQUAL(reason(*one, follow(100, *one)), "the shape of One would be made from itself");
    BOOST_REQUIRE(scene.deformers(one->id(), follow(100, *two)));
    BOOST_REQUIRE(scene.deformers(two->id(), follow(101, *three)));
    const auto revision = scene.revision();
    BOOST_CHECK_EQUAL(reason(*three, follow(102, *one)), "the shape of Three would be made from itself, through One and Two");
    BOOST_CHECK(!scene.deformers(three->id(), follow(102, *one)));
    BOOST_CHECK(three->deformers().empty());
    BOOST_CHECK(scene.revision() == revision);

    // a deformer that is off refers to what it does when it is on, so switching it on is no change
    Stack off = follow(102, *one);
    BOOST_REQUIRE(off.enable(102, false));
    BOOST_CHECK(!scene.bendable(three->id(), off).has_value());

    BOOST_REQUIRE(scene.deformers(one->id(), {}));
    BOOST_CHECK(scene.deformers(three->id(), follow(102, *one)));
    BOOST_CHECK(!scene.bendable(0, {}).has_value());
}

/**
 * Deformers an item was given with no check are kept out of a cycle: the last finds nothing, until
 * the cycle is gone.
 **/
BOOST_FIXTURE_TEST_CASE(a_cycle_that_was_not_refused_is_cut, Bench) {
    two->geometry()->vertex(0)->point(glm::vec3(5.0F, 0.0F, 0.0F));
    one->geometry()->vertex(0)->point(glm::vec3(2.0F, 0.0F, 0.0F));
    one->deformers(follow(100, *two));
    two->deformers(follow(101, *one));
    BOOST_CHECK_CLOSE(moved(*one), 5.0F, 0.001F);
    BOOST_CHECK_SMALL(moved(*two), 0.0001F);
    one->deformers({});
    BOOST_CHECK_SMALL(moved(*one), 0.0001F);
    BOOST_CHECK_CLOSE(moved(*two), 2.0F, 0.001F);
}

/**
 * A move of an item no deformer refers to computes no shape, and one of an item that is referred to
 * computes the shapes made from what moved.
 **/
BOOST_FIXTURE_TEST_CASE(only_what_a_reference_reaches_is_computed, Bench) {
    const boost::shared_ptr<Joint> joint = boost::make_shared<Joint>();
    scene.add(joint);
    Stack stack;
    stack.add({ .id = 100, .name = "Skin", .kind = scene.kinds().named("skin"),
        .skinning = { .binds = { { .group = "Bone", .joint = joint->documentId() } } } });
    one->deformers(stack);
    two->deformers(follow(101, *three));
    Evaluator evaluator;
    evaluator.add(*one);
    evaluator.add(*two);
    evaluator.add(*three);
    evaluator.add(*joint);
    const auto shapes = [&evaluator]() {
        evaluator.evaluate(1.0F);
        std::set<unsigned int> found;
        for (const v3d::editor::scene::graph::Name& name : evaluator.computed()) {
            if (name.value == "shape") {
                found.insert(name.item);
            }
        }
        return found;
    };
    BOOST_CHECK((shapes() == std::set<unsigned int>{ one->id(), two->id(), three->id() }));
    BOOST_CHECK(shapes().empty());
    two->translation(glm::vec3(1.0F));
    three->translation(glm::vec3(1.0F));
    evaluator.update(*two, {});
    evaluator.update(*three, {});
    BOOST_CHECK(shapes().empty());
    joint->translation(glm::vec3(1.0F));
    evaluator.update(*joint, {});
    BOOST_CHECK((shapes() == std::set<unsigned int>{ one->id() }));
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
