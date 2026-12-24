/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Curve.h>
#include <api/brep/BRep.h>
#include <api/brep/Primitives.h>
#include <api/type/Transform.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/evaluation/Evaluator.h>
#include <vertical3d/src/scene/evaluation/Placed.h>
#include <vertical3d/src/scene/graph/Name.h>
#include <vertical3d/src/scene/item/Camera.h>
#include <vertical3d/src/scene/item/Group.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Light.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Properties.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cmath>
#include <limits>
#include <random>
#include <set>
#include <stdexcept>
#include <string>
#include <tuple>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>

#include <glm/ext/quaternion_float.hpp>
#include <glm/geometric.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

namespace {

using v3d::animation::Curve;
using v3d::editor::scene::evaluation::Evaluation;
using v3d::editor::scene::evaluation::Evaluator;
using v3d::editor::scene::evaluation::Placed;
using v3d::editor::scene::Pose;
using v3d::editor::scene::Scene;
using v3d::editor::scene::item::Camera;
using v3d::editor::scene::item::Group;
using v3d::editor::scene::item::Item;
using v3d::editor::scene::item::Light;
using v3d::editor::scene::item::Mesh;

/**
 * What an evaluation computed, in words.
 **/
using Found = std::set<std::string>;

/**
 * A world matrix without its bottom row, column by column.
 **/
using Expected = std::array<float, 12>;

/**
 * A scene changed by a run of random edits. Two made from one seed are given the same edits, but
 * for the ids of their items.
 **/
class Edited final {
 public:
    explicit Edited(std::uint32_t seed) : random_(seed) {
        for (int i = 0; i < 12; ++i) {
            add();
        }
    }

    /**
     * Make one edit.
     **/
    void edit() {
        if (scene_.items().size() < 4) {
            add();
            return;
        }
        const boost::shared_ptr<Item> item = any();
        switch (below(12)) {
            case 0:
                add();
                break;
            case 1:
                scene_.remove(item->id());
                break;
            case 2:
            case 3:
                scene_.parent(item->id(), below(4) == 0 ? 0 : any()->id());
                break;
            case 4:
            case 5:
                key(*item);
                break;
            case 6:
                unkey(*item);
                break;
            case 7:
                scene_.frame(static_cast<int>(below(24)));
                break;
            case 8:
                scene_.order(item->id(), Item::ORDERS.at(below(6)), item->rotation());
                break;
            case 9:
                item->name("Renamed");
                break;
            case 10:
                item->translation(glm::vec3(-0.0F, number(), 0.0F));
                break;
            default:
                pose(item);
                break;
        }
    }

    const Scene& scene() const {
        return scene_;
    }

 private:
    std::uint32_t below(std::uint32_t count) {
        return static_cast<std::uint32_t>(random_()) % count;
    }

    float number() {
        return (static_cast<float>(below(2001)) - 1000.0F) / 100.0F;
    }

    boost::shared_ptr<Item> any() {
        return scene_.items().at(below(static_cast<std::uint32_t>(scene_.items().size())));
    }

    void add() {
        boost::shared_ptr<Item> item;
        switch (below(4)) {
            case 0:
                item = boost::make_shared<Camera>();
                break;
            case 1:
                item = boost::make_shared<Light>();
                break;
            case 2:
                item = boost::make_shared<Mesh>(boost::make_shared<v3d::brep::BRep>());
                break;
            default:
                item = boost::make_shared<Group>();
                break;
        }
        pose(item);
        scene_.add(item);
    }

    void pose(const boost::shared_ptr<Item>& item) {
        v3d::type::Transform placement;
        for (int i = 0; i < 3; ++i) {
            placement.position[i] = number();
            placement.scale[i] = 0.1F + std::abs(number());
        }
        for (int i = 0; i < 4; ++i) {
            placement.rotation[i] = number() + 0.001F;
        }
        placement.rotation = glm::normalize(placement.rotation);
        item->placement(placement);
        if (const boost::shared_ptr<Camera> camera = v3d::editor::scene::item::as<Camera>(item)) {
            Camera::Lens lens = camera->lens();
            lens.fov = 50.0F + number();
            camera->lens(lens);
        } else if (const boost::shared_ptr<Light> light = v3d::editor::scene::item::as<Light>(item)) {
            Light::Emission emission = light->emission();
            emission.intensity = std::abs(number());
            light->emission(emission);
        }
    }

    void key(const Item& item) {
        const std::vector<std::string>& paths = v3d::editor::scene::properties(item.kind());
        const std::uint32_t count = 1 + below(4);
        std::vector<Curve::Key> keys;
        keys.reserve(count);
        for (std::uint32_t i = 0; i < count; ++i) {
            keys.push_back({ .frame = static_cast<float>(i * 5), .value = number(),
                .interpolation = std::array{ Curve::Interpolation::Step, Curve::Interpolation::Linear, Curve::Interpolation::Bezier }.at(below(3)) });
        }
        scene_.curve(item.id(), paths.at(below(static_cast<std::uint32_t>(paths.size()))), Curve(keys));
    }

    void unkey(const Item& item) {
        const v3d::editor::scene::Curves curves = scene_.curves(item.id());
        if (!curves.empty()) {
            scene_.curve(item.id(), curves.begin()->first, Curve());
        }
    }

    Scene scene_;
    std::mt19937 random_;
};

/**
 * An evaluator with a group, a group beneath it, a mesh beneath that, and a light apart from them,
 * all evaluated once.
 **/
struct Family final {
    Family() {
        for (const boost::shared_ptr<Item>& item : { top, middle, mesh, light }) {
            evaluator.add(*item);
        }
        BOOST_REQUIRE(evaluator.parent(mesh->id(), middle->id()).has_value());
        BOOST_REQUIRE(evaluator.parent(middle->id(), top->id()).has_value());
        static_cast<void>(evaluator.evaluate(1.0F));
    }

    /**
     * What an evaluation of a frame computes, each as the item's place in the family and the
     * result: "0 pose" is the top group's pose.
     **/
    Found computed(float frame) {
        for (const boost::shared_ptr<Item>& item : { top, middle, mesh, light }) {
            evaluator.update(*item, {});
        }
        static_cast<void>(evaluator.evaluate(frame));
        Found found;
        for (const v3d::editor::scene::graph::Name& name : evaluator.computed()) {
            found.insert(std::to_string(name.item - top->id()) + " " + name.value);
        }
        BOOST_TEST(found.size() == evaluator.computed().size());
        return found;
    }

    boost::shared_ptr<Item> top = boost::make_shared<Group>();
    boost::shared_ptr<Item> middle = boost::make_shared<Group>();
    boost::shared_ptr<Item> mesh = boost::make_shared<Mesh>(v3d::brep::cube());
    boost::shared_ptr<Item> light = boost::make_shared<Light>();
    Evaluator evaluator;
};

/**
 * Every number an evaluation gives for one item, as bits, so that two evaluations can be held to
 * the same ones.
 **/
std::vector<std::uint32_t> bits(const Evaluation& evaluation, const Item& item) {
    std::vector<std::uint32_t> found;
    const auto take = [&found](float value) { found.push_back(std::bit_cast<std::uint32_t>(value)); };
    const Placed placed = evaluation.placed(item.id());
    for (const glm::mat4& matrix : { placed.parent, placed.local, placed.world }) {
        for (int i = 0; i < 16; ++i) {
            take(matrix[i / 4][i % 4]);
        }
    }
    const Pose pose = evaluation.pose(item);
    for (int i = 0; i < 3; ++i) {
        take(pose.placement.position[i]);
        take(pose.placement.scale[i]);
        take(pose.emission.colour[i]);
    }
    for (int i = 0; i < 4; ++i) {
        take(pose.placement.rotation[i]);
    }
    for (const float value : { pose.lens.fov, pose.lens.extent, pose.lens.clipping.x, pose.lens.clipping.y,
        pose.emission.intensity, pose.emission.cone, pose.emission.delta }) {
        take(value);
    }
    found.push_back(static_cast<std::uint32_t>(pose.order));
    found.push_back(static_cast<std::uint32_t>(pose.lens.projection));
    found.push_back(static_cast<std::uint32_t>(pose.emission.type));
    return found;
}

/**
 * Hold what one scene shows to what another does, item by item in their order.
 **/
void checkSame(const Scene& first, const Evaluation& one, const Scene& second, const Evaluation& other) {
    BOOST_REQUIRE_EQUAL(first.items().size(), second.items().size());
    for (std::size_t i = 0; i < first.items().size(); ++i) {
        BOOST_TEST(bits(one, *first.items()[i]) == bits(other, *second.items()[i]), "item " << i);
    }
}

BOOST_AUTO_TEST_CASE(evaluator_any_edits_test) {
    // a scene evaluated after each of its edits shows what one evaluated only after the last does,
    // to the bit
    for (std::uint32_t seed = 1; seed <= 40; ++seed) {
        for (const int edits : { 5, 25, 80 }) {
            Edited often(seed);
            Edited once(seed);
            for (int i = 0; i < edits; ++i) {
                often.edit();
                once.edit();
                static_cast<void>(often.scene().evaluate());
                static_cast<void>(often.scene().evaluate(static_cast<float>(i % 23)));
            }
            checkSame(often.scene(), often.scene().evaluate(), once.scene(), once.scene().evaluate());
            checkSame(often.scene(), often.scene().evaluate(7.25F), once.scene(), once.scene().evaluate(7.25F));
        }
    }
}

BOOST_AUTO_TEST_CASE(evaluator_moved_item_test) {
    Family family;
    BOOST_TEST(family.computed(1.0F).empty());

    // an item that moves computes itself and what is beneath it
    family.top->translation(glm::vec3(1.0F, 0.0F, 0.0F));
    BOOST_TEST(family.computed(1.0F) == Found({ "0 pose", "0 placed", "1 placed", "2 placed" }), boost::test_tools::per_element());
    family.middle->translation(glm::vec3(1.0F, 0.0F, 0.0F));
    BOOST_TEST(family.computed(1.0F) == Found({ "1 pose", "1 placed", "2 placed" }), boost::test_tools::per_element());
    family.light->translation(glm::vec3(1.0F, 0.0F, 0.0F));
    BOOST_TEST(family.computed(1.0F) == Found({ "3 pose", "3 placed" }), boost::test_tools::per_element());

    // and so does one given another parent, whose pose is the same
    BOOST_REQUIRE(family.evaluator.parent(family.middle->id(), 0).has_value());
    BOOST_TEST(family.computed(1.0F) == Found({ "1 placed", "2 placed" }), boost::test_tools::per_element());
}

BOOST_AUTO_TEST_CASE(evaluator_same_values_test) {
    Family family;
    // each of these moves the item's revision, and changes nothing an evaluation shows
    const std::uint64_t before = family.mesh->revision();
    family.mesh->name("Renamed");
    family.mesh->shown({ .views = false, .renders = true });
    family.mesh->translation(family.mesh->translation());
    const boost::shared_ptr<Mesh> mesh = v3d::editor::scene::item::as<Mesh>(family.mesh);
    mesh->geometry(v3d::brep::cube());
    BOOST_TEST(family.mesh->revision() > before);
    BOOST_TEST(family.computed(1.0F).empty());

    // a negative zero can give another result than a zero, so it is a change
    family.mesh->translation(glm::vec3(-0.0F, 0.0F, 0.0F));
    BOOST_TEST(family.computed(1.0F) == Found({ "2 pose", "2 placed" }), boost::test_tools::per_element());

    // so is a change to what a kind holds, whether or not a curve can drive it
    const boost::shared_ptr<Light> light = v3d::editor::scene::item::as<Light>(family.light);
    Light::Emission emission = light->emission();
    emission.type = Light::Type::Spot;
    light->emission(emission);
    BOOST_TEST(family.computed(1.0F) == Found({ "3 pose", "3 placed" }), boost::test_tools::per_element());
}

BOOST_AUTO_TEST_CASE(evaluator_frame_test) {
    Family family;
    // with no curves, every frame is the same
    BOOST_TEST(family.computed(2.0F).empty());

    const Curve rising({ { .frame = 0.0F, .value = 0.0F, .interpolation = Curve::Interpolation::Linear }, { .frame = 10.0F, .value = 10.0F } });
    const Found beneath({ "1 pose", "1 placed", "2 placed" });
    family.evaluator.curves(family.middle->id(), { { "translation.x", rising } });
    BOOST_TEST(family.computed(2.0F) == beneath, boost::test_tools::per_element());
    BOOST_TEST(family.computed(2.0F).empty());
    BOOST_TEST(family.computed(3.0F) == beneath, boost::test_tools::per_element());
    BOOST_TEST(family.evaluator.evaluate(3.0F).placed(family.mesh->id()).world[3].x == 3.0F);

    // a pending edit shows over the curve
    family.middle->translation(glm::vec3(7.0F, 0.0F, 0.0F));
    family.evaluator.update(*family.middle, { "translation.x" });
    BOOST_TEST(family.evaluator.evaluate(3.0F).placed(family.mesh->id()).world[3].x == 7.0F);
    family.evaluator.update(*family.middle, {});
    BOOST_TEST(family.evaluator.evaluate(3.0F).placed(family.mesh->id()).world[3].x == 3.0F);

    // and with the curve gone the item shows its own value at every frame again
    family.evaluator.curves(family.middle->id(), {});
    BOOST_TEST(family.evaluator.evaluate(3.0F).placed(family.mesh->id()).world[3].x == 7.0F);
    BOOST_TEST(family.computed(4.0F).empty());
}

BOOST_AUTO_TEST_CASE(evaluator_refusals_test) {
    Family family;
    const unsigned int top = family.top->id();
    const unsigned int mesh = family.mesh->id();

    // a link that would place an item by itself is refused, and changes nothing
    BOOST_TEST(!family.evaluator.parent(top, top).has_value());
    BOOST_TEST(!family.evaluator.parent(top, mesh).has_value());
    BOOST_TEST(family.computed(1.0F).empty());

    BOOST_CHECK_THROW(std::ignore = family.evaluator.evaluate(std::numeric_limits<float>::quiet_NaN()), std::invalid_argument);

    // an item it does not hold is refused by each change
    family.evaluator.remove(mesh);
    BOOST_CHECK_THROW(family.evaluator.remove(mesh), std::out_of_range);
    BOOST_CHECK_THROW(family.evaluator.curves(mesh, {}), std::out_of_range);
    BOOST_CHECK_THROW(family.evaluator.update(*family.mesh, {}), std::out_of_range);
    BOOST_CHECK_THROW(std::ignore = family.evaluator.parent(mesh, top), std::out_of_range);
    BOOST_CHECK_THROW(std::ignore = family.evaluator.parent(top, mesh), std::out_of_range);

    // one added again starts with no parent, and one added twice keeps the one it has
    family.evaluator.add(*family.mesh);
    family.top->translation(glm::vec3(5.0F, 0.0F, 0.0F));
    family.evaluator.update(*family.top, {});
    BOOST_TEST(family.evaluator.evaluate(1.0F).placed(mesh).world[3].x == 0.0F);
    BOOST_REQUIRE(family.evaluator.parent(mesh, top).has_value());
    family.evaluator.add(*family.mesh);
    BOOST_TEST(family.evaluator.evaluate(1.0F).placed(mesh).world[3].x == 5.0F);

    family.evaluator.clear();
    static_cast<void>(family.evaluator.evaluate(1.0F));
    BOOST_TEST(family.evaluator.computed().empty());
}

BOOST_AUTO_TEST_CASE(evaluator_expected_values_test) {
    Scene scene;
    const boost::shared_ptr<Group> group = boost::make_shared<Group>();
    const boost::shared_ptr<Camera> camera = boost::make_shared<Camera>();
    const boost::shared_ptr<Light> light = boost::make_shared<Light>();
    // each item is added before its parent
    scene.add(light);
    scene.add(camera);
    scene.add(group);
    BOOST_REQUIRE(scene.parent(light->id(), camera->id()));
    BOOST_REQUIRE(scene.parent(camera->id(), group->id()));

    group->translation(glm::vec3(1.0F, 2.0F, 3.0F));
    group->scale(glm::vec3(2.0F, 1.0F, 0.5F));
    scene.order(group->id(), Item::Order::ZXY, v3d::editor::scene::fromEuler(glm::vec3(10.0F, 20.0F, 30.0F), Item::Order::ZXY));
    scene.order(camera->id(), Item::Order::YZX, v3d::editor::scene::fromEuler(glm::vec3(40.0F, 5.0F, -25.0F), Item::Order::YZX));
    light->translation(glm::vec3(0.0F, -1.0F, 4.0F));
    scene.frame(1);

    const Curve turn({ { .frame = 1.0F, .value = 10.0F }, { .frame = 9.0F, .value = 80.0F }, { .frame = 13.0F, .value = 45.0F } });
    const Curve slide({ { .frame = 3.0F, .value = -2.0F, .interpolation = Curve::Interpolation::Linear }, { .frame = 11.0F, .value = 6.0F } });
    BOOST_REQUIRE(scene.curve(group->id(), "rotation.y", turn));
    BOOST_REQUIRE(scene.curve(camera->id(), "translation.z", slide));
    BOOST_REQUIRE(scene.curve(camera->id(), "rotation.x", turn));
    BOOST_REQUIRE(scene.curve(camera->id(), "lens.fov", turn));
    BOOST_REQUIRE(scene.curve(light->id(), "emission.intensity", slide));

    // the values are those the scene has always given. The angles go through the sines of the
    // machine's own library, which can differ in the last bits
    const auto check = [&](const Evaluation& evaluation, const Expected& expected, float fov, float intensity) {
        const glm::mat4 world = evaluation.placed(light->id()).world;
        for (int i = 0; i < 12; ++i) {
            BOOST_TEST(world[i / 3][i % 3] == expected.at(static_cast<std::size_t>(i)), boost::test_tools::tolerance(1e-4F));
        }
        BOOST_TEST(evaluation.pose(*camera).lens.fov == fov, boost::test_tools::tolerance(1e-4F));
        BOOST_TEST(evaluation.pose(*light).emission.intensity == intensity, boost::test_tools::tolerance(1e-4F));
    };
    check(scene.evaluate(), { 1.73994792F, 0.562238753F, -0.288072973F, 0.330893785F, 1.16375184F, 0.231156737F,
        0.318033099F, -0.185306877F, 0.41322735F, 1.77022862F, 0.268668771F, 3.45190644F }, 10.0F, 0.0F);
    check(scene.evaluate(6.5F), { 0.657405257F, 0.83322233F, -1.47956932F, 0.713963509F, 0.687309384F, -0.240874588F,
        0.331069231F, -0.733563662F, -0.496540546F, 2.27283239F, -1.75180006F, 1.58122015F }, 63.7646484F, 1.5F);

    // an edit to the camera, some of whose properties are keyed, shows whole until the frame is set
    camera->translation(glm::vec3(0.5F, 0.0F, 9.0F));
    camera->rotation(v3d::editor::scene::fromEuler(glm::vec3(60.0F, -5.0F, 15.0F), Item::Order::YZX));
    check(scene.evaluate(), { 1.66826224F, 0.970036387F, 0.0171056166F, -0.602956116F, 0.0843870863F, 0.552689075F,
        0.302323312F, -0.869872391F, 0.0376646221F, 4.44973993F, -1.8528893F, 6.89739943F }, 10.0F, 0.0F);
    check(scene.evaluate(1.0F), { 1.5701865F, 1.13994217F, -0.00543053448F, -0.878498852F, 0.541842043F, 0.338391364F,
        0.0284337923F, -0.334228486F, 0.438905567F, 2.68916941F, 0.787295818F, 3.38250589F }, 10.0F, 0.0F);

    scene.frame(12);
    check(scene.evaluate(), { 1.26670098F, 1.00818324F, -1.05275655F, -0.161416382F, 0.204782039F, 0.846584797F,
        0.288426965F, -0.803990185F, -0.0803243518F, 5.21199512F, -1.44928336F, 3.09992242F }, 50.46875F, 6.0F);
    BOOST_REQUIRE(scene.parent(light->id(), group->id()));
    check(scene.evaluate(), { 1.23637938F, 0.984807789F, -1.2253654F, -0.202261895F, 0.852868557F, 0.481357872F,
        0.379780114F, -0.0868240818F, 0.313414544F, 2.72138238F, 0.799835086F, 3.77230024F }, 50.46875F, 6.0F);
}

};  // namespace
