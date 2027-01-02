/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Channel.h>
#include <api/animation/Clip.h>
#include <api/animation/constraint/ChainIk.h>
#include <api/animation/constraint/Constraint.h>
#include <api/animation/constraint/Ik.h>
#include <api/animation/constraint/Keys.h>
#include <api/animation/constraint/Layout.h>
#include <api/animation/constraint/Mapping.h>
#include <api/animation/constraint/Path.h>
#include <api/animation/constraint/Physics.h>
#include <api/animation/constraint/Slider.h>
#include <api/animation/constraint/Solver.h>
#include <api/animation/constraint/Space.h>
#include <api/animation/constraint/Subject.h>
#include <api/animation/constraint/Transform.h>
#include <api/animation/constraint/Values.h>
#include <api/animation/Pose.h>
#include <api/animation/Skeleton.h>
#include <api/animation/Solved.h>
#include <api/animation/Springs.h>
#include <api/asset/Manager.h>
#include <api/asset/media/kind/Model.h>
#include <api/asset/media/Loaders.h>
#include <api/curve/Bezier.h>
#include <api/curve/Curve.h>
#include <api/curve/Nurbs.h>
#include <api/interchange/Channel.h>
#include <api/interchange/clip/Clip.h>
#include <api/interchange/constraint/Channels.h>
#include <api/interchange/constraint/Skeleton.h>
#include <api/interchange/gltf/Gltf.h>
#include <api/interchange/Imported.h>
#include <api/interchange/Node.h>
#include <api/interchange/Scene.h>
#include <api/interchange/skin/Skin.h>
#include <api/interchange/tests/Shapes.h>
#include <api/interchange/tests/Skins.h>
#include <api/log/Logger.h>
#include <api/model/Model.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <ios>
#include <iterator>
#include <numeric>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/json.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/mat4x4.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace {

namespace json = boost::json;
namespace solvers = v3d::animation::constraint;
using v3d::animation::Skeleton;
using v3d::interchange::Channel;
using v3d::interchange::Imported;
using v3d::interchange::Node;
using v3d::interchange::Scene;
using v3d::interchange::clip::Clip;
using v3d::interchange::test::frameTimes;
using v3d::interchange::test::nodeCalled;
using v3d::interchange::test::standing;

// the nodes of creature(), parents first
constexpr std::size_t RIG = 0;
constexpr std::size_t HIP = 1;
constexpr std::size_t THIGH = 2;
constexpr std::size_t SHIN = 3;
constexpr std::size_t TAIL = 4;
constexpr std::size_t TIP = 5;
constexpr std::size_t EAR = 6;
constexpr std::size_t JAW = 7;
constexpr std::size_t FOOT = 8;
constexpr std::size_t KNEE = 9;
constexpr std::size_t RAIL = 10;
constexpr std::size_t BODY = 11;

// the constraints of creature(), in their order
constexpr std::uint16_t LEG = 0;
constexpr std::uint16_t HELD = 3;
constexpr std::uint16_t NOD = 4;
constexpr std::uint16_t SWAY = 6;

// how far a joint of a game's figure may be from where the scene has it, in metres, and how far a
// number may be from the one that was written
constexpr float NEAR = 0.0002F;
constexpr float EXACT = 0.00001F;

/** A constraint that was read, and the one that was written. **/
struct Pair final {
    const solvers::Solver& found;
    const solvers::Solver& wanted;
};

/** A skeleton as a clip plays it, a frame after another, with its springs. **/
class Played final {
 public:
    Played(const Skeleton& skeleton, const v3d::animation::Clip& clip) :
        skeleton_(skeleton),
        clip_(clip) {
    }

    const v3d::animation::Solved& step(float time) {
        v3d::animation::Pose pose = v3d::animation::rest(skeleton_);
        v3d::animation::sample(clip_, time, &pose);
        v3d::animation::step(skeleton_, pose, { .seconds = 1.0F / 24.0F }, &springs_, &solved_);
        return solved_;
    }

 private:
    const Skeleton& skeleton_;
    const v3d::animation::Clip& clip_;
    v3d::animation::Springs springs_;
    v3d::animation::Solved solved_;
};

/** A constraint of a kind that only a game knows. **/
class Own final : public solvers::Solver {
 public:
    Own() : Solver({ .name = "own", .writes = { 0 } }) {
    }

    void solve(const solvers::Values& /*values*/, const solvers::Subject& /*subject*/, v3d::animation::Solved* /*pose*/) const override {
    }
};

Imported readFile(const std::string& path) {
    const v3d::interchange::Read read = v3d::interchange::gltf::read(path, V3D_MATERIALX_LIBRARIES);
    BOOST_REQUIRE_MESSAGE(read, (read ? std::string() : read.error().describe()));
    return *read;
}

std::vector<std::string> writeFile(const Scene& scene, const std::string& path) {
    boost::filesystem::create_directories("written");
    const auto written = v3d::interchange::gltf::write(scene, path);
    BOOST_REQUIRE_MESSAGE(written, (written ? std::string() : written.error().describe()));
    return *written;
}

std::string bytesOf(const std::string& path) {
    std::ifstream stream(path, std::ios::binary);
    return { std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>() };
}

json::object documentOf(const std::string& path) {
    return json::parse(bytesOf(path)).as_object();
}

/** Write a document that a case changed, for the reader or for a game. **/
void saveAs(const json::object& document, const std::string& path) {
    std::ofstream stream(path, std::ios::binary);
    stream << json::serialize(document);
}

/** The model a game loads from a file, and the clips that play it. **/
boost::shared_ptr<v3d::asset::media::kind::Model> gameOf(const std::string& directory, const std::string& name) {
    const boost::shared_ptr<v3d::log::Logger> logger = boost::make_shared<v3d::log::Logger>();
    v3d::asset::Manager manager(directory, logger);
    v3d::asset::media::registerLoaders(manager, logger);
    const auto loaded = manager.load<v3d::asset::media::kind::Model>(name);
    BOOST_REQUIRE_MESSAGE(loaded.has_value(), (loaded.has_value() ? std::string() : loaded.error().reason));
    return *loaded;
}

glm::quat turned(float degrees, const glm::vec3& axis) {
    return glm::angleAxis(glm::radians(degrees), axis);
}

Node placed(const std::string& name, std::optional<std::size_t> parent, const glm::vec3& position, const glm::quat& rotation = glm::identity<glm::quat>()) {
    Node made;
    made.name = name;
    made.parent = parent;
    made.placement.position = position;
    made.placement.rotation = rotation;
    return made;
}

/** Keys over a second. **/
Channel keysFor(std::size_t node, Channel::Path path, const std::vector<glm::vec4>& values) {
    Channel channel;
    channel.node = node;
    channel.path = path;
    channel.times = { 0.0F, 0.5F, 1.0F };
    channel.values = values;
    return channel;
}

glm::vec4 numbersOf(const glm::quat& turn) {
    return { turn.x, turn.y, turn.z, turn.w };
}

/** The skeleton that every node of a scene is a joint of, each by its own index. **/
Skeleton wholeSkeleton(const Scene& scene) {
    std::vector<std::size_t> nodes(scene.nodes.size());
    std::iota(nodes.begin(), nodes.end(), std::size_t{ 0 });
    const auto made = v3d::interchange::constraint::skeletonOf(scene.nodes, nodes);
    BOOST_REQUIRE(made.has_value());
    return made.value_or(v3d::interchange::constraint::Skeleton{}).joints;
}

/** Keys of each kind for the constraints of creature(), which a clip plays. **/
solvers::Keys everyKey() {
    using Interpolation = v3d::animation::Channel::Interpolation;
    solvers::Keys keys;
    keys.numbers = { { .constraint = LEG, .index = 0, .times = { 0.0F, 0.5F, 1.0F }, .values = { 0.0F, 1.0F, 0.5F } },
        { .constraint = LEG, .index = solvers::Ik::SOFTNESS, .interpolation = Interpolation::Step, .times = { 0.0F, 1.0F }, .values = { 0.0F, 0.25F } } };
    for (std::uint16_t axis = 0; axis < 3; axis++) {
        const float to = 0.1F * static_cast<float>(axis + 1);
        keys.numbers.push_back({ .constraint = HELD, .index = static_cast<std::uint16_t>(solvers::Transform::OFFSET_TRANSLATION + axis),
            .interpolation = Interpolation::CubicSpline, .times = { 0.0F, 1.0F }, .values = { 0.0F, 0.0F, to, to, to, 0.0F } });
    }
    keys.switches = { { .constraint = NOD, .index = solvers::Mapping::ADD, .times = { 0.0F, 0.5F }, .values = { true, false } } };
    keys.resets = { { .time = 0.25F }, { .constraint = SWAY, .time = 0.75F } };
    return keys;
}

/**
 * A skinned figure whose nodes hold one of each kind of constraint. What they follow, Foot, Knee
 * and Rail, are beside the skin's joints and in no skin. The timeline and the clip Walk move them,
 * and the node above the whole figure. The clip Breathe is the one a slider plays.
 *
 * @param joints the node of each joint the constraints number
 **/
Scene creature(const std::vector<std::size_t>& joints) {
    const glm::vec3 across(1.0F, 0.0F, 0.0F);
    const glm::vec3 up(0.0F, 1.0F, 0.0F);
    Scene scene;
    scene.timeline = { .rate = 24.0F, .start = 0.0F, .end = 1.0F };
    scene.nodes = { placed("Rig", std::nullopt, { 0.0F, 0.0F, 1.0F }, turned(30.0F, up)), placed("Hip", RIG, { 0.0F, 2.0F, 0.0F }),
        placed("Thigh", HIP, { 0.2F, 0.0F, 0.0F }, turned(-20.0F, across)), placed("Shin", THIGH, { 0.0F, -1.0F, 0.0F }, turned(40.0F, across)),
        placed("Tail", HIP, { 0.0F, 0.1F, -0.3F }, turned(10.0F, across)), placed("Tip", TAIL, { 0.0F, 0.0F, -0.5F }, turned(-25.0F, across)),
        placed("Ear", HIP, { 0.0F, 0.5F, 0.2F }, turned(15.0F, across)), placed("Jaw", HIP, { 0.0F, 0.4F, 0.3F }, turned(5.0F, up)),
        placed("Foot", RIG, { 0.3F, 0.4F, 0.1F }, turned(10.0F, across)), placed("Knee", RIG, { 0.2F, 1.0F, 2.0F }), placed("Rail", RIG, { 0.0F, 2.0F, -0.9F }),
        placed("Body", RIG, glm::vec3(0.0F)) };
    scene.nodes[RIG].placement.scale = glm::vec3(0.5F);
    scene.meshes = { v3d::interchange::test::blended("BodyMesh") };
    scene.meshes[0].targets.clear();
    for (std::size_t point = 0; point < scene.meshes[0].points.size(); point++) {
        scene.meshes[0].influences.push_back({ { .joint = static_cast<std::uint32_t>(point), .weight = 1.0F } });
    }
    const Skeleton skeleton = wholeSkeleton(scene);
    v3d::animation::Solved rest;
    rest.start(skeleton, v3d::animation::rest(skeleton));
    v3d::interchange::skin::Skin skin{ .name = "BodySkin" };
    for (const std::size_t joint : { HIP, THIGH, SHIN, TAIL, TIP, EAR, JAW }) {
        skin.joints.push_back({ .node = joint, .inverseBind = glm::inverse(rest.world(joint)) });
    }
    scene.skins = { skin };
    scene.nodes[BODY].mesh = 0;
    scene.nodes[BODY].skin = 0;

    const glm::vec4 lifted(0.3F, 0.7F, 0.5F, 0.0F);
    const glm::vec4 down(0.3F, 0.4F, 0.1F, 0.0F);
    scene.channels = { keysFor(FOOT, Channel::Path::Translation, { down, lifted, down }) };
    scene.clips = { { .name = "Breathe", .channels = { keysFor(JAW, Channel::Path::Rotation,
                                             { numbersOf(turned(0.0F, across)), numbersOf(turned(30.0F, across)), numbersOf(turned(10.0F, across)) }) } },
        { .name = "Walk", .channels = { keysFor(RIG, Channel::Path::Translation, { glm::vec4(0.0F), glm::vec4(0.0F, 0.0F, 1.0F, 0.0F), glm::vec4(0.0F, 0.0F, 3.0F, 0.0F) }),
                              keysFor(HIP, Channel::Path::Rotation,
                                  { numbersOf(turned(0.0F, up)), numbersOf(turned(25.0F, up)), numbersOf(turned(-25.0F, up)) }),
                              keysFor(FOOT, Channel::Path::Translation, { lifted, down, lifted }) },
            .constraintKeys = everyKey() } };
    scene.constraintKeys.numbers = { { .constraint = LEG, .index = 0, .times = { 0.0F, 1.0F }, .values = { 1.0F, 0.5F } } };

    const auto joint = [&joints](std::size_t node) { return static_cast<std::uint16_t>(std::ranges::find(joints, node) - joints.begin()); };
    const auto placeOf = [&rest](std::size_t node, solvers::Space space) { return solvers::Transform::placeOf(rest, static_cast<std::uint16_t>(node), space); };
    using solvers::Layout;
    using solvers::Mapping;
    using solvers::Space;
    v3d::curve::Bezier rail;
    rail.points = { { .position = { 0.0F, 0.0F, 0.2F }, .left = { 0.0F, 0.0F, 0.4F }, .right = { 0.0F, 0.2F, 0.0F } },
        { .position = { 0.1F, 0.3F, -0.6F }, .left = { 0.1F, 0.3F, -0.4F }, .right = { 0.1F, 0.3F, -0.9F } },
        { .position = { 0.3F, 0.0F, -1.4F }, .left = { 0.2F, 0.0F, -1.2F }, .right = { 0.4F, 0.0F, -1.6F } } };
    const boost::shared_ptr<v3d::animation::Clip> breath = boost::make_shared<v3d::animation::Clip>();
    breath->name = "Breathe";
    breath->duration = 1.0F;
    breath->channels = { { .joint = joint(JAW), .path = v3d::animation::Channel::Path::Rotation, .times = scene.clips[0].channels[0].times,
        .values = scene.clips[0].channels[0].values } };
    scene.constraints.joints = joints;
    scene.constraints.solvers = {
        boost::make_shared<const solvers::Ik>(solvers::Ik::Settings{ .name = "leg", .first = joint(THIGH), .second = joint(SHIN), .target = joint(FOOT), .pole = joint(KNEE),
            .tip = { 0.0F, -1.0F, 0.0F }, .weight = 0.9F, .softness = 0.1F, .bend = false }),
        boost::make_shared<const solvers::Ik>(solvers::Ik::Settings{ .name = "listen", .first = joint(EAR), .target = joint(FOOT), .pole = joint(KNEE),
            .side = glm::vec3(0.0F, 0.0F, 2.0F), .tip = { 0.0F, 0.3F, 0.0F }, .weight = 0.5F, .compress = true, .stretch = true, .uniform = true }),
        boost::make_shared<const solvers::ChainIk>(solvers::ChainIk::Settings{ .name = "tail", .joints = { joint(TAIL), joint(TIP) }, .target = joint(RAIL),
            .pole = joint(KNEE), .tip = { 0.0F, 0.0F, -0.4F }, .softness = 0.2F }),
        boost::make_shared<const solvers::Transform>(solvers::Transform::Settings{ .name = "held", .joints = { joint(JAW) }, .target = joint(FOOT), .from = Space::Local,
            .to = Space::Local, .rest = placeOf(FOOT, Space::Local), .translation = { 0.5F, 0.25F, 1.0F }, .rotation = 0.75F, .scale = { 0.0F, 1.0F, 0.5F },
            .offset = { .translation = { 0.1F, 0.0F, 0.2F }, .rotation = turned(20.0F, up), .scale = { 1.0F, 1.5F, 1.0F } }, .add = true }),
        boost::make_shared<const Mapping>(Mapping::Settings{ .name = "nod", .source = joint(HIP), .from = Mapping::Property::RotationY, .sourceSpace = Space::World,
            .sourceRest = placeOf(HIP, Space::World).rotation, .joint = joint(JAW), .to = Mapping::Property::RotationX, .jointSpace = Space::Local,
            .jointRest = placeOf(JAW, Space::Local).rotation, .inputStart = -1.0F, .outputStart = 0.25F, .outputEnd = 0.5F, .clamp = false }),
        boost::make_shared<const solvers::Path>(solvers::Path::Settings{ .name = "rail", .joints = { joint(TAIL), joint(TIP) }, .target = joint(RAIL),
            .curve = { .shape = rail }, .layout = { .position = Layout::Measure::Length, .spacing = Layout::Measure::Fraction, .turn = Layout::Turn::Chain },
            .axis = { 0.0F, 0.0F, -1.0F }, .weight = 0.5F, .position = 0.1F, .spacing = 0.05F, .translation = { 1.0F, 0.5F, 1.0F }, .rotation = 0.75F }),
        boost::make_shared<const solvers::Physics>(solvers::Physics::Settings{ .name = "sway", .joint = joint(EAR), .tip = { 0.0F, 0.3F, 0.0F }, .weight = 0.75F,
            .tuning = { .inertia = 0.5F, .strength = 50.0F, .damping = 3.0F, .mass = 2.0F, .wind = 1.0F, .gravity = 4.0F, .limit = 90.0F },
            .translation = { 0.0F, 0.5F, 1.0F }, .rotation = 0.5F, .scale = 0.25F }),
        boost::make_shared<const solvers::Slider>(solvers::Slider::Settings{ .name = "breathe", .clip = breath,
            .source = solvers::Slider::Source{ .joint = joint(FOOT), .property = Mapping::Property::TranslationY, .space = Space::Local }, .reference = 0.25F, .weight = 0.5F,
            .inputStart = 0.4F, .inputEnd = 0.7F, .timeStart = 0.1F, .timeEnd = 0.9F, .add = true }),
    };
    return scene;
}

/** The joints of creature()'s constraints in an order of their own, without the node above all. **/
std::vector<std::size_t> mixed() {
    return { FOOT, KNEE, RAIL, SHIN, THIGH, TAIL, TIP, JAW, EAR, HIP };
}

/** Every node as the joint of its index, so that a scene's constraints pose wholeSkeleton(). **/
std::vector<std::size_t> everyNode() {
    std::vector<std::size_t> nodes(BODY + 1);
    std::iota(nodes.begin(), nodes.end(), std::size_t{ 0 });
    return nodes;
}

/** A scene whose constraints are those some changes make of creature()'s. **/
Scene with(std::vector<boost::shared_ptr<const solvers::Solver>> held) {
    Scene scene = creature(mixed());
    scene.constraints.solvers = std::move(held);
    scene.constraintKeys = {};
    scene.clips.clear();
    return scene;
}

/** The leg of creature() alone, which reaches the whole way to its target. **/
Scene walker() {
    return with({ boost::make_shared<const solvers::Ik>(solvers::Ik::Settings{ .name = "leg", .first = 4, .second = 3, .target = 0, .pole = 1, .tip = { 0.0F, -1.0F, 0.0F } }) });
}

/** The names of the nodes some joints of a scene's constraints are. **/
std::vector<std::string> named(const Scene& scene, const std::vector<std::uint16_t>& joints) {
    std::vector<std::string> names;
    names.reserve(joints.size());
    for (const std::uint16_t joint : joints) {
        names.push_back(scene.nodes[scene.constraints.joints.at(joint)].name);
    }
    return names;
}

void checkClose(const glm::vec3& found, const glm::vec3& wanted) {
    BOOST_CHECK_SMALL(glm::distance(found, wanted), EXACT);
}

void checkClose(const glm::quat& found, const glm::quat& wanted) {
    BOOST_CHECK_SMALL(1.0F - std::abs(glm::dot(found, wanted)), EXACT);
}

/** What one kind of constraint holds that its numbers, its switches and its joints do not show. **/
void checkSettings(const solvers::Ik::Settings& found, const solvers::Ik::Settings& wanted) {
    checkClose(found.tip, wanted.tip);
    BOOST_CHECK_EQUAL(found.second.has_value(), wanted.second.has_value());
    BOOST_CHECK_EQUAL(found.pole.has_value(), wanted.pole.has_value());
    BOOST_REQUIRE_EQUAL(found.side.has_value(), wanted.side.has_value());
    checkClose(found.side.value_or(glm::vec3(0.0F)), wanted.side.value_or(glm::vec3(0.0F)));
}

void checkSettings(const solvers::ChainIk::Settings& found, const solvers::ChainIk::Settings& wanted) {
    checkClose(found.tip, wanted.tip);
    BOOST_CHECK_EQUAL(found.pole.has_value(), wanted.pole.has_value());
}

void checkSettings(const solvers::Transform::Settings& found, const solvers::Transform::Settings& wanted) {
    BOOST_CHECK(found.from == wanted.from);
    BOOST_CHECK(found.to == wanted.to);
    checkClose(found.rest.translation, wanted.rest.translation);
    checkClose(found.rest.rotation, wanted.rest.rotation);
    checkClose(found.rest.scale, wanted.rest.scale);
}

void checkSettings(const solvers::Mapping::Settings& found, const solvers::Mapping::Settings& wanted) {
    BOOST_CHECK(found.from == wanted.from);
    BOOST_CHECK(found.to == wanted.to);
    BOOST_CHECK(found.sourceSpace == wanted.sourceSpace);
    BOOST_CHECK(found.jointSpace == wanted.jointSpace);
    checkClose(found.sourceRest, wanted.sourceRest);
    checkClose(found.jointRest, wanted.jointRest);
}

void checkSettings(const solvers::Path::Settings& found, const solvers::Path::Settings& wanted) {
    BOOST_CHECK(found.layout.position == wanted.layout.position);
    BOOST_CHECK(found.layout.spacing == wanted.layout.spacing);
    BOOST_CHECK(found.layout.turn == wanted.layout.turn);
    checkClose(found.axis, wanted.axis);
    BOOST_CHECK_EQUAL(found.curve.closed, wanted.curve.closed);
    const std::vector<glm::vec3> after = v3d::curve::evaluate(found.curve, 8);
    const std::vector<glm::vec3> before = v3d::curve::evaluate(wanted.curve, 8);
    BOOST_REQUIRE_EQUAL(after.size(), before.size());
    for (std::size_t point = 0; point < after.size(); point++) {
        checkClose(after[point], before[point]);
    }
}

void checkSettings(const solvers::Physics::Settings& found, const solvers::Physics::Settings& wanted) {
    checkClose(found.tip, wanted.tip);
}

void checkSettings(const solvers::Slider::Settings& found, const solvers::Slider::Settings& wanted) {
    BOOST_REQUIRE(found.clip && wanted.clip);
    BOOST_CHECK_EQUAL(found.clip->name, wanted.clip->name);
    BOOST_CHECK_EQUAL(found.clip->duration, wanted.clip->duration);
    BOOST_CHECK_EQUAL(found.reference, wanted.reference);
    BOOST_CHECK(found.timeEnd == wanted.timeEnd);
    BOOST_REQUIRE_EQUAL(found.source.has_value(), wanted.source.has_value());
    const solvers::Slider::Source after = found.source.value_or(solvers::Slider::Source{});
    const solvers::Slider::Source before = wanted.source.value_or(solvers::Slider::Source{});
    BOOST_CHECK(after.property == before.property);
    BOOST_CHECK(after.space == before.space);
}

/** Check a constraint's settings if it is of a kind, which both then are. **/
template <typename T>
bool checkKind(const Pair& pair) {
    const T* const before = dynamic_cast<const T*>(&pair.wanted);
    if (before == nullptr) {
        return false;
    }
    const T* const after = dynamic_cast<const T*>(&pair.found);
    BOOST_REQUIRE(after != nullptr);
    checkSettings(after->settings(), before->settings());
    return true;
}

/** Check that two scenes have the same constraints of nodes of the same names, in one order. **/
void checkConstraints(const Scene& found, const Scene& wanted) {
    BOOST_REQUIRE_EQUAL(found.constraints.solvers.size(), wanted.constraints.solvers.size());
    for (std::size_t index = 0; index < wanted.constraints.solvers.size(); index++) {
        const solvers::Constraint& after = found.constraints.solvers[index]->constraint();
        const solvers::Constraint& before = wanted.constraints.solvers[index]->constraint();
        BOOST_TEST_CONTEXT(before.name) {
            BOOST_CHECK_EQUAL(after.name, before.name);
            BOOST_TEST(named(found, after.reads) == named(wanted, before.reads), boost::test_tools::per_element());
            BOOST_TEST(named(found, after.writes) == named(wanted, before.writes), boost::test_tools::per_element());
            BOOST_TEST(after.switches == before.switches, boost::test_tools::per_element());
            BOOST_REQUIRE_EQUAL(after.numbers.size(), before.numbers.size());
            for (std::size_t number = 0; number < after.numbers.size(); number++) {
                BOOST_CHECK_SMALL(after.numbers[number] - before.numbers[number], EXACT);
            }
            const Pair pair{ .found = *found.constraints.solvers[index], .wanted = *wanted.constraints.solvers[index] };
            BOOST_CHECK(checkKind<solvers::Ik>(pair) || checkKind<solvers::ChainIk>(pair) || checkKind<solvers::Transform>(pair) ||
                checkKind<solvers::Mapping>(pair) || checkKind<solvers::Path>(pair) || checkKind<solvers::Physics>(pair) ||
                checkKind<solvers::Slider>(pair));
        }
    }
}

/** Check that two sets of keys have the same tracks, in whatever order, and the same resets. **/
void checkKeys(solvers::Keys found, solvers::Keys wanted) {
    const auto order = [](const auto& one, const auto& other) { return std::pair(one.constraint, one.index) < std::pair(other.constraint, other.index); };
    for (solvers::Keys* const keys : { &found, &wanted }) {
        std::ranges::sort(keys->numbers, order);
        std::ranges::sort(keys->switches, order);
    }
    BOOST_REQUIRE_EQUAL(found.numbers.size(), wanted.numbers.size());
    for (std::size_t track = 0; track < wanted.numbers.size(); track++) {
        const solvers::Keys::Number& after = found.numbers[track];
        const solvers::Keys::Number& before = wanted.numbers[track];
        BOOST_TEST_CONTEXT("number " << before.index << " of constraint " << before.constraint) {
            BOOST_CHECK_EQUAL(after.constraint, before.constraint);
            BOOST_CHECK_EQUAL(after.index, before.index);
            BOOST_CHECK(after.interpolation == before.interpolation);
            BOOST_TEST(after.times == before.times, boost::test_tools::per_element());
            BOOST_TEST(after.values == before.values, boost::test_tools::per_element());
        }
    }
    BOOST_REQUIRE_EQUAL(found.switches.size(), wanted.switches.size());
    for (std::size_t track = 0; track < wanted.switches.size(); track++) {
        BOOST_CHECK_EQUAL(found.switches[track].constraint, wanted.switches[track].constraint);
        BOOST_CHECK_EQUAL(found.switches[track].index, wanted.switches[track].index);
        BOOST_TEST(found.switches[track].times == wanted.switches[track].times, boost::test_tools::per_element());
        BOOST_TEST(found.switches[track].values == wanted.switches[track].values, boost::test_tools::per_element());
    }
    BOOST_REQUIRE_EQUAL(found.resets.size(), wanted.resets.size());
    for (std::size_t reset = 0; reset < wanted.resets.size(); reset++) {
        BOOST_CHECK_EQUAL(found.resets[reset].time, wanted.resets[reset].time);
        BOOST_CHECK(found.resets[reset].constraint == wanted.resets[reset].constraint);
    }
}

const v3d::animation::Clip& clipCalled(const v3d::model::Model& model, const std::string& name) {
    const auto found = std::ranges::find(model.clips(), name, &v3d::animation::Clip::name);
    BOOST_REQUIRE_MESSAGE(found != model.clips().end(), "the game has no clip called " << name);
    return *found;
}

/**
 * Check that a game poses each of its joints as another skeleton poses the one of the same name, as
 * a clip of each plays.
 **/
void checkPlayed(const Skeleton& game, const v3d::animation::Clip& clip, const Skeleton& wanted, const v3d::animation::Clip& expected) {
    Played played(game, clip);
    Played other(wanted, expected);
    for (const float time : frameTimes()) {
        const v3d::animation::Solved& after = played.step(time);
        const v3d::animation::Solved& before = other.step(time);
        for (std::size_t joint = 0; joint < game.joints.size(); joint++) {
            const auto found = std::ranges::find(wanted.joints, game.joints[joint].name, &Skeleton::Joint::name);
            BOOST_REQUIRE(found != wanted.joints.end());
            const glm::mat4& place = before.world(static_cast<std::size_t>(found - wanted.joints.begin()));
            for (glm::length_t column = 0; column < 4; column++) {
                const float apart = glm::length(after.world(joint)[column] - place[column]);
                BOOST_TEST(apart < NEAR, found->name << "'s column " << column << " at " << time << " is " << apart << " from the scene's");
            }
        }
    }
}

/** How many joints the one skin of a file has. **/
std::size_t jointsIn(const json::object& document) {
    return document.at("skins").as_array().at(0).at("joints").as_array().size();
}

json::object& firstConstraint(json::object& document) {
    return document["extensions"].as_object()["V3D_rig"].as_object()["constraints"].as_array()[0].as_object();
}

BOOST_AUTO_TEST_SUITE(constraint_test)

/**
 * A constraint of each kind is written and read with its settings, in its order, and with the keys
 * that the timeline and a clip have of it.
 **/
BOOST_AUTO_TEST_CASE(gltf_each_kind_of_constraint_is_read_as_it_was_written_test) {
    const Scene scene = creature(mixed());
    BOOST_TEST(writeFile(scene, "written/constraints.glb") == std::vector<std::string>(), boost::test_tools::per_element());

    const Imported read = readFile("written/constraints.glb");

    BOOST_TEST(read.notes == std::vector<std::string>(), boost::test_tools::per_element());
    checkConstraints(read.scene, scene);
    checkKeys(read.scene.constraintKeys, scene.constraintKeys);
    BOOST_CHECK(read.scene.channels == scene.channels);
    BOOST_REQUIRE_EQUAL(read.scene.clips.size(), 2U);
    for (std::size_t clip = 0; clip < 2; clip++) {
        BOOST_CHECK_EQUAL(read.scene.clips[clip].name, scene.clips[clip].name);
        BOOST_CHECK(read.scene.clips[clip].channels == scene.clips[clip].channels);
        checkKeys(read.scene.clips[clip].constraintKeys, scene.clips[clip].constraintKeys);
    }

    // what is read is written as the same file again
    BOOST_CHECK(writeFile(read.scene, "written/constraints_again.glb").empty());
    checkConstraints(readFile("written/constraints_again.glb").scene, scene);
}

/**
 * The model a game loads has each joint where the scene's constraints put it, as the timeline and a
 * clip play, springs included.
 **/
BOOST_AUTO_TEST_CASE(gltf_a_game_solves_a_scenes_constraints_test) {
    BOOST_CHECK(writeFile(creature(mixed()), "written/constraints_game.glb").empty());
    const auto asset = gameOf("written", "constraints_game.glb");
    BOOST_CHECK(asset->notes().empty());
    const v3d::model::Model& model = *asset->model();
    // the joints of the skin, what the constraints follow and the keyed node above them
    BOOST_CHECK_EQUAL(model.skeleton().joints.size(), 11U);

    const Scene scene = creature(everyNode());
    Skeleton skeleton = wholeSkeleton(scene);
    skeleton.constraints = scene.constraints.solvers;
    const std::set<std::size_t> every(scene.constraints.joints.begin(), scene.constraints.joints.end());
    std::vector<Clip> clips = scene.clips;
    clips.push_back({ .channels = scene.channels, .constraintKeys = scene.constraintKeys });
    for (const Clip& clip : clips) {
        BOOST_TEST_CONTEXT("the clip " << clip.name) {
            v3d::animation::Clip wanted;
            wanted.channels = v3d::interchange::constraint::jointChannels(clip.channels, scene.constraints.joints, every);
            wanted.constraints = clip.constraintKeys;
            checkPlayed(model.skeleton(), clipCalled(model, clip.name), skeleton, wanted);
        }
    }
}

/**
 * A leg held by IK reaches its target in a game, to a millimetre, at each frame. The target is a
 * node no skin names.
 **/
BOOST_AUTO_TEST_CASE(gltf_a_game_holds_a_leg_on_its_target_test) {
    constexpr float MILLIMETRE = 0.001F;
    const Scene scene = walker();
    BOOST_CHECK(writeFile(scene, "written/constraints_leg.glb").empty());

    const auto asset = gameOf("written", "constraints_leg.glb");
    const Skeleton& skeleton = asset->model()->skeleton();
    BOOST_REQUIRE_EQUAL(skeleton.constraints.size(), 1U);
    const auto shin = std::ranges::find(skeleton.joints, "Shin", &Skeleton::Joint::name);
    BOOST_REQUIRE(shin != skeleton.joints.end());
    Played played(skeleton, clipCalled(*asset->model(), ""));
    for (const float time : frameTimes()) {
        const glm::mat4& placed = played.step(time).world(static_cast<std::size_t>(shin - skeleton.joints.begin()));
        const glm::vec3 foot(placed * glm::vec4(0.0F, -1.0F, 0.0F, 1.0F));
        BOOST_TEST(glm::distance(foot, glm::vec3(standing(FOOT, scene, time)[3])) < MILLIMETRE);
    }
}

/**
 * A target that is in no skin is a joint of the file's, which no point follows. It is a node with
 * its keys once read, and the skin is as it was.
 **/
BOOST_AUTO_TEST_CASE(gltf_a_target_in_no_skin_is_added_to_it_test) {
    const Scene scene = walker();
    BOOST_CHECK(writeFile(scene, "written/constraints_target.gltf").empty());

    const Scene read = readFile("written/constraints_target.gltf").scene;
    BOOST_CHECK_EQUAL(nodeCalled(read, "Foot"), FOOT);
    BOOST_CHECK_EQUAL(read.nodes.size(), scene.nodes.size());
    BOOST_CHECK(read.channels == scene.channels);
    BOOST_REQUIRE_EQUAL(read.skins.size(), 1U);
    BOOST_REQUIRE_EQUAL(read.skins[0].joints.size(), scene.skins[0].joints.size());
    for (std::size_t joint = 0; joint < scene.skins[0].joints.size(); joint++) {
        BOOST_CHECK_EQUAL(read.skins[0].joints[joint].node, scene.skins[0].joints[joint].node);
    }

    // another tool's file keeps the joints, so what it says of them is read
    json::object document = documentOf("written/constraints_target.gltf");
    BOOST_CHECK_EQUAL(jointsIn(document), scene.skins[0].joints.size() + 2);
    document["asset"].as_object()["generator"] = "another tool";
    saveAs(document, "written/constraints_target_kept.gltf");
    const Scene kept = readFile("written/constraints_target_kept.gltf").scene;
    BOOST_REQUIRE_EQUAL(kept.skins.size(), 1U);
    BOOST_CHECK_EQUAL(kept.skins[0].joints.size(), scene.skins[0].joints.size() + 2);
    for (const auto& influences : kept.meshes.at(0).influences) {
        BOOST_CHECK(std::ranges::all_of(influences, [&scene](const auto& influence) { return influence.joint < scene.skins[0].joints.size(); }));
    }
}

/**
 * A constraint that a reader would refuse is left out with a note, and the file is the one it would
 * be without it.
 **/
BOOST_AUTO_TEST_CASE(gltf_a_constraint_a_reader_refuses_is_left_out_test) {
    using solvers::Ik;
    using solvers::Path;
    v3d::curve::Nurbs nurbs;
    nurbs.points = { glm::vec3(0.0F), glm::vec3(1.0F, 0.0F, 0.0F), glm::vec3(1.0F, 1.0F, 0.0F), glm::vec3(2.0F, 1.0F, 0.0F) };
    Scene scene = with({ boost::make_shared<const Ik>(Ik::Settings{ .name = "loop", .first = 4, .target = 3 }),
        boost::make_shared<const Ik>(Ik::Settings{ .name = "backwards", .first = 3, .second = 4, .target = 0 }),
        boost::make_shared<const Ik>(Ik::Settings{ .name = "lost", .first = 4, .target = 40 }),
        boost::make_shared<const solvers::ChainIk>(solvers::ChainIk::Settings{ .name = "unlinked", .joints = { 4, 5 }, .target = 0 }),
        boost::make_shared<const Path>(Path::Settings{ .name = "nurbs", .joints = { 5 }, .target = 2, .curve = { .shape = nurbs } }),
        boost::make_shared<const solvers::Slider>(solvers::Slider::Settings{ .name = "still" }), boost::make_shared<const Own>() });

    const std::vector<std::string> notes = writeFile(scene, "written/constraints_refused.glb");

    const std::vector<std::string> expected{ "the constraint loop at index 0 is left out, since its target moves with a joint it poses",
        "the constraint backwards at index 1 is left out, since its second joint does not stand below its first",
        "the constraint lost at index 2 is left out, since it names a joint the scene does not hold",
        "the constraint unlinked at index 3 is left out, since it lists a joint that does not stand below the one before it",
        "the constraint nurbs at index 4 is left out, since V3D_rig holds no curve of its kind",
        "the constraint still at index 5 is left out, since it slides through no clip",
        "the constraint own at index 6 is left out, since it is of a kind V3D_rig has no name for" };
    BOOST_TEST(notes == expected, boost::test_tools::per_element());
    scene.constraints = {};
    BOOST_CHECK(writeFile(scene, "written/constraints_without.glb").empty());
    BOOST_CHECK(bytesOf("written/constraints_refused.glb") == bytesOf("written/constraints_without.glb"));
}

/** A scene that wears no skin has nothing a game would pose, so its constraints are left out. **/
BOOST_AUTO_TEST_CASE(gltf_constraints_with_no_skin_are_left_out_test) {
    Scene scene = walker();
    scene.nodes[BODY].skin.reset();
    scene.meshes[0].influences.clear();
    scene.skins.clear();

    const std::vector<std::string> notes = writeFile(scene, "written/constraints_unskinned.glb");

    const std::vector<std::string> expected{ "the constraint leg at index 0 is left out, since no node of the scene wears a skin that is written, and a file holds them with one" };
    BOOST_TEST(notes == expected, boost::test_tools::per_element());
    BOOST_CHECK(readFile("written/constraints_unskinned.glb").scene.constraints.solvers.empty());
}

/**
 * A file with no constraint names no rig extension, and its skin has the joints of the scene's
 * alone.
 *
 * Passes before the change: the writer left every constraint out, and this file has to stay as it
 * was.
 **/
BOOST_AUTO_TEST_CASE(gltf_a_scene_with_no_constraint_is_written_as_it_was_test) {
    Scene scene = walker();
    scene.constraints = {};
    BOOST_CHECK(writeFile(scene, "written/constraints_none.gltf").empty());

    const json::object document = documentOf("written/constraints_none.gltf");
    BOOST_CHECK(!document.contains("extensionsUsed"));
    BOOST_CHECK(!document.contains("extensions"));
    BOOST_CHECK_EQUAL(jointsIn(document), scene.skins[0].joints.size());
    BOOST_CHECK(!document.at("skins").as_array()[0].as_object().contains("extras"));
}

/**
 * A slider through a clip that is none of the scene's gets an animation of its own, and the clip is
 * one of the scene's once read.
 **/
BOOST_AUTO_TEST_CASE(gltf_a_sliders_own_clip_is_written_test) {
    Scene scene = creature(mixed());
    scene.clips.erase(scene.clips.begin());

    const std::vector<std::string> notes = writeFile(scene, "written/constraints_slider.glb");

    BOOST_TEST(notes == std::vector<std::string>({ "the clip Breathe that a slider alone holds is written as one of the scene's" }), boost::test_tools::per_element());
    const Scene read = readFile("written/constraints_slider.glb").scene;
    checkConstraints(read, scene);
    BOOST_REQUIRE_EQUAL(read.clips.size(), 2U);
    BOOST_CHECK_EQUAL(read.clips[1].name, "Breathe");
}

/** Keys that a file cannot hold are left out with a note, and the rest are kept. **/
BOOST_AUTO_TEST_CASE(gltf_keys_of_a_constraint_that_do_not_fit_are_left_out_test) {
    Scene scene = walker();
    scene.constraintKeys.numbers = { { .constraint = 0, .index = 0, .times = { 0.0F, 1.0F }, .values = { 1.0F } },
        { .constraint = 0, .index = solvers::Ik::SOFTNESS, .times = { 0.0F, 1.0F }, .values = { 0.0F, 0.5F } } };

    const std::vector<std::string> notes = writeFile(scene, "written/constraints_uneven.glb");

    BOOST_REQUIRE_EQUAL(notes.size(), 1U);
    BOOST_TEST_MESSAGE(notes[0]);
    const Scene read = readFile("written/constraints_uneven.glb").scene;
    BOOST_REQUIRE_EQUAL(read.constraintKeys.numbers.size(), 1U);
    BOOST_CHECK_EQUAL(read.constraintKeys.numbers[0].index, solvers::Ik::SOFTNESS);
}

/**
 * Constraints whose skin has a joint outside the scene that is read are left out with a note, and
 * so are the keys of them.
 **/
BOOST_AUTO_TEST_CASE(gltf_constraints_of_a_joint_outside_the_scene_are_left_out_test) {
    Scene scene = walker();
    // a target at the top, which the writer puts beneath one node with the figure
    scene.nodes[FOOT].parent.reset();
    scene.constraintKeys.numbers = { { .constraint = 0, .index = 0, .times = { 0.0F, 1.0F }, .values = { 1.0F, 0.5F } } };
    BOOST_CHECK(writeFile(scene, "written/constraints_outside.gltf").empty());
    json::object document = documentOf("written/constraints_outside.gltf");
    for (json::value& node : document["nodes"].as_array()) {
        if (node.at("name").as_string() == "skeletons") {
            node.as_object()["children"] = json::array{ RIG };
        }
    }
    saveAs(document, "written/constraints_outside_read.gltf");

    const Imported read = readFile("written/constraints_outside_read.gltf");

    BOOST_CHECK(read.scene.constraints.solvers.empty());
    BOOST_CHECK(read.scene.constraints.joints.empty());
    BOOST_CHECK(read.scene.constraintKeys.numbers.empty());
    BOOST_CHECK(std::ranges::contains(read.notes, "the constraints are left out, since a joint of their skin is outside the scene that is read"));
}

/** A file with a broken constraint is refused, in the words a game has for it. **/
BOOST_AUTO_TEST_CASE(gltf_a_broken_constraint_refuses_the_file_test) {
    BOOST_CHECK(writeFile(walker(), "written/constraints_whole.gltf").empty());
    json::object document = documentOf("written/constraints_whole.gltf");
    firstConstraint(document)["target"] = SHIN;
    saveAs(document, "constraints_broken.gltf");
    // the buffer is beside the file it was written for
    boost::filesystem::copy_file("written/constraints_whole.bin", "constraints_whole.bin", boost::filesystem::copy_options::overwrite_existing);

    const v3d::interchange::Read read = v3d::interchange::gltf::read("constraints_broken.gltf", V3D_MATERIALX_LIBRARIES);

    BOOST_REQUIRE(!read);
    BOOST_TEST_MESSAGE(read.error().reason);
    BOOST_CHECK(read.error().reason.find("target moves with a joint it poses") != std::string::npos);
}

/**
 * Constraints that Blender solved are the same once the scene is written, and a game poses both
 * files alike.
 **/
BOOST_AUTO_TEST_CASE(gltf_constraints_from_blender_are_the_same_once_written_test) {
    const Imported read = readFile("data/skeletons/constrained.glb");
    BOOST_REQUIRE_EQUAL(read.scene.constraints.solvers.size(), 4U);
    BOOST_TEST(writeFile(read.scene, "written/constrained.glb") == std::vector<std::string>(), boost::test_tools::per_element());
    checkConstraints(readFile("written/constrained.glb").scene, read.scene);

    const auto before = gameOf("data/skeletons", "constrained.glb");
    const auto after = gameOf("written", "constrained.glb");
    const v3d::animation::Clip& play = before->model()->clips().at(0);
    checkPlayed(after->model()->skeleton(), clipCalled(*after->model(), play.name), before->model()->skeleton(), play);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
