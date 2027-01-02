/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */


#include <api/animation/Channel.h>
#include <api/animation/Clip.h>
#include <api/animation/constraint/ChainIk.h>
#include <api/animation/constraint/Ik.h>
#include <api/animation/constraint/Keys.h>
#include <api/animation/constraint/Layout.h>
#include <api/animation/constraint/Mapping.h>
#include <api/animation/constraint/Path.h>
#include <api/animation/constraint/Physics.h>
#include <api/animation/constraint/Slider.h>
#include <api/animation/constraint/Solver.h>
#include <api/animation/constraint/Transform.h>
#include <api/animation/Pose.h>
#include <api/animation/Skeleton.h>
#include <api/animation/Solved.h>
#include <api/animation/Springs.h>
#include <api/curve/Curve.h>
#include <api/curve/Poly.h>
#include <api/interchange/Channel.h>
#include <api/interchange/constraint/Channels.h>
#include <api/interchange/constraint/Skeleton.h>
#include <api/interchange/Node.h>
#include <api/interchange/Rescale.h>
#include <api/interchange/Scene.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace {

namespace solvers = v3d::animation::constraint;
using v3d::interchange::Channel;
using v3d::interchange::Node;
using v3d::interchange::Scene;
using Solver = boost::shared_ptr<const solvers::Solver>;

constexpr float FACTOR = 100.0F;
constexpr float CLOSE = 1e-3F;

constexpr std::uint16_t ARM = 1;
constexpr std::uint16_t HAND = 2;
constexpr std::uint16_t TARGET = 3;

/** A scene's nodes as they play, with their springs. **/
class Played final {
 public:
    explicit Played(const Scene& scene) {
        skeleton_ = v3d::interchange::constraint::skeletonOf(scene.nodes, scene.constraints.joints).value_or(v3d::interchange::constraint::Skeleton{}).joints;
        skeleton_.constraints = scene.constraints.solvers;
        clip_.channels = v3d::interchange::constraint::jointChannels(scene.channels, scene.constraints.joints, { 0, ARM, HAND, TARGET });
        clip_.constraints = scene.constraintKeys;
    }

    const v3d::animation::Solved& step(float time) {
        v3d::animation::Pose pose = v3d::animation::rest(skeleton_);
        v3d::animation::sample(clip_, time, &pose);
        v3d::animation::step(skeleton_, pose, { .seconds = 0.1F }, &springs_, &solved_);
        return solved_;
    }

 private:
    v3d::animation::Skeleton skeleton_;
    v3d::animation::Clip clip_;
    v3d::animation::Springs springs_;
    v3d::animation::Solved solved_;
};

/** One number of the scene's constraint, keyed from one value to another. **/
solvers::Keys::Number keyed(std::size_t number, float from, float to) {
    return { .constraint = 0, .index = static_cast<std::uint16_t>(number), .times = { 0.0F, 1.0F }, .values = { from, to } };
}

/** An arm of two joints beside a target that moves, each joint a node, with one constraint. **/
Scene limb(const Solver& held, std::vector<solvers::Keys::Number> keys = {}) {
    const auto node = [](const std::string& name, std::optional<std::size_t> parent, const glm::vec3& position, float turn) {
        Node made;
        made.name = name;
        made.parent = parent;
        made.placement.position = position;
        made.placement.rotation = glm::angleAxis(turn, glm::vec3(0.0F, 0.0F, 1.0F));
        return made;
    };
    Scene scene;
    scene.nodes = { node("root", std::nullopt, { 0.1F, 0.2F, 0.0F }, 0.3F), node("arm", 0, { 0.5F, 0.0F, 0.0F }, 0.0F), node("hand", ARM, { 0.0F, 0.4F, 0.0F }, 0.4F),
        node("target", 0, { 0.9F, 0.3F, 0.1F }, 0.0F) };
    Channel moving;
    moving.node = TARGET;
    moving.path = Channel::Path::Translation;
    moving.times = { 0.0F, 1.0F };
    moving.values = { glm::vec4(0.9F, 0.3F, 0.1F, 0.0F), glm::vec4(0.4F, 0.6F, 0.3F, 0.0F) };
    scene.channels = { moving };
    scene.constraints = { .joints = { 0, ARM, HAND, TARGET }, .solvers = { held } };
    scene.constraintKeys.numbers = std::move(keys);
    return scene;
}

/** Check that a scaled scene plays as the scene does, a hundred times as large. **/
void scalesWhole(const Scene& scene) {
    Scene large = scene;
    v3d::interchange::rescale(&large, FACTOR);
    Scene unposed = scene;
    unposed.constraints.solvers.clear();
    Played plain(scene);
    Played scaled(large);
    Played free(unposed);
    bool moved = false;
    for (int step = 0; step <= 10; step++) {
        const float time = static_cast<float>(step) / 10.0F;
        const v3d::animation::Solved& before = plain.step(time);
        const v3d::animation::Solved& after = scaled.step(time);
        const v3d::animation::Solved& from = free.step(time);
        for (std::size_t joint = 0; joint < scene.nodes.size(); joint++) {
            for (glm::length_t column = 0; column < 4; column++) {
                const float by = column < 3 ? 1.0F : FACTOR;
                const float apart = glm::distance(glm::vec3(after.world(joint)[column]) / by, glm::vec3(before.world(joint)[column]));
                BOOST_TEST(apart < CLOSE, scene.nodes[joint].name << "'s column " << column << " is " << apart << " away at " << time);
                moved = moved || glm::distance(from.world(joint)[column], before.world(joint)[column]) > 0.01F;
            }
        }
    }
    BOOST_TEST(moved, "the constraint moves nothing, so the case shows nothing");
}

BOOST_AUTO_TEST_SUITE(rescale_constraint_test)

/** A chain reaches as far along its scaled joints, and the direction of a side is kept. **/
BOOST_AUTO_TEST_CASE(a_scenes_chain_still_reaches) {
    using solvers::ChainIk;
    using solvers::Ik;
    scalesWhole(limb(boost::make_shared<const Ik>(Ik::Settings{ .first = ARM, .second = HAND, .target = TARGET, .tip = { 0.0F, 0.3F, 0.0F }, .softness = 0.2F })));
    scalesWhole(limb(boost::make_shared<const Ik>(Ik::Settings{ .first = HAND, .target = TARGET, .tip = { 0.0F, 0.3F, 0.0F }, .stretch = true })));
    scalesWhole(limb(boost::make_shared<const ChainIk>(ChainIk::Settings{ .joints = { ARM, HAND }, .target = TARGET, .tip = { 0.0F, 0.3F, 0.0F } })));

    Scene aimed = limb(boost::make_shared<const Ik>(Ik::Settings{ .first = HAND, .target = TARGET, .side = glm::vec3(0.0F, 0.0F, 1.0F) }));
    v3d::interchange::rescale(&aimed, FACTOR);
    BOOST_CHECK(dynamic_cast<const Ik&>(*aimed.constraints.solvers[0]).settings().side == glm::vec3(0.0F, 0.0F, 1.0F));
}

/** The rest a follower adds from is scaled, and so are its offset and the keys of it. **/
BOOST_AUTO_TEST_CASE(a_scenes_follower_keeps_its_offset) {
    using solvers::Transform;
    for (const bool add : { false, true }) {
        // the rest is the target's place in the scene, which is the root's times its own
        const glm::quat turned = glm::angleAxis(0.3F, glm::vec3(0.0F, 0.0F, 1.0F));
        const Transform::Settings settings{ .joints = { HAND }, .target = TARGET,
            .rest = { .translation = glm::vec3(0.1F, 0.2F, 0.0F) + (turned * glm::vec3(0.9F, 0.3F, 0.1F)), .rotation = turned },
            .offset = { .translation = { 0.2F, 0.1F, 0.3F } }, .add = add };
        scalesWhole(limb(boost::make_shared<const Transform>(settings), { keyed(Transform::OFFSET_TRANSLATION + 1, 0.1F, 0.5F), keyed(Transform::ROTATION, 1.0F, 0.5F) }));
    }
}

/** Only the range of a property that is a length is scaled. **/
BOOST_AUTO_TEST_CASE(a_scenes_mapping_scales_the_ranges_that_are_lengths) {
    using solvers::Mapping;
    using Property = Mapping::Property;
    const auto mapped = [](Property from, Property to) {
        return limb(boost::make_shared<const Mapping>(Mapping::Settings{ .source = TARGET, .from = from, .joint = HAND, .to = to, .inputStart = 0.2F, .inputEnd = 0.8F,
                        .outputStart = 0.1F, .outputEnd = 0.9F }), { keyed(Mapping::INPUT_END, 0.8F, 1.2F), keyed(Mapping::OUTPUT_START, 0.1F, 0.3F) });
    };
    scalesWhole(mapped(Property::TranslationX, Property::RotationZ));
    scalesWhole(mapped(Property::TranslationY, Property::TranslationX));
    scalesWhole(mapped(Property::ScaleX, Property::TranslationZ));
}

/** A distance along a path is a length or a share of the path. **/
BOOST_AUTO_TEST_CASE(a_scenes_path_scales_the_distances_that_are_lengths) {
    using solvers::Layout;
    using solvers::Path;
    for (const Layout::Measure measure : { Layout::Measure::Length, Layout::Measure::Fraction }) {
        const v3d::curve::Curve curve{ .shape = v3d::curve::Poly{ .points = { glm::vec3(0.0F), { 0.5F, 0.2F, 0.0F }, { 0.9F, 0.9F, 0.1F } } } };
        const Path::Settings settings{ .joints = { ARM, HAND }, .target = TARGET, .curve = curve, .layout = { .position = measure, .spacing = measure }, .position = 0.1F,
            .spacing = 0.2F };
        scalesWhole(limb(boost::make_shared<const Path>(settings), { keyed(Path::POSITION, 0.1F, 0.4F), keyed(Path::SPACING, 0.2F, 0.3F) }));
    }
}

/** A spring is blown and falls as far in the scaled scene's own unit. **/
BOOST_AUTO_TEST_CASE(a_scenes_spring_swings_as_far) {
    using solvers::Physics;
    scalesWhole(limb(boost::make_shared<const Physics>(Physics::Settings{ .joint = TARGET, .tip = { 0.0F, 0.2F, 0.0F },
                         .tuning = { .strength = 40.0F, .damping = 2.0F, .wind = 1.0F, .gravity = 3.0F, .limit = 0.3F }, .translation = glm::vec3(1.0F), .scale = 0.5F }),
        { keyed(Physics::GRAVITY, 3.0F, 5.0F) }));
}

/** The keys of a slider's own clip are scaled with the scene's. **/
BOOST_AUTO_TEST_CASE(a_sliders_clip_is_scaled) {
    using solvers::Slider;
    const boost::shared_ptr<v3d::animation::Clip> clip = boost::make_shared<v3d::animation::Clip>();
    clip->duration = 1.0F;
    clip->channels = { { .joint = HAND, .path = v3d::animation::Channel::Path::Translation, .times = { 0.0F, 1.0F },
        .values = { glm::vec4(0.0F), glm::vec4(0.5F, 1.0F, 0.0F, 0.0F) } } };
    scalesWhole(limb(boost::make_shared<const Slider>(Slider::Settings{ .clip = clip, .source = Slider::Source{ .joint = TARGET }, .inputStart = 0.4F, .inputEnd = 0.9F }),
        { keyed(Slider::INPUT_END, 0.9F, 1.1F) }));
}

/** The keys a clip has of a constraint are scaled as the timeline's are. **/
BOOST_AUTO_TEST_CASE(a_clips_keys_of_a_constraint_are_scaled) {
    using solvers::Transform;
    Scene scene = limb(boost::make_shared<const Transform>(Transform::Settings{ .joints = { HAND }, .target = TARGET }));
    scene.clips = { { .name = "walk", .constraintKeys = { .numbers = { keyed(Transform::OFFSET_TRANSLATION, 1.0F, 2.0F), keyed(0, 0.0F, 1.0F) } } } };

    v3d::interchange::rescale(&scene, FACTOR);

    BOOST_TEST(scene.clips[0].constraintKeys.numbers[0].values == std::vector<float>({ 100.0F, 200.0F }), boost::test_tools::per_element());
    BOOST_TEST(scene.clips[0].constraintKeys.numbers[1].values == std::vector<float>({ 0.0F, 1.0F }), boost::test_tools::per_element());
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
