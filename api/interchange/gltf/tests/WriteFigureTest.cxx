/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Channel.h>
#include <api/animation/constraint/Layout.h>
#include <api/animation/constraint/Space.h>
#include <api/animation/rig/Clip.h>
#include <api/animation/rig/Image.h>
#include <api/animation/rig/Joint.h>
#include <api/animation/rig/Part.h>
#include <api/animation/rig/Pose.h>
#include <api/animation/rig/Rig.h>
#include <api/animation/rig/Slot.h>
#include <api/animation/rig/attachment/BoundingBox.h>
#include <api/animation/rig/attachment/Clipping.h>
#include <api/animation/rig/attachment/LinkedMesh.h>
#include <api/animation/rig/attachment/Mesh.h>
#include <api/animation/rig/attachment/Path.h>
#include <api/animation/rig/attachment/Point.h>
#include <api/animation/rig/attachment/Region.h>
#include <api/animation/rig/attachment/Vertices.h>
#include <api/animation/rig/constraint/ChainIk.h>
#include <api/animation/rig/constraint/Ik.h>
#include <api/animation/rig/constraint/Mapping.h>
#include <api/animation/rig/constraint/Path.h>
#include <api/animation/rig/constraint/Physics.h>
#include <api/animation/rig/constraint/Slider.h>
#include <api/animation/rig/constraint/Transform.h>
#include <api/asset/media/kind/Rig.h>
#include <api/asset/media/tests/LoadedGlb.h>
#include <api/interchange/figure/Figure.h>
#include <api/interchange/gltf/Gltf.h>
#include <api/interchange/gltf/tests/SameRig.h>
#include <api/interchange/Imported.h>
#include <api/interchange/Node.h>
#include <api/interchange/Scene.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <ios>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/json.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/mat3x3.hpp>
#include <glm/matrix.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace {

namespace json = boost::json;
namespace rig = v3d::animation::rig;
using v3d::interchange::Imported;
using v3d::interchange::Node;
using v3d::interchange::Scene;
using v3d::interchange::figure::Figure;
using Interpolation = v3d::animation::Channel::Interpolation;
using Loaded = v3d::asset::media::kind::Rig;
using JointPath = rig::Clip::JointChannel::Path;
using Vertices = rig::attachment::Vertices;

constexpr std::uint16_t ROOT = 0;
constexpr std::uint16_t ARM = 1;
constexpr std::uint16_t HAND = 2;
constexpr std::uint16_t TARGET = 3;
constexpr std::uint16_t TAIL = 4;

/** What the writer left in a file: a scene read back, and the rigs a game loads. **/
struct Wrote {
    std::vector<std::string> notes;
    Imported read;
    boost::shared_ptr<Loaded> game;
};

/** Write a scene where the glTF validator checks it, and read it again. **/
Wrote wrote(const Scene& scene, const std::string& name) {
    boost::filesystem::create_directories("written");
    const auto notes = v3d::interchange::gltf::write(scene, "written/" + name, {});
    BOOST_REQUIRE_MESSAGE(notes.has_value(), (notes ? std::string() : notes.error().describe()));
    const auto read = v3d::interchange::gltf::read("written/" + name, V3D_MATERIALX_LIBRARIES);
    BOOST_REQUIRE_MESSAGE(read.has_value(), (read ? std::string() : read.error().describe()));
    const auto game = scene.figures.empty() ? boost::shared_ptr<Loaded>() : fixtures::loadFrom<Loaded>("written", name.c_str()).value_or(nullptr);
    return { .notes = *notes, .read = *read, .game = game };
}

/** The JSON of a .glb that was written. **/
json::object documentOf(const std::string& name) {
    std::ifstream in("written/" + name, std::ios::binary);
    const std::string bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    BOOST_REQUIRE(bytes.size() > 20);
    std::uint32_t length = 0;
    std::memcpy(&length, bytes.data() + 12, sizeof(length));
    return json::parse(bytes.substr(20, length)).as_object();
}

bool noted(const std::vector<std::string>& notes, const std::string& says) {
    return std::ranges::any_of(notes, [&says](const std::string& note) { return note.find(says) != std::string::npos; });
}

void sameFigure(const Loaded::Figure& found, const Figure& expected) {
    fixtures::sameRig(*found.rig, expected.rig);
    BOOST_REQUIRE_EQUAL(found.clips.size(), expected.clips.size());
    for (std::size_t clip = 0; clip < found.clips.size(); clip++) {
        fixtures::sameClip(*found.rig, found.clips[clip], expected.rig, expected.clips[clip]);
    }
}

/** Check that a figure read back draws its parts where the one written does, as a clip plays. **/
void samePlaces(const Loaded::Figure& found, const Figure& expected) {
    BOOST_REQUIRE(!found.clips.empty());
    for (const float time : { 0.0F, 0.3F, 0.5F, 1.0F }) {
        rig::Pose pose = rig::rest(*found.rig);
        rig::Pose wanted = rig::rest(expected.rig);
        rig::sample(*found.rig, found.clips[0], time, &pose);
        rig::sample(expected.rig, expected.clips[0], time, &wanted);
        std::vector<rig::Part> parts;
        std::vector<rig::Part> others;
        rig::parts(*found.rig, pose, 0, &parts);
        rig::parts(expected.rig, wanted, 0, &others);
        BOOST_REQUIRE_EQUAL(parts.size(), others.size());
        for (std::size_t part = 0; part < parts.size(); part++) {
            BOOST_TEST_CONTEXT("the part " << part << " at " << time) {
                BOOST_TEST(parts[part].slot == others[part].slot);
                fixtures::same(parts[part].positions, others[part].positions);
            }
        }
    }
}

Scene importedScene(const std::string& name) {
    const auto read = v3d::interchange::gltf::read("data/rigs/" + name, V3D_MATERIALX_LIBRARIES);
    BOOST_REQUIRE(read.has_value());
    return read->scene;
}

/** The points of square(), two wide and one high. **/
std::vector<glm::vec2> corners() {
    return { { 0.0F, 0.0F }, { 2.0F, 0.0F }, { 2.0F, 1.0F }, { 0.0F, 1.0F } };
}

Vertices weighted(std::vector<glm::vec2> positions) {
    Vertices points{ .positions = std::move(positions) };
    for (std::size_t point = 0; point < points.positions.size(); point++) {
        const float share = static_cast<float>(point + 1) / static_cast<float>(points.positions.size() + 1);
        points.influences.push_back({ { .joint = ROOT, .weight = share }, { .joint = ARM, .weight = 1.0F - share } });
    }
    return points;
}

rig::attachment::Mesh square(Vertices points) {
    return { .vertices = std::move(points), .uvs = { { 0.0F, 1.0F }, { 1.0F, 1.0F }, { 1.0F, 0.0F }, { 0.0F, 0.0F } }, .triangles = { 0, 1, 2, 0, 2, 3 },
        .images = { .images = { 0 } } };
}

/** Give a rig a slot that shows some attachments, each by the name given, the first at rest. **/
void addSlot(rig::Rig* made, const std::string& name, std::uint16_t joint, const std::vector<std::pair<std::string, rig::Attachment>>& shows) {
    const auto slot = static_cast<std::uint16_t>(made->slots.size());
    rig::Slot added;
    added.name = name;
    added.joint = joint;
    added.attachment = 0;
    for (const auto& [shown, attachment] : shows) {
        made->skins[0].attachments.emplace(std::pair(slot, static_cast<std::uint16_t>(added.names.size())), static_cast<std::uint32_t>(made->attachments.size()));
        added.names.push_back(shown);
        made->attachments.push_back(attachment);
    }
    made->slots.push_back(added);
}

/** A rig of five joints with a slot for each kind of attachment, and a second skin. **/
rig::Rig everyAttachment(const std::string& texture) {
    rig::Rig made;
    made.name = "puppet";
    made.lit = true;
    made.joints = { { .name = "root", .translation = { 1.0F, 2.0F }, .rotation = 0.25F, .length = 3.0F },
        { .name = "arm", .parent = ROOT, .translation = { 3.0F, 0.5F }, .rotation = -1.0F, .scale = { 1.5F, 0.75F }, .shear = { 0.1F, 0.2F }, .length = 2.0F },
        { .name = "hand", .parent = ARM, .translation = { 2.0F, 0.0F }, .rotation = 2.0F, .scale = { 1.0F, -1.0F }, .inherit = rig::Joint::Inherit::NoScale, .length = 1.0F },
        { .name = "target", .parent = -1, .translation = { 5.0F, 1.0F } }, { .name = "tail", .parent = ROOT, .translation = { -1.0F, 0.0F }, .length = 1.0F } };
    made.images = { { .texture = texture, .min = { 0.25F, 0.0F }, .max = { 0.5F, 0.75F } }, { .texture = texture, .min = { 0.5F, 0.5F }, .max = { 1.0F, 1.0F } } };
    made.skins = { { .name = "plain" }, { .name = "armour", .joints = { TAIL } } };

    addSlot(&made, "body", ROOT, { { "body", rig::attachment::Region{ .translation = { 0.5F, 0.25F }, .rotation = 0.5F, .scale = { 2.0F, -0.5F }, .size = { 4.0F, 3.0F },
        .colour = { 0.5F, 1.0F, 0.25F, 0.75F }, .images = { .images = { 0 } } } },
        { "flame", rig::attachment::Region{ .size = { 1.0F, 1.0F }, .images = { .images = { 1, 0 }, .setup = 1 } } } });
    rig::attachment::Mesh cloth = square(weighted(corners()));
    // it does not reach the edges of its part
    cloth.uvs = { { 0.25F, 0.75F }, { 0.75F, 0.75F }, { 0.75F, 0.25F }, { 0.25F, 0.25F } };
    cloth.targets = { { { 0.0F, 0.0F }, { 0.0F, 1.0F }, { 0.0F, 1.0F }, { 0.0F, 0.0F } }, { { 0.5F, 0.0F }, {}, {}, {} } };
    cloth.targetNames = { "lift", "" };
    addSlot(&made, "sleeve", ARM, { { "cloth", cloth }, { "silk", rig::attachment::LinkedMesh{ .source = 2, .colour = { 1.0F, 0.5F, 0.5F, 1.0F }, .images = { .images = { 1 } } } },
        { "wool", rig::attachment::LinkedMesh{ .source = 2, .images = { .images = { 0 } }, .sourceDeform = false } } });
    rig::attachment::Mesh stiff = square({ .positions = corners() });
    stiff.targets = { { { 1.0F, 0.0F }, {}, {}, {} } };
    addSlot(&made, "glove", HAND, { { "stiff", stiff } });
    made.slots[1].blend = rig::Slot::Blend::Multiply;
    made.slots[1].dark = glm::vec3(0.1F, 0.2F, 0.3F);
    made.slots[1].colour = glm::vec4(0.5F, 0.25F, 1.0F, 0.5F);
    made.slots[2].attachment = -1;

    addSlot(&made, "mask", ROOT, { { "mask", rig::attachment::Clipping{ .vertices = { .positions = corners() }, .end = 2, .outside = true } } });
    addSlot(&made, "hit", ARM, { { "hit", rig::attachment::BoundingBox{ .vertices = weighted(corners()) } } });
    addSlot(&made, "muzzle", HAND, { { "muzzle", rig::attachment::Point{ .translation = { 1.0F, -1.0F }, .rotation = -0.75F } } });
    Vertices rail = weighted({ { 0.0F, 0.0F }, { 1.0F, 0.0F }, { 2.0F, 0.0F }, { 3.0F, 1.0F }, { 4.0F, 1.0F }, { 5.0F, 1.0F } });
    // bound before the arm was turned
    const glm::mat3 before(glm::vec3(0.0F, 1.0F, 0.0F), glm::vec3(-1.0F, 0.0F, 0.0F), glm::vec3(4.0F, 1.0F, 1.0F));
    rail.binds = { { .joint = ROOT, .matrix = glm::mat3(1.0F) }, { .joint = ARM, .matrix = glm::inverse(before) } };
    addSlot(&made, "rail", ROOT, { { "rail", rig::attachment::Path{ .vertices = rail, .lengths = { 4.0F }, .constantSpeed = false } } });

    // the second skin gives the body a part of its own by the same name
    made.skins[1].attachments.emplace(std::pair(std::uint16_t{ 0 }, std::uint16_t{ 0 }), static_cast<std::uint32_t>(made.attachments.size()));
    made.attachments.push_back(rig::attachment::Region{ .size = { 5.0F, 5.0F }, .images = { .images = { 1 } } });
    return made;
}

/** A clip with keys of every kind but a constraint's. **/
rig::Clip everyKey() {
    using Mode = rig::Clip::SequenceTrack::Mode;
    rig::Clip clip{ .name = "dance", .duration = 2.0F };
    clip.joints = {
        { .joint = ROOT, .path = JointPath::Translation, .keys = { .times = { 0.0F, 1.0F }, .values = { { 1.0F, 2.0F }, { 3.0F, 4.0F } } } },
        // two whole turns and more between two keys
        { .joint = ROOT, .path = JointPath::Rotation, .keys = { .times = { 0.0F, 0.5F, 2.0F }, .values = { { 0.5F, 0.0F }, { 14.0F, 0.0F }, { 13.0F, 0.0F } } } },
        { .joint = ARM, .path = JointPath::Rotation, .keys = { .interpolation = Interpolation::CubicSpline, .times = { 0.25F, 1.5F },
            .values = { { 0.0F, 0.0F }, { -1.0F, 0.0F }, { 2.0F, 0.0F }, { -3.0F, 0.0F }, { 6.0F, 0.0F }, { 0.0F, 0.0F } } } },
        { .joint = ARM, .path = JointPath::Scale, .keys = { .interpolation = Interpolation::CubicSpline, .times = { 0.0F, 1.0F },
            .values = { {}, { 1.0F, 1.0F }, { 1.0F, -1.0F }, { 0.5F, 0.5F }, { 2.0F, 0.5F }, {} } } },
        { .joint = HAND, .path = JointPath::Rotation, .keys = { .interpolation = Interpolation::Step, .times = { 0.0F, 1.0F }, .values = { { 2.0F, 0.0F }, { 4.0F, 0.0F } } } },
        { .joint = HAND, .path = JointPath::Shear, .keys = { .times = { 0.0F, 1.0F }, .values = { { 0.0F, 0.0F }, { 0.5F, -0.5F } } } },
    };
    clip.inherits = { { .joint = HAND, .keys = { .times = { 0.5F, 1.0F }, .values = { rig::Joint::Inherit::OnlyTranslation, rig::Joint::Inherit::Normal } } } };
    clip.colours = { { .slot = 0, .keys = { .times = { 0.0F, 1.0F }, .values = { { 1.0F, 1.0F, 1.0F, 1.0F }, { 0.0F, 0.5F, 1.0F, 0.0F } } } },
        { .slot = 1, .path = rig::Clip::ColourChannel::Path::Dark,
            .keys = { .interpolation = Interpolation::Step, .times = { 1.0F }, .values = { { 0.5F, 0.0F, 0.5F, 1.0F } } } } };
    clip.attachments = { { .slot = 0, .keys = { .times = { 0.0F, 0.5F, 1.0F, 1.5F }, .values = { 0, 1, -1, 1 } } },
        { .slot = 2, .keys = { .times = { 0.5F, 1.0F }, .values = { 0, -1 } } }, { .slot = 3, .keys = { .times = { 0.5F }, .values = { -1 } } } };
    clip.deforms = { { .slot = 1, .attachment = 2, .times = { 0.0F, 1.0F }, .weights = { 0.0F, 0.0F, 1.0F, 0.5F } } };
    clip.sequences = { { .slot = 0, .attachment = 1,
        .keys = { .times = { 0.0F, 1.0F }, .values = { { .mode = Mode::Loop, .image = 1, .delay = 0.125F }, { .mode = Mode::Hold, .image = 0 } } } } };
    clip.order = { .times = { 0.5F, 1.0F }, .values = { { 1, 0, 2, 6, 4, 5, 3 }, {} } };
    clip.events = { { .time = 0.5F, .event = 0 }, { .time = 0.5F, .event = 1, .integer = -4, .number = 2.5F, .text = "hard", .volume = 0.25F, .balance = 1.0F } };
    return clip;
}

/** A clip that weighs the targets of a linked mesh that bends by keys of its own. **/
rig::Clip ownDeform() {
    rig::Clip clip{ .name = "shrink", .duration = 1.0F };
    clip.deforms = { { .slot = 1, .attachment = 4, .interpolation = Interpolation::Step, .times = { 0.0F, 1.0F }, .weights = { 0.5F, 0.0F, 0.0F, 1.0F } } };
    return clip;
}

/** Give a rig every kind of constraint, the last a slider through a clip. **/
void constrain(rig::Rig* made, const rig::Clip& clip) {
    using v3d::animation::constraint::Layout;
    using v3d::animation::constraint::Space;
    using rig::constraint::Mapping;
    made->constraints = {
        boost::make_shared<const rig::constraint::Ik>(rig::constraint::Ik::Settings{ .name = "reach", .first = ARM, .second = HAND, .target = TARGET, .length = 1.5F,
            .weight = 0.5F, .softness = 0.25F, .bend = false, .stretch = true }),
        boost::make_shared<const rig::constraint::Transform>(rig::constraint::Transform::Settings{ .name = "held", .joints = { TAIL }, .target = TARGET, .from = Space::Local,
            .rest = { .translation = { 5.0F, 1.0F } }, .translation = { 0.5F, 0.25F }, .rotation = 0.75F, .scale = { 0.0F, 1.0F }, .shear = 0.5F,
            .offset = { .translation = { 1.0F, 2.0F }, .rotation = 0.5F, .scale = { 2.0F, 3.0F }, .shear = { 0.1F, 0.2F } }, .add = true }),
        boost::make_shared<const Mapping>(Mapping::Settings{ .name = "turned", .source = ARM, .from = Mapping::Property::Rotation, .sourceSpace = Space::World, .joint = TAIL,
            .to = Mapping::Property::ShearY, .inputStart = -1.0F, .outputEnd = 0.5F, .on = false, .clamp = false }),
        boost::make_shared<const rig::constraint::Path>(*made, rig::constraint::Path::Settings{ .name = "rail", .joints = { TAIL }, .slot = 6,
            .layout = { .position = Layout::Measure::Length, .spacing = Layout::Measure::Fraction, .turn = Layout::Turn::Chain }, .position = 0.5F, .spacing = 0.25F,
            .translation = { 1.0F, 0.0F }, .rotation = 0.5F, .offset = 0.125F }),
        boost::make_shared<const rig::constraint::Physics>(rig::constraint::Physics::Settings{ .name = "sway", .joint = TAIL, .weight = 0.75F,
            .tuning = { .inertia = 0.5F, .strength = 50.0F, .damping = 3.0F, .mass = 2.0F, .wind = 1.0F, .gravity = 4.0F, .limit = 100.0F }, .translation = { 1.0F, 0.5F },
            .rotation = 0.25F, .scale = 0.75F, .shear = 0.5F }),
        boost::make_shared<const rig::constraint::Slider>(rig::constraint::Slider::Settings{ .name = "breathe", .clip = boost::make_shared<const rig::Clip>(clip),
            .source = rig::constraint::Slider::Source{ .joint = TARGET, .property = Mapping::Property::ScaleX, .space = Space::World }, .reference = 1.0F, .time = 0.5F,
            .timeEnd = 1.5F, .add = true, .loop = true }),
    };
    made->skins[1].constraints = { 1, 4 };
}

/** A clip that keys the constraints constrain() gives a rig. **/
rig::Clip everyConstraintKey() {
    using rig::constraint::Path;
    using rig::constraint::Transform;
    rig::Clip clip{ .name = "tighten", .duration = 1.0F };
    clip.constraints.numbers = {
        { .constraint = 0, .index = 0, .times = { 0.0F, 1.0F }, .values = { 0.0F, 1.0F } },
        { .constraint = 1, .index = Transform::TRANSLATION, .times = { 0.0F, 1.0F }, .values = { 0.0F, 1.0F } },
        { .constraint = 1, .index = Transform::TRANSLATION + 1, .times = { 0.0F, 1.0F }, .values = { 1.0F, 0.5F } },
        // the other number of the pair has no keys
        { .constraint = 3, .index = Path::TRANSLATION + 1, .interpolation = Interpolation::CubicSpline, .times = { 0.0F, 1.0F }, .values = { 0.0F, 0.0F, 1.0F, 1.0F, 1.0F, 0.0F } },
    };
    clip.constraints.switches = { { .constraint = 2, .index = 0, .times = { 0.0F, 0.5F }, .values = { true, false } },
        { .constraint = 0, .index = rig::constraint::Ik::BEND, .times = { 0.5F }, .values = { true } } };
    clip.constraints.resets = { { .time = 0.25F }, { .constraint = 4, .time = 0.75F } };
    return clip;
}

/** A scene that holds a figure beneath a node that is placed, each joint a node of it. **/
Scene staged(const rig::Rig& held, std::vector<rig::Clip> clips) {
    Scene scene = importedScene("figure.glb");
    scene.nodes.clear();
    scene.figures.clear();
    scene.nodes.push_back({ .name = "stage", .placement = { .position = { 1.0F, 2.0F, 3.0F }, .rotation = glm::angleAxis(0.5F, glm::vec3(0.0F, 1.0F, 0.0F)) } });
    Figure figure{ .rig = held, .clips = std::move(clips) };
    for (const rig::Joint& joint : held.joints) {
        figure.joints.push_back(scene.nodes.size());
        scene.nodes.push_back({ .name = joint.name, .parent = joint.parent < 0 ? 0 : figure.joints[static_cast<std::size_t>(joint.parent)],
            .placement = { .position = glm::vec3(joint.translation, 0.0F), .rotation = glm::angleAxis(joint.rotation, glm::vec3(0.0F, 0.0F, 1.0F)),
                .scale = glm::vec3(joint.scale, 1.0F) } });
    }
    scene.figures.push_back(std::move(figure));
    return scene;
}

/** The puppet with every kind of attachment and constraint, and clips that key each kind. **/
Scene puppet() {
    rig::Rig held = everyAttachment(importedScene("figure.glb").images.at(0).name);
    held.events = { { .name = "step", .defaults = { .integer = 2, .volume = 0.5F } },
        { .name = "swish", .defaults = { .number = 0.25F, .text = "soft", .balance = -0.5F }, .sound = "swish.wav" } };
    const rig::Clip dance = everyKey();
    constrain(&held, dance);
    return staged(held, { dance, ownDeform(), everyConstraintKey() });
}

/** The puppet with no constraints, and one clip that turns its arm and grows its hand. **/
Scene waving() {
    rig::Clip wave{ .name = "wave", .duration = 1.0F };
    for (const std::uint16_t joint : { ROOT, ARM, HAND }) {
        const float turned = 0.5F + static_cast<float>(joint);
        wave.joints.push_back({ .joint = joint, .path = JointPath::Rotation, .keys = { .times = { 0.0F, 1.0F }, .values = { { 0.0F, 0.0F }, { turned, 0.0F } } } });
    }
    wave.joints.push_back({ .joint = HAND, .path = JointPath::Scale, .keys = { .times = { 0.0F, 1.0F }, .values = { { 1.0F, 1.0F }, { 2.0F, 1.5F } } } });
    return staged(everyAttachment(importedScene("figure.glb").images.at(0).name), { wave });
}

/** The node of a document that has a name. **/
const json::object& nodeNamed(const json::object& document, std::string_view name) {
    const json::array& nodes = document.at("nodes").as_array();
    const auto* const found = std::ranges::find_if(nodes, [name](const json::value& node) {
        const json::value* const held = node.as_object().if_contains("name");
        return held != nullptr && *held == json::value(name);
    });
    BOOST_REQUIRE_MESSAGE(found != nodes.end(), "the document has no node " << name);
    return found->as_object();
}

bool hidden(const json::object& node) {
    const json::value* const extensions = node.if_contains("extensions");
    const json::value* const visibility = extensions != nullptr ? extensions->as_object().if_contains("KHR_node_visibility") : nullptr;
    return visibility != nullptr && !visibility->at("visible").as_bool();
}

BOOST_AUTO_TEST_SUITE(write_figure_test)

/** A game loads the rig that was written, with each kind of attachment, constraint and key. **/
BOOST_AUTO_TEST_CASE(a_written_figure_is_read_field_by_field) {
    const Scene scene = puppet();
    const Wrote file = wrote(scene, "puppet.glb");
    for (const std::string& note : file.notes) {
        BOOST_ERROR("nothing should be left out: " << note);
    }
    BOOST_REQUIRE(file.game);
    BOOST_REQUIRE_EQUAL(file.game->figures().size(), 1U);
    BOOST_TEST(file.game->notes().empty());
    sameFigure(file.game->figures()[0], scene.figures[0]);

    // the settings a constraint's numbers do not show
    const rig::Rig& found = *file.game->figures()[0].rig;
    const auto& reach = dynamic_cast<const rig::constraint::Ik&>(*found.constraints.at(0)).settings();
    BOOST_TEST(reach.length == 1.5F);
    BOOST_TEST((reach.second == HAND && reach.target == TARGET));
    const auto& held = dynamic_cast<const rig::constraint::Transform&>(*found.constraints.at(1)).settings();
    BOOST_TEST((held.from == v3d::animation::constraint::Space::Local && held.to == v3d::animation::constraint::Space::World));
    const auto& turned = dynamic_cast<const rig::constraint::Mapping&>(*found.constraints.at(2)).settings();
    BOOST_TEST((turned.from == rig::constraint::Mapping::Property::Rotation && turned.to == rig::constraint::Mapping::Property::ShearY));
    const auto& rail = dynamic_cast<const rig::constraint::Path&>(*found.constraints.at(3)).settings();
    BOOST_TEST(rail.slot == 6);
    BOOST_TEST((rail.layout.turn == v3d::animation::constraint::Layout::Turn::Chain));
    const auto& breathe = dynamic_cast<const rig::constraint::Slider&>(*found.constraints.at(5)).settings();
    BOOST_REQUIRE(breathe.clip);
    BOOST_TEST(breathe.clip->name == "dance");
    BOOST_TEST((breathe.source && breathe.source->joint == TARGET && breathe.timeEnd == 1.5F && breathe.reference == 1.0F));
}

/** A chain is written with its length and its keyed softness, and a game loads it. **/
BOOST_AUTO_TEST_CASE(a_written_figure_keeps_a_chain) {
    using rig::constraint::ChainIk;
    Scene scene = puppet();
    rig::Rig& made = scene.figures[0].rig;
    const auto chain = static_cast<std::uint16_t>(made.constraints.size());
    made.constraints.push_back(boost::make_shared<const ChainIk>(ChainIk::Settings{ .name = "trunk", .joints = { ARM, HAND }, .target = TARGET, .length = 1.5F,
        .weight = 0.5F, .softness = 0.25F, .on = false }));
    scene.figures[0].clips[0].constraints.numbers.push_back({ .constraint = chain, .index = ChainIk::SOFTNESS, .times = { 0.0F, 1.0F }, .values = { 0.0F, 0.5F } });
    const Wrote file = wrote(scene, "chain.glb");
    for (const std::string& note : file.notes) {
        BOOST_ERROR("nothing should be left out: " << note);
    }
    BOOST_REQUIRE(file.game);
    sameFigure(file.game->figures()[0], scene.figures[0]);
    const auto& trunk = dynamic_cast<const ChainIk&>(*file.game->figures()[0].rig->constraints.at(chain)).settings();
    BOOST_TEST(trunk.length == 1.5F);
    BOOST_TEST(trunk.joints == std::vector<std::uint16_t>({ ARM, HAND }), boost::test_tools::per_element());
}

/** A scene with a figure is read back as the scene that was written, with nothing added. **/
BOOST_AUTO_TEST_CASE(a_scene_keeps_its_nodes_beside_a_written_figure) {
    Scene scene = puppet();
    scene.nodes.push_back({ .name = "badge", .parent = scene.figures[0].joints[HAND] });
    const Wrote file = wrote(scene, "badge.glb");
    BOOST_REQUIRE_EQUAL(file.read.scene.nodes.size(), scene.nodes.size());
    BOOST_TEST(file.read.scene.meshes.empty());
    BOOST_TEST(file.read.scene.skins.empty());
    BOOST_TEST(file.read.scene.materials.empty());
    BOOST_TEST(file.read.scene.channels.empty());
    BOOST_REQUIRE_EQUAL(file.read.scene.images.size(), 1U);
    BOOST_TEST((file.read.scene.images[0].bytes == scene.images[0].bytes));
    BOOST_REQUIRE_EQUAL(file.read.scene.figures.size(), 1U);
    BOOST_TEST(file.read.scene.figures[0].joints.size() == scene.figures[0].joints.size());
}

/** Each fixture is read, written and read again as the rig it was. **/
BOOST_AUTO_TEST_CASE(a_fixture_is_the_same_once_written) {
    for (const std::string name : { "figure.glb", "effects.glb" }) {
        const Scene scene = importedScene(name);
        const Wrote file = wrote(scene, name);
        for (const std::string& note : file.notes) {
            BOOST_ERROR(name << " should lose nothing: " << note);
        }
        BOOST_REQUIRE(file.game);
        BOOST_REQUIRE_EQUAL(file.game->figures().size(), scene.figures.size());
        sameFigure(file.game->figures()[0], scene.figures[0]);
        BOOST_TEST(file.read.scene.nodes.size() == scene.nodes.size());
        // one image and one texture, however many parts show it
        const json::object document = documentOf(name);
        BOOST_TEST(document.at("images").as_array().size() == 1U);
        BOOST_TEST(document.at("textures").as_array().size() == 1U);
    }
}

/** A viewer without the extension shows the parts the first skin shows at rest. **/
BOOST_AUTO_TEST_CASE(a_viewer_sees_what_shows_at_rest) {
    static_cast<void>(wrote(puppet(), "viewed.glb"));
    const json::object document = documentOf("viewed.glb");
    BOOST_TEST(!hidden(nodeNamed(document, "body")));
    BOOST_TEST(!hidden(nodeNamed(document, "cloth")));
    for (const char* const name : { "flame", "silk", "wool", "stiff", "body.armour" }) {
        BOOST_TEST(hidden(nodeNamed(document, name)), name << " should be hidden");
    }
    // the figure's part is not all of its texture, and its uvs do not reach the part's edges
    const json::object& cloth = nodeNamed(document, "cloth").at("extensions").at("V3D_rig").as_object();
    BOOST_TEST(cloth.contains("rectangle"));
    BOOST_TEST(!nodeNamed(document, "stiff").at("extensions").at("V3D_rig").as_object().contains("rectangle"));
    const json::object& mesh = document.at("meshes").as_array().at(nodeNamed(document, "cloth").at("mesh").to_number<std::size_t>()).as_object();
    BOOST_TEST((mesh.at("extras").at("targetNames") == json::value(json::array{ "lift", "" })));
    BOOST_TEST(document.at("extensions").at("V3D_rig").at("rigs").at(0).at("lit").as_bool());
    // lights light this figure, so its materials are not unlit
    BOOST_TEST(!document.at("materials").as_array().at(0).as_object().contains("extensions"));
}

/** A figure's own colours need no light, and one that shows none says nothing of lights. **/
BOOST_AUTO_TEST_CASE(an_unlit_figure_wears_unlit_materials) {
    Scene scene = puppet();
    scene.figures[0].rig.lit = false;
    static_cast<void>(wrote(scene, "unlit.glb"));
    const json::object document = documentOf("unlit.glb");
    for (const json::value& material : document.at("materials").as_array()) {
        BOOST_TEST(material.at("extensions").as_object().contains("KHR_materials_unlit"));
    }
    BOOST_TEST(!document.at("extensions").at("V3D_rig").at("rigs").at(0).as_object().contains("lit"));
}

/** A point of more than four joints keeps the four largest of its weights, which sum to one. **/
BOOST_AUTO_TEST_CASE(a_point_keeps_its_four_largest_weights) {
    Scene scene = puppet();
    rig::Rig& held = scene.figures[0].rig;
    auto& cloth = std::get<rig::attachment::Mesh>(held.attachments[2]);
    cloth.vertices.influences[0] = { { .joint = ROOT, .weight = 0.1F }, { .joint = ARM, .weight = 0.3F }, { .joint = HAND, .weight = 0.2F }, { .joint = TARGET, .weight = 0.25F },
        { .joint = TAIL, .weight = 0.15F } };
    const Wrote file = wrote(scene, "crowded.glb");
    BOOST_TEST(noted(file.notes, "has 1 points of more than 4 influences, and only the largest 4 of each are written"));
    BOOST_REQUIRE(file.game);
    const auto& found = std::get<rig::attachment::Mesh>(file.game->figures()[0].rig->attachments[2]).vertices.influences[0];
    BOOST_REQUIRE_EQUAL(found.size(), 4U);
    for (const Vertices::Influence& influence : found) {
        BOOST_TEST(influence.joint != ROOT);
        fixtures::same(influence.weight, cloth.vertices.influences[0][influence.joint].weight / 0.9F);
    }
}

/** What a mesh shows past its part's edges is kept, by a part that reaches as far. **/
BOOST_AUTO_TEST_CASE(uvs_past_the_edge_of_a_part_are_kept) {
    Scene scene = puppet();
    rig::Rig& held = scene.figures[0].rig;
    std::get<rig::attachment::Mesh>(held.attachments[2]).uvs[1] = { 1.5F, 0.75F };
    const Wrote file = wrote(scene, "past.glb");
    BOOST_REQUIRE(file.game);
    const rig::Rig& found = *file.game->figures()[0].rig;
    const auto textureOf = [](const rig::Rig& of, std::size_t point) {
        const auto& mesh = std::get<rig::attachment::Mesh>(of.attachments[2]);
        const rig::Image& image = of.images[mesh.images.images[0]];
        return image.min + ((image.max - image.min) * mesh.uvs[point]);
    };
    for (std::size_t point = 0; point < corners().size(); point++) {
        fixtures::same(textureOf(found, point), textureOf(held, point));
    }
}

/** What stands on a joint with no size at rest is written weighted to it, and plays as it did. **/
BOOST_AUTO_TEST_CASE(a_joint_with_no_size_keeps_what_stands_on_it) {
    Scene scene = puppet();
    rig::Rig& held = scene.figures[0].rig;
    held.constraints.clear();
    held.skins[1].constraints.clear();
    scene.figures[0].clips.resize(1);
    held.joints[HAND].scale = glm::vec2(0.0F);
    const Wrote file = wrote(scene, "grown.glb");
    BOOST_REQUIRE(file.game);
    const auto& stiff = std::get<rig::attachment::Mesh>(file.game->figures()[0].rig->attachments[5]);
    fixtures::same(stiff.vertices.positions, corners());
    BOOST_REQUIRE_EQUAL(stiff.vertices.binds.size(), 1U);
    BOOST_TEST(stiff.vertices.binds[0].joint == HAND);
    BOOST_TEST((stiff.vertices.binds[0].matrix == glm::mat3(1.0F)));
    // and the point on the same joint keeps its place in the joint's space
    const auto& muzzle = std::get<rig::attachment::Point>(file.game->figures()[0].rig->attachments[8]);
    fixtures::same(muzzle.translation, { 1.0F, -1.0F });
}

/** A point that no joint weights moves with its slot's joint, in every kind that has points. **/
BOOST_AUTO_TEST_CASE(a_point_with_no_weight_follows_its_slots_joint) {
    for (const bool bound : { false, true }) {
        BOOST_TEST_CONTEXT((bound ? "bound in a pose of its own" : "bound at the setup pose")) {
            Scene scene = waving();
            rig::Rig& held = scene.figures[0].rig;
            Vertices& cloth = std::get<rig::attachment::Mesh>(held.attachments[2]).vertices;
            cloth.influences[2].clear();
            held.slots[3].joint = HAND;
            Vertices& mask = std::get<rig::attachment::Clipping>(held.attachments[6]).vertices;
            mask = weighted(corners());
            mask.influences[0] = { { .joint = ARM, .weight = 0.0F } };
            std::get<rig::attachment::Path>(held.attachments[9]).vertices.influences[1].clear();
            if (bound) {
                // the joint of the cloth's slot has no bind, and the mask's has one
                cloth.binds = { { .joint = ROOT, .matrix = glm::mat3(1.0F) } };
                mask.binds = { { .joint = HAND, .matrix = glm::mat3(2.0F) } };
                mask.binds[0].matrix[2] = glm::vec3(1.0F, -1.0F, 1.0F);
            }
            const Wrote file = wrote(scene, bound ? "weightless_bound.glb" : "weightless.glb");
            BOOST_TEST(file.notes.empty(), boost::test_tools::per_element());
            BOOST_REQUIRE(file.game);
            BOOST_REQUIRE_EQUAL(file.game->figures()[0].rig->attachments.size(), held.attachments.size());
            samePlaces(file.game->figures()[0], scene.figures[0]);
            const auto& rail = std::get<rig::attachment::Path>(file.game->figures()[0].rig->attachments[9]).vertices.influences.at(1);
            BOOST_REQUIRE_EQUAL(rail.size(), 1U);
            BOOST_TEST(rail[0].joint == ROOT);
            BOOST_TEST(rail[0].weight == 1.0F);
        }
    }
}

/** A linked mesh's points with no weight move with its own slot, not with its source's. **/
BOOST_AUTO_TEST_CASE(a_linked_mesh_on_another_joint_keeps_its_places) {
    for (const bool weightless : { false, true }) {
        BOOST_TEST_CONTEXT((weightless ? "with a point of no weight" : "with each point weighted")) {
            Scene scene = waving();
            Figure& figure = scene.figures[0];
            const std::size_t linked = figure.rig.attachments.size();
            addSlot(&figure.rig, "cuff", HAND, { { "cuff", rig::attachment::LinkedMesh{ .source = 2, .images = { .images = { 1 } } } } });
            if (weightless) {
                std::get<rig::attachment::Mesh>(figure.rig.attachments[2]).vertices.influences[2].clear();
                // its source's keys bend it in its own slot
                figure.clips[0].deforms = { { .slot = 7, .attachment = 2, .times = { 0.0F, 1.0F }, .weights = { 0.0F, 0.0F, 1.0F, 0.5F } } };
            }
            const Wrote file = wrote(scene, weightless ? "cuff_weightless.glb" : "cuff.glb");
            BOOST_TEST(file.notes.size() == (weightless ? 1U : 0U));
            BOOST_TEST(noted(file.notes, "the attachment cuff of the slot cuff is linked to a mesh that moves with another slot's joint") == weightless);
            BOOST_REQUIRE(file.game);
            BOOST_REQUIRE_EQUAL(file.game->figures()[0].rig->attachments.size(), figure.rig.attachments.size());
            samePlaces(file.game->figures()[0], figure);
            // the reader numbers the first skin's attachments before the second's
            const rig::Attachment& cuff = file.game->figures()[0].rig->attachments[linked - 1];
            BOOST_TEST(std::holds_alternative<rig::attachment::LinkedMesh>(cuff) != weightless);
        }
    }
}

/** A mesh linked to one that stands on a joint with no size moves with its own slot. **/
BOOST_AUTO_TEST_CASE(a_mesh_linked_to_one_on_a_joint_with_no_size_keeps_its_places) {
    Scene scene = waving();
    Figure& figure = scene.figures[0];
    figure.rig.joints[HAND].scale = glm::vec2(0.0F);
    figure.rig.slots[2].attachment = 0;
    addSlot(&figure.rig, "cuff", ARM, { { "cuff", rig::attachment::LinkedMesh{ .source = 5, .images = { .images = { 1 } } } } });
    const Wrote file = wrote(scene, "cuff_grown.glb");
    BOOST_REQUIRE(file.game);
    samePlaces(file.game->figures()[0], figure);
}

/** Two figures in one file, one at the top of the scene, are each read with their own clips. **/
BOOST_AUTO_TEST_CASE(figures_share_a_file) {
    Scene scene = puppet();
    Figure second = scene.figures[0];
    second.rig.name = "twin";
    second.clips.resize(1);
    second.rig.constraints.clear();
    second.rig.skins[1].constraints.clear();
    const std::size_t first = scene.nodes.size();
    for (std::size_t joint = 0; joint < second.joints.size(); joint++) {
        Node node = scene.nodes[scene.figures[0].joints[joint]];
        const std::int32_t parent = second.rig.joints[joint].parent;
        node.parent = parent < 0 ? std::nullopt : std::optional<std::size_t>(first + static_cast<std::size_t>(parent));
        second.joints[joint] = scene.nodes.size();
        scene.nodes.push_back(node);
    }
    scene.figures.push_back(second);
    const Wrote file = wrote(scene, "twins.glb");
    BOOST_TEST(file.notes.empty());
    BOOST_REQUIRE(file.game);
    BOOST_REQUIRE_EQUAL(file.game->figures().size(), 2U);
    sameFigure(file.game->figures()[0], scene.figures[0]);
    sameFigure(file.game->figures()[1], scene.figures[1]);
    BOOST_TEST(file.read.scene.nodes.size() == scene.nodes.size());
}

/** A clip of events alone, which glTF has no channel for, is read as the clip it was. **/
BOOST_AUTO_TEST_CASE(a_clip_of_events_alone_is_written) {
    Scene scene = puppet();
    rig::Clip steps{ .name = "steps", .duration = 0.5F };
    steps.events = { { .time = 0.25F, .event = 0 }, { .time = 0.5F, .event = 0 } };
    scene.figures[0].clips.push_back(steps);
    const Wrote file = wrote(scene, "steps.glb");
    BOOST_TEST(file.notes.empty());
    BOOST_REQUIRE(file.game);
    BOOST_TEST(file.game->notes().empty());
    sameFigure(file.game->figures()[0], scene.figures[0]);
}

/** A slider's clip that the figure does not hold is one more of its clips. **/
BOOST_AUTO_TEST_CASE(a_sliders_own_clip_is_written) {
    Scene scene = puppet();
    scene.figures[0].clips.erase(scene.figures[0].clips.begin());
    const Wrote file = wrote(scene, "slid.glb");
    BOOST_TEST(noted(file.notes, "the clip dance that a slider alone holds is written as one of the figure's"));
    BOOST_REQUIRE(file.game);
    BOOST_TEST(file.game->figures()[0].clips.size() == 3U);
}

/** What a file cannot hold is left out with a note, and the rest of the rig is read. **/
BOOST_AUTO_TEST_CASE(what_a_file_cannot_hold_is_left_out) {
    Scene scene = puppet();
    rig::Rig& held = scene.figures[0].rig;
    std::get<rig::attachment::Region>(held.attachments[1]).size.x = 0.0F;
    std::get<rig::attachment::Mesh>(held.attachments[5]).triangles.push_back(9);
    std::get<rig::attachment::BoundingBox>(held.attachments[7]).vertices.influences[0] = { { .joint = ARM, .weight = -1.0F } };
    held.constraints.push_back(boost::make_shared<const rig::constraint::Ik>(rig::constraint::Ik::Settings{ .name = "loop", .first = ROOT, .target = HAND }));
    held.constraints.push_back(boost::make_shared<const rig::constraint::Slider>(rig::constraint::Slider::Settings{ .name = "still" }));
    rig::Clip broken{ .name = "broken", .duration = 1.0F };
    broken.joints = { { .joint = ROOT, .path = JointPath::Scale, .keys = { .times = { 1.0F, 0.0F }, .values = { {}, {} } } } };
    scene.figures[0].clips.push_back(broken);
    const Wrote file = wrote(scene, "partial.glb");
    for (const char* const says : { "the attachment flame of the slot body is left out, since it has no size",
             "the attachment stiff of the slot glove is left out, since it has no whole triangles",
             "the attachment hit of the slot hit is left out, since the weights of a point of it are not above 0",
             "the constraint loop at index 6 is left out, since its target moves with a joint it poses",
             "the constraint still at index 7 is left out, since it slides through no clip",
             "the clip broken's keys of the joint root are left out, since their times do not rise from 0", "the clip broken keys nothing a file holds, so it is left out" }) {
        BOOST_TEST(noted(file.notes, says), "no note says " << says);
    }
    BOOST_REQUIRE(file.game);
    const Loaded::Figure& found = file.game->figures()[0];
    BOOST_TEST(found.rig->attachments.size() == held.attachments.size() - 3);
    BOOST_TEST(found.rig->constraints.size() == 6U);
    BOOST_TEST(found.clips.size() == 3U);
}

/** A mirrored image is written the right way round, with a note. **/
BOOST_AUTO_TEST_CASE(a_mirrored_image_is_turned_round) {
    Scene scene = puppet();
    rig::Rig& held = scene.figures[0].rig;
    std::swap(held.images[0].min.x, held.images[0].max.x);
    const Wrote file = wrote(scene, "mirrored.glb");
    BOOST_TEST(noted(file.notes, "shows an image mirrored, which is written the right way round"));
    BOOST_REQUIRE(file.game);
    const rig::Rig& found = *file.game->figures()[0].rig;
    const auto& shown = std::get<rig::attachment::Region>(found.attachments[0]).images;
    fixtures::same(found.images[shown.images[0]].min, { 0.25F, 0.0F });
    fixtures::same(found.images[shown.images[0]].max, { 0.5F, 0.75F });
}

/** A joint with a node between it and its parent stands where its node does, without its keys. **/
BOOST_AUTO_TEST_CASE(a_joint_beneath_another_node_keeps_its_place) {
    Scene scene = puppet();
    scene.figures[0].clips.resize(1);
    Figure& figure = scene.figures[0];
    // a node may only have a parent before it in the list
    const std::size_t hand = scene.nodes.size() + 1;
    scene.nodes.push_back({ .name = "between", .parent = figure.joints[ARM], .placement = { .position = { 0.5F, 0.0F, 0.0F } } });
    Node moved = scene.nodes[figure.joints[HAND]];
    moved.parent = hand - 1;
    scene.nodes.push_back(moved);
    scene.nodes[figure.joints[HAND]].name = "spare";
    figure.joints[HAND] = hand;
    const Wrote file = wrote(scene, "between.glb");
    BOOST_TEST(noted(file.notes, "the joint hand are left out, since a node between it and its parent places it"));
    BOOST_REQUIRE(file.game);
    const rig::Joint& found = file.game->figures()[0].rig->joints[HAND];
    fixtures::same(found.translation, { 2.5F, 0.0F });
}

/** A figure whose joints do not stand as its rig has them is left out, and its nodes are kept. **/
BOOST_AUTO_TEST_CASE(a_figure_without_its_nodes_is_left_out) {
    Scene scene = puppet();
    scene.nodes[scene.figures[0].joints[HAND]].parent = 0;
    boost::filesystem::create_directories("written");
    const auto notes = v3d::interchange::gltf::write(scene, "written/apart.glb", {});
    BOOST_REQUIRE(notes.has_value());
    BOOST_TEST(noted(*notes, "the cut-out figure puppet is left out, since its joint hand does not stand beneath the node of its parent"));
    const json::object document = documentOf("apart.glb");
    BOOST_TEST(!document.contains("extensions"));
    BOOST_TEST(document.at("nodes").as_array().size() == scene.nodes.size());
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
