/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/type/Failure.h>
#include <moya/libmoya/colour/Config.h>
#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/device/cpu/Isa.h>
#include <moya/libmoya/film/Compare.h>
#include <moya/libmoya/film/Estimate.h>
#include <moya/libmoya/film/Snapshot.h>
#include <moya/libmoya/film/State.h>
#include <moya/libmoya/guide/Field.h>
#include <moya/libmoya/integrate/Picture.h>
#include <moya/libmoya/integrate/Pictures.h>
#include <moya/libmoya/integrate/Render.h>
#include <moya/libmoya/integrate/Session.h>
#include <moya/libmoya/kernel/guide/Field.h>
#include <moya/libmoya/output/Checkpoint.h>
#include <moya/libmoya/scene/Declaration.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Kinds.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/Value.h>
#include <moya/tests/support/Tracing.h>

#include <cstdint>
#include <cstring>
#include <expected>
#include <numeric>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/test/unit_test.hpp>

#include <glm/ext/matrix_transform.hpp>
#include <glm/trigonometric.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::moya::tracing {
namespace {

namespace colour = v3d::moya::colour;
namespace cpu = v3d::moya::device::cpu;
namespace film = v3d::moya::film;
namespace guide = v3d::moya::guide;
namespace integrate = v3d::moya::integrate;
namespace output = v3d::moya::output;
namespace scene = v3d::moya::scene;
typedef v3d::moya::device::CpuDevice CpuDevice;

/** The side of each picture, in pixels, but for the tiled ones. **/
constexpr std::int32_t kSide = 32;

/**
 * The side of the room's picture, in pixels. The tree over space splits a leaf only once it has
 * taken many training samples, so the room is rendered larger than the other pictures.
 **/
constexpr std::int32_t kRoomSide = 64;

/** What a guided scene is rendered with. **/
struct Setup {
    std::uint32_t samples { 128 };
    std::uint32_t limit { 128 };
    glm::ivec2 resolution { kSide, kSide };
};

/** How the room is rendered: its samples, whether guided, and whether it holds fog. **/
struct Room {
    std::uint32_t samples { 256 };
    bool guiding { false };
    bool fog { false };
};

/** A guided render's picture, and the field its checkpoint held when it ended. **/
struct Guided {
    film::Snapshot picture;
    std::vector<std::uint32_t> field;
};

/** A shape's constant colour Cs, of a grey. **/
void grey(scene::Scene & scene, const scene::Handle & shape, float value) {
    scene.declare(shape, scene::Declaration { .name = "Cs",
        .type = scene::Type::Colour,
        .count = scene::Declaration::kAny,
        .fallback = scene::Value::colours({}),
        .interpolation = scene::Interpolation::Constant });
    scene.set(shape, "Cs", scene::Value::colours({ glm::vec3 { value } }));
}

/**
 * A grey sphere resting on a grey floor under a white dome, seen from five units back, guided to
 * the setup's limit. The scene is committed and applied.
 **/
void build(scene::Scene & scene, const Setup & setup) {
    const scene::Handle options = scene.create("options", "options");
    const scene::Handle camera = scene.create("camera", "camera");
    scene.set(options, "camera", scene::Value::handle(camera));
    scene.set(options, "resolution", scene::Value::integers({ setup.resolution.x, setup.resolution.y }));
    scene.set(options, "samples", scene::Value::integer(static_cast<std::int32_t>(setup.samples)));
    scene.set(options, "guiding", scene::Value::integer(1));
    scene.set(options, "guidingLimit", scene::Value::integer(static_cast<std::int32_t>(setup.limit)));
    scene.set(options, "diffuseDepth", scene::Value::integer(12));
    scene.create("domeLight", "sky");
    scene.set(camera, "fov", scene::Value::number(30.0F));
    scene.set(camera, "transform", scene::Value::matrix(moved(0.0F, 0.0F, -5.0F)));
    const scene::Handle sphere = scene.create("sphere", "ball");
    grey(scene, sphere, 0.7F);
    instanced(scene, "ball", sphere, {}, glm::mat4(1.0F));
    const scene::Handle floor = scene.create("disk", "floor");
    scene.set(floor, "radius", scene::Value::number(20.0F));
    grey(scene, floor, 0.6F);
    // the disk faces +z in its own space, so it is turned to face up, and lies under the sphere
    instanced(scene, "floor", floor, {}, glm::rotate(moved(0.0F, -1.0F, 0.0F), glm::radians(90.0F), glm::vec3 { 1.0F, 0.0F, 0.0F }));
    scene.commit();
    scene.apply();
}

/** A shader node of a definition with inputs. **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the node's name, then its definition
scene::Handle node(scene::Scene & scene, const std::string & name, const std::string & definition, const std::vector<std::pair<std::string, scene::Value>> & inputs) {
    const scene::Handle out = scene.create("shader", name);
    scene.set(out, "shader", scene::Value::string(definition));
    for (const auto & [input, value] : inputs) {
        scene.declare(out, scene::Declaration { .name = input, .type = value.type(), .count = static_cast<std::uint32_t>(value.size()), .fallback = value });
        scene.set(out, input, value);
    }
    return out;
}

/**
 * A ball of fog of a radius at a place, which absorbs a little and scatters evenly. Its cuts are
 * set to its poles, since RI's cut a sphere at one unit from its centre.
 **/
void fogged(scene::Scene & scene, float radius, const glm::mat4 & placed) {
    const scene::Handle vdf = node(scene, "fog vdf", "ND_anisotropic_vdf",
        { { "absorption", scene::Value::vector(glm::vec3 { 0.1F }) }, { "scattering", scene::Value::vector(glm::vec3 { 2.0F }) },
            { "anisotropy", scene::Value::number(0.0F) } });
    const scene::Handle shader = node(scene, "fog", "ND_volume", {});
    const scene::Handle connection = scene.create("connection", "fog into volume");
    scene.set(connection, "from", scene::Value::handle(vdf));
    scene.set(connection, "to", scene::Value::handle(shader));
    scene.set(connection, "input", scene::Value::string("vdf"));
    const scene::Handle material = scene.create("material", "fog");
    scene.set(material, "volume", scene::Value::handle(shader));
    const scene::Handle sphere = scene.create("sphere", "fog");
    scene.set(sphere, "radius", scene::Value::number(radius));
    scene.set(sphere, "zmin", scene::Value::number(-radius));
    scene.set(sphere, "zmax", scene::Value::number(radius));
    const scene::Handle instance = instanced(scene, "fog", sphere, {}, placed);
    scene.set(instance, "material", scene::Value::handle(material));
}

/**
 * A dark room lit through a gap: the inside of a sphere of radius 2, open where it is cut off at
 * 1.9 along z, seen from its middle. The sun shines along -z through the gap onto a white disk on
 * the far side, which lights the rest of the room. A room of fog holds a ball of it beside the
 * disk, out of the sun's beam and out of its sight, and has black walls, so the disk alone lights
 * the fog. Its camera looks at the fog from beside it, and does not see the disk. The scene is
 * committed and applied.
 **/
void buildRoom(scene::Scene & scene, const Room & room) {
    const scene::Handle options = scene.create("options", "options");
    const scene::Handle camera = scene.create("camera", "camera");
    scene.set(options, "camera", scene::Value::handle(camera));
    scene.set(options, "resolution", scene::Value::integers({ kRoomSide, kRoomSide }));
    scene.set(options, "samples", scene::Value::integer(static_cast<std::int32_t>(room.samples)));
    scene.set(options, "guiding", scene::Value::integer(room.guiding ? 1 : 0));
    scene.set(options, "diffuseDepth", scene::Value::integer(12));
    // a distant light shines along its -z, in through the gap
    const scene::Handle sun = scene.create("distantLight", "sun");
    scene.set(sun, "intensity", scene::Value::number(4.0F));
    scene.set(sun, "normalize", scene::Value::integer(1));
    scene.set(camera, "fov", scene::Value::number(room.fog ? 40.0F : 60.0F));
    if (room.fog) {
        // the camera looks along its +z, so it is turned about x to look along +y, at the fog
        scene.set(camera, "transform", scene::Value::matrix(glm::rotate(moved(1.1F, -1.3F, -0.9F), glm::radians(-90.0F), glm::vec3 { 1.0F, 0.0F, 0.0F })));
    }
    const scene::Handle walls = scene.create("sphere", "room");
    scene.set(walls, "radius", scene::Value::number(2.0F));
    scene.set(walls, "zmin", scene::Value::number(-2.0F));
    scene.set(walls, "zmax", scene::Value::number(1.9F));
    grey(scene, walls, room.fog ? 0.0F : 0.25F);
    instanced(scene, "room", walls, {}, glm::mat4(1.0F));
    if (room.fog) {
        // its nearest point to the z axis is 0.65 from it, outside the beam the gap's 0.62 lets in
        fogged(scene, 0.45F, moved(1.1F, 0.0F, -0.9F));
    }
    // a disk faces +z in its own space, so it lies on the room's floor facing the gap
    const scene::Handle floor = scene.create("disk", "floor");
    scene.set(floor, "radius", scene::Value::number(0.8F));
    grey(scene, floor, 0.9F);
    instanced(scene, "floor", floor, {}, moved(0.0F, 0.0F, -1.8F));
    scene.commit();
    scene.apply();
}

/** The room's picture, by an instruction set at most. **/
film::Snapshot roomOf(const Room & room, cpu::Isa newest = cpu::Isa::Avx512) {
    scene::Scene scene(scene::kinds());
    buildRoom(scene, room);
    CpuDevice device(0, newest);
    return integrate::render(device, scene, {}, colour::Config()).value();
}

/** The mean of a picture's standard errors of its pixels' luminances. **/
float meanError(const film::Snapshot & picture) {
    double sum = 0.0;
    const auto side = static_cast<std::uint32_t>(picture.resolution.x);
    for (std::uint32_t y = 0; y < side; ++y) {
        for (std::uint32_t x = 0; x < side; ++x) {
            sum += static_cast<double>(film::luminance(picture, x, y).error);
        }
    }
    return static_cast<float>(sum / static_cast<double>(side * side));
}

/** A checkpoint's path in the temporary directory, with no file there. **/
std::string checkpointNamed(const std::string & name) {
    const boost::filesystem::path path = boost::filesystem::temp_directory_path() / ("v3d_guiding_" + name + ".exr");
    boost::system::error_code ignored;
    boost::filesystem::remove(path, ignored);
    return path.string();
}

/** Removes a checkpoint. **/
void removed(const std::string & path) {
    boost::system::error_code ignored;
    boost::filesystem::remove(path, ignored);
}

/** The field a checkpoint of a guided scene holds. **/
std::vector<std::uint32_t> fieldIn(const std::string & path, const Setup & setup) {
    scene::Scene scene(scene::kinds());
    build(scene, setup);
    const std::expected<film::State, v3d::type::Failure> held = output::readCheckpoint(path, {}, integrate::fingerprint(scene, {}));
    BOOST_TEST_REQUIRE(held.has_value());
    return held->guide;
}

/** The guided scene rendered on a number of threads, with checkpoints at a path. **/
Guided guided(unsigned int threads, const integrate::Checkpoints & checkpoints, const Setup & setup = {}) {
    scene::Scene scene(scene::kinds());
    build(scene, setup);
    CpuDevice device(threads);
    Guided out { .picture = integrate::render(device, scene, {}, colour::Config(), checkpoints).value() };
    out.field = fieldIn(checkpoints.path, setup);
    return out;
}

/** The field words give, which the case expects them to hold. **/
guide::Field fieldOf(const std::vector<std::uint32_t> & words) {
    std::optional<guide::Field> out = guide::Field::read(words);
    if (!out) {
        throw std::runtime_error("a checkpoint holds no guiding field");
    }
    return std::move(*out);
}

/** Whether two snapshots hold the same floats, bit for bit, and the same counts of samples. **/
bool sameBytes(const film::Snapshot & one, const film::Snapshot & other) {
    return one.values.size() == other.values.size() && one.samples == other.samples &&
        std::memcmp(one.values.data(), other.values.data(), one.values.size() * sizeof(float)) == 0;
}

// a guided render trains the same field on one thread and on every thread, and the field it ends
// with has learned light to guide by
BOOST_AUTO_TEST_CASE(moya_guiding_a_field_is_the_same_on_one_thread_and_on_every_thread_test) {
    const std::string one = checkpointNamed("one");
    const std::string every = checkpointNamed("every");
    const Guided single = guided(1, { .path = one });
    const Guided many = guided(0, { .path = every });
    BOOST_TEST(single.field == many.field, boost::test_tools::per_element());
    BOOST_TEST(sameBytes(single.picture, many.picture));
    guide::Field field = fieldOf(single.field);
    BOOST_TEST(field.frozen());
    BOOST_TEST(field.view().sampling.size != 0U);
    removed(one);
    removed(every);
}

// a guided render's passes end at each update of its field, 1, 2, 4, 8 and 16 samples, and then
// run whole, since the later updates fall where whole passes end
BOOST_AUTO_TEST_CASE(moya_guiding_a_pass_ends_at_each_update_test) {
    const std::string path = checkpointNamed("passes");
    std::vector<std::uint32_t> asked;
    guided(0, { .path = path, .stop = [&asked](std::uint32_t passes) {
        asked.push_back(passes);
        return false;
    } });
    // each is asked before the pass and before its one tile
    const std::vector<std::uint32_t> want { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7 };
    BOOST_TEST(asked == want, boost::test_tools::per_element());
    removed(path);
}

// a field stops learning at its limit: one frozen at 64 samples is the same whether the render ends
// there or goes on to 128, and differs from one that learned to 128
BOOST_AUTO_TEST_CASE(moya_guiding_a_field_stops_learning_at_its_limit_test) {
    const std::string path = checkpointNamed("limit");
    const Setup early { .limit = 64 };
    const Guided whole = guided(0, { .path = path }, early);
    guided(0, { .path = path, .stop = [](std::uint32_t passes) { return passes == 4U; } }, early);
    const std::vector<std::uint32_t> stopped = fieldIn(path, early);
    BOOST_TEST(fieldOf(stopped).frozen());
    BOOST_TEST(whole.field == stopped, boost::test_tools::per_element());
    const Guided later = guided(0, { .path = path });
    BOOST_TEST(later.field != whole.field);
    removed(path);
}

// a guided render stopped half way through an iteration holds what its field took so far, and
// resumed on another thread count it ends with the field and the picture of one that never
// stopped
BOOST_AUTO_TEST_CASE(moya_guiding_a_resumed_render_keeps_its_field_test) {
    const std::string path = checkpointNamed("resumed");
    const Guided whole = guided(0, { .path = path });
    const Guided stopped = guided(0, { .path = path, .stop = [](std::uint32_t passes) { return passes == 3U; } });
    BOOST_TEST(stopped.picture.passes == 3U);
    const guide::Field half = fieldOf(stopped.field);
    BOOST_TEST(!half.frozen());
    const guide::Field::Taken taken = half.taken();
    BOOST_TEST(std::accumulate(taken.counts.begin(), taken.counts.end(), std::uint64_t { 0 }) != 0U);
    const Guided resumed = guided(1, { .path = path, .resume = true });
    BOOST_TEST(resumed.picture.passes == 8U);
    BOOST_TEST(resumed.field == whole.field, boost::test_tools::per_element());
    BOOST_TEST(sameBytes(resumed.picture, whole.picture));
    removed(path);
}

// a guided render stopped part way through a pass drops what the pass's tiles trained. Its
// checkpoint holds the field of one stopped before the pass. Resumed, it ends with the field of one
// that never stopped
BOOST_AUTO_TEST_CASE(moya_guiding_a_dropped_pass_trains_nothing_test) {
    const std::string path = checkpointNamed("during");
    const Setup tiled { .resolution = { 96, 64 } };
    const Guided whole = guided(0, { .path = path }, tiled);
    const Guided before = guided(0, { .path = path, .stop = [](std::uint32_t passes) { return passes == 3U; } }, tiled);
    // on one thread, asked before the fourth whole pass and before each of its tiles, it answers
    // true at the third tile, so two of the pass's tiles have run
    std::uint32_t asked = 0;
    const Guided during = guided(1, { .path = path, .stop = [&asked](std::uint32_t passes) { return passes == 3U && ++asked == 4U; } }, tiled);
    BOOST_TEST(asked == 4U);
    BOOST_TEST(during.field == before.field, boost::test_tools::per_element());
    const Guided resumed = guided(0, { .path = path, .resume = true }, tiled);
    BOOST_TEST(resumed.field == whole.field, boost::test_tools::per_element());
    BOOST_TEST(sameBytes(resumed.picture, whole.picture));
    removed(path);
}

// a session that shows pictures splits its samples into other passes, and runs coarse passes
// first, yet trains the field a batch render trains
BOOST_AUTO_TEST_CASE(moya_guiding_a_session_that_shows_pictures_trains_the_same_field_test) {
    const std::string batch = checkpointNamed("batch");
    const std::string shown = checkpointNamed("shown");
    const Guided whole = guided(0, { .path = batch });
    scene::Scene scene(scene::kinds());
    build(scene, {});
    CpuDevice device;
    const colour::Config config;
    integrate::Session session(device, scene, {}, config, { .path = shown });
    std::vector<integrate::Picture> pictures;
    BOOST_TEST_REQUIRE(session.show(integrate::Pictures { .coarsest = 8, .shown = [&pictures](const integrate::Picture & picture) {
        pictures.push_back(picture);
    } }).has_value());
    while (session.advance().value()) {
    }
    BOOST_TEST_REQUIRE(!pictures.empty());
    BOOST_TEST(pictures.front().block > 1U);
    BOOST_TEST(fieldIn(shown, {}) == whole.field, boost::test_tools::per_element());
    removed(batch);
    removed(shown);
}

// a render that is not guided keeps no field in its checkpoint
BOOST_AUTO_TEST_CASE(moya_guiding_an_unguided_render_keeps_no_field_test) {
    const std::string path = checkpointNamed("unguided");
    scene::Scene scene(scene::kinds());
    build(scene, { .samples = 16 });
    scene.set(scene.objects("options").front(), "guiding", scene::Value::integer(0));
    scene.commit();
    scene.apply();
    CpuDevice device;
    BOOST_TEST_REQUIRE(integrate::render(device, scene, {}, colour::Config(), { .path = path }).has_value());
    const std::expected<film::State, v3d::type::Failure> held = output::readCheckpoint(path, {}, integrate::fingerprint(scene, {}));
    BOOST_TEST_REQUIRE(held.has_value());
    BOOST_TEST(held->guide.empty());
    removed(path);
}

// a guided render of the sphere on its floor agrees with the render that is not guided, and
// differs from it, since the field draws its directions once it has learned light
BOOST_AUTO_TEST_CASE(moya_guiding_a_guided_render_agrees_with_an_unguided_one_test) {
    const std::string path = checkpointNamed("agrees");
    const Guided guidedPicture = guided(0, { .path = path });
    scene::Scene scene(scene::kinds());
    build(scene, {});
    scene.set(scene.objects("options").front(), "guiding", scene::Value::integer(0));
    scene.commit();
    scene.apply();
    CpuDevice device;
    const film::Snapshot plain = integrate::render(device, scene, {}, colour::Config()).value();
    BOOST_TEST(guidedPicture.picture.values != plain.values);
    BOOST_TEST(film::furthest(guidedPicture.picture, plain).sigmas < 6.0F);
    removed(path);
}

// in a room lit through a gap, most directions from its walls miss the patch the sun lights.
// Guided, it renders with at least a tenth less error at the same samples, and agrees with the
// render that is not guided. The guided render gives the same bytes on every instruction set
BOOST_AUTO_TEST_CASE(moya_guiding_a_room_lit_through_a_gap_has_less_error_guided_test) {
    const film::Snapshot plain = roomOf({});
    const film::Snapshot guidedRoom = roomOf({ .guiding = true });
    BOOST_TEST(film::furthest(guidedRoom, plain).sigmas < 6.0F);
    BOOST_TEST(meanError(guidedRoom) < 0.9F * meanError(plain), "guided " << meanError(guidedRoom) << " against " << meanError(plain));
    for (const cpu::Isa isa : { cpu::Isa::Sse42, cpu::Isa::Avx2 }) {
        BOOST_TEST(roomOf({ .guiding = true }, isa).values == guidedRoom.values, boost::test_tools::per_element());
    }
}

// a ball of fog in a room lit through a gap, of black walls, is lit only by the disk the sun
// lights, which most directions from the fog miss. Guided, its fog draws directions
// towards the disk, so it renders with at least a tenth less error at the same samples, and agrees
// with the render that is not guided. The guided render gives the same bytes on every instruction
// set
BOOST_AUTO_TEST_CASE(moya_guiding_a_fog_lit_through_a_gap_has_less_error_guided_test) {
    const film::Snapshot plain = roomOf({ .fog = true });
    const film::Snapshot guidedFog = roomOf({ .guiding = true, .fog = true });
    BOOST_TEST(film::furthest(guidedFog, plain).sigmas < 6.0F);
    BOOST_TEST(meanError(guidedFog) < 0.9F * meanError(plain), "guided " << meanError(guidedFog) << " against " << meanError(plain));
    for (const cpu::Isa isa : { cpu::Isa::Sse42, cpu::Isa::Avx2 }) {
        BOOST_TEST(roomOf({ .guiding = true, .fog = true }, isa).values == guidedFog.values, boost::test_tools::per_element());
    }
}

};  // namespace
};  // namespace v3d::moya::tracing
